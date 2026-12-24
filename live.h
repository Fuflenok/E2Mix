#pragma once
#include "routing.h"
#include <condition_variable>
#include <mutex>
#include <thread>
#include <map>
#include <optional>

namespace routing {
// Always send both gains for an edited source, even at hard pan.
// Other channels and buses keep their current hardware settings.
struct Pending {
 std::map<int,vector<Report>> changes;
 void merge(const vector<Report>& before,const vector<Report>& after,bool force=false){
   if(before.size()!=after.size())throw invalid_argument("changes");
   if(after.size()==2){
     for(int i=0;i<2;i++)if(force||before[i]!=after[i])
       changes[after[i][6]*256+after[i][7]]={after[i]};
     return;
   }
   if(after.size()!=16)throw invalid_argument("mix size");
   for(size_t k=0;k<16;k+=2){
     if(!force&&before[k]==after[k]&&before[k+1]==after[k+1])continue;
     int key=after[k][6]*256+after[k][7];
     changes[key]={after[k],after[k+1]};
   }
 }
 vector<Report> take(){
   vector<Report> result;
   for(auto &[key,pair]:changes)result.insert(result.end(),pair.begin(),pair.end());
   changes.clear();return result;
 }
};
inline mutex portLock;
inline int writeSerialized(const vector<Report>& frames,const function<bool()>& permit={},bool connectionRequest=false){
 lock_guard lock(portLock);
 return send(frames,permit,connectionRequest);
}
class Live {
 mutex guard;
 condition_variable ready;
 Pending pending;
 uint64_t pendingGeneration=0,connectionGeneration=0;
 function<bool(uint64_t)> permit,beginHandshake;
 function<void(uint64_t,bool)> finishHandshake;
 bool stopping=false,busy=false;
 optional<bool> result;
 thread worker;
 void run(){
   unique_lock lock(guard);
   while(true){
     ready.wait(lock,[&]{return stopping||connectionGeneration||!pending.changes.empty();});
     if(stopping)return;
     if(connectionGeneration){
       auto generation=connectionGeneration;connectionGeneration=0;busy=true;lock.unlock();
       {
         lock_guard port(portLock);
         auto allowedGeneration=[this,generation]{return permit&&permit(generation);};
         if(allowedGeneration()&&beginHandshake&&beginHandshake(generation)){
           int n=send({encode(0x1006,1)},allowedGeneration,true);
           if(finishHandshake)finishHandshake(generation,n==1);
         }
       }
       lock.lock();busy=false;ready.notify_all();continue;
     }
     ready.wait_for(lock,chrono::milliseconds(8),[&]{return stopping;});
     if(stopping)return;
     auto generation=pendingGeneration;auto reports=pending.take();
     busy=true;lock.unlock();
     int n=writeSerialized(reports,[this,generation]{return permit&&permit(generation);});
     lock.lock();busy=false;ready.notify_all();
     if(n!=int(reports.size())){if(pendingGeneration==generation)pending.changes.clear();result=false;}
     else if(!result.has_value()||*result)result=true;
   }
 }
public:
 void start(function<bool(uint64_t)> check,function<bool(uint64_t)> begin={},function<void(uint64_t,bool)> finish={}){
   permit=move(check);beginHandshake=move(begin);finishHandshake=move(finish);worker=thread([this]{run();});
 }
 bool active()const{return worker.joinable();}
 void discard(){lock_guard lock(guard);pending.changes.clear();pendingGeneration=0;connectionGeneration=0;result.reset();}
 void discardAndWait(){std::unique_lock lock(guard);pending.changes.clear();pendingGeneration=0;connectionGeneration=0;result.reset();ready.wait(lock,[&]{return !busy;});result.reset();}
 void requestConnection(uint64_t generation){if(!worker.joinable())return;lock_guard lock(guard);if(permit&&permit(generation)){connectionGeneration=generation;ready.notify_one();}}
 bool submit(const vector<Report>& before,const vector<Report>& after,uint64_t generation,bool force=false){
   if(!worker.joinable())return true; // Tests never start a hardware writer.
   lock_guard lock(guard);
   if(!permit||!permit(generation)){pending.changes.clear();pendingGeneration=0;result=false;return false;}
   if(pendingGeneration!=generation){pending.changes.clear();pendingGeneration=generation;}
   pending.merge(before,after,force);ready.notify_one();return true;
 }
 optional<bool> poll(){lock_guard lock(guard);auto r=result;result.reset();return r;}
 void stop(){
   if(worker.joinable()){
     {lock_guard lock(guard);stopping=true;pending.changes.clear();connectionGeneration=0;ready.notify_one();}
     worker.join();
   }
 }
 ~Live(){stop();}
};
}
