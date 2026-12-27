#pragma once
#include "device.h"
#include <cstdint>
#include <array>
#include <bit>
#include <thread>
#include <chrono>
#include <mutex>
#include <algorithm>
#ifndef _WIN32
#include <hidapi/hidapi.h>
#endif

namespace e2 {
using Clock=std::chrono::steady_clock;
struct Frame { uint16_t address; int32_t value; };
// Verified on 152a:8752. Windows includes an initial zero report ID.
// Frame layout: https://lists.openwall.net/linux-kernel/2026/10/18/1146
inline bool decode(const unsigned char* b,size_t n,Frame& f){
 if(!b)return false;
 if(n==17&&b[0]==0){++b;--n;}
 if(n!=16||b[0]!=0x22||b[1]!=0x33||b[2]!=0x20||b[3]!=1||b[4]!=1||
    b[13]!=0x66||b[14]!=0x77)return false;
 uint16_t crc=65535;
 for(int k=2;k<11;k++){
   crc^=b[k];
   for(int bit=0;bit<8;bit++)crc=(crc>>1)^((crc&1)?0xa001:0);
 }
 if(crc!=(b[11]*256+b[12]))return false;
 f.address=uint16_t(b[5]*256+b[6]);
 uint32_t bits=0;for(int k=7;k<11;k++)bits=(bits<<8)|b[k];
 f.value=std::bit_cast<int32_t>(bits);return true;
}
struct Reading{int value=0;Clock::time_point at{};};
// Meter values are signed tenths of a dB. Store the original integer for
// diagnostics; clamp extreme values for safe drawing instead of dropping a report.
// A positive extreme is displayed as overload, not an exact calibrated dB value.
inline constexpr auto meterHold=std::chrono::seconds(2);
// HID reports are quantized level readings, not a hardware clip flag.
// Exactly 0 dBFS may simply be full scale rounded to the nearest 0.1 dB.
inline constexpr int nearFullScaleDb=-10; // -1.0 dBFS
inline bool reportedOverload(int level){return level>0;}
struct MeterReading:Reading{
 int32_t raw=0;
 int peak=-1500;
 Clock::time_point peakAt{},clipAt{};
 void resetHold(){peak=-1500;peakAt={};clipAt={};}
 void observe(int32_t sample,Clock::time_point now){
   raw=sample;value=std::clamp(sample,int32_t(-1500),int32_t(120));at=now;
   if(peakAt==Clock::time_point{}||now-peakAt>=meterHold||value>=peak){peak=value;peakAt=now;}
   if(reportedOverload(sample))clipAt=now;
 }
};
inline bool heldAt(Clock::time_point at,Clock::time_point now){
 return at!=Clock::time_point{}&&now>=at&&now-at<meterHold;
}

struct Snapshot{
 bool connected=false;int error=0;
 uint64_t generation=0;
 unsigned good=0,bad=0;
 Clock::time_point last{};
 // Preserve original index order, then IN2 and the extra playback pairs.
 std::array<MeterReading,14> meters{};
 Reading phoneGain{};
 // Physical Monitor Mix: 0 = input, 100 = playback. Not a writable control.
 Reading monitorMix{};
 // Connection acknowledgement and firmware identities observed during vendor startup.
 Reading connectionAck{},hardwareVersion{},firmwareVersion{};
 // A connect transaction is confirmed by its explicit ACK or its complete
 // status announcement (measured on Linux 152a:8752). Never infer it from meters.
 Clock::time_point requestAt{};
 unsigned responseMask=0;
 int requestWrite=0; // 0 pending/not sent, 1 fully sent, -1 write failed
 static constexpr unsigned ackBit=1,announcementMask=0x7e;
 void beginHandshake(Clock::time_point now=Clock::now()){requestAt=now;responseMask=0;requestWrite=0;}
 void finishHandshake(bool success){requestWrite=success?1:-1;}
 void recordHandshake(const Frame& f,Clock::time_point now){
   if(requestAt==Clock::time_point{}||now<requestAt||now-requestAt>std::chrono::milliseconds(3500))return;
   switch(f.address){
   case 0x1006:if(f.value==1)responseMask|=ackBit;break;
   case 0x1003:if(f.value>0&&f.value<=0x00ffffff)responseMask|=2;break;
   case 0x1004:if(f.value>0&&f.value<=0x00ffffff)responseMask|=4;break;
   case 0x100a:if(f.value>=0&&f.value<=2)responseMask|=8;break;
   case 0x100b:if(f.value==0||f.value==1)responseMask|=16;break;
   case 0x100c:if(f.value==0||f.value==1)responseMask|=32;break;
   case 0x1101:if(f.value>=0&&f.value<=100)responseMask|=64;break;
   }
 }
 int handshakeKind()const{
   if(requestWrite!=1)return 0;
   if(responseMask&ackBit)return 1;
   return (responseMask&announcementMask)==announcementMask?2:0;
 }
 // E2x2 startup captures: brightness 0..2, standby/mobile 0..1.
 std::array<Reading,3> deviceSettings{};
 // Incoming MON, 48V, INST events per input. Zero timestamp means not observed.
 std::array<std::array<Reading,3>,2> inputSwitches{};
 bool ready(Clock::time_point now=Clock::now())const{return connected&&generation!=0&&last!=Clock::time_point{}&&now-last<std::chrono::milliseconds(1500);}
 // Explicit preset loads use the same live-connection guard as interactive controls.
 // Unattended startup restore still requires a verified connect response.
 bool canApplyWorkspace(bool explicitPreset,Clock::time_point now=Clock::now())const{
   return ready(now)&&(explicitPreset||handshakeKind()!=0);
 }
 bool accept(const unsigned char*b,size_t n){
   Frame f{};if(!decode(b,n,f)){bad++;return false;}
   good++;last=Clock::now();recordHandshake(f,last);
   if(f.address==0x1102&&(f.value==0||f.value==1))phoneGain={f.value,last};
   if(f.address==0x1101&&f.value>=0&&f.value<=100)monitorMix={f.value,last};
   if(f.address==0x1006&&f.value==1)connectionAck={f.value,last};
   if(f.address==0x1003&&f.value>0&&f.value<=0x00ffffff)hardwareVersion={f.value,last};
   if(f.address==0x1004&&f.value>0&&f.value<=0x00ffffff)firmwareVersion={f.value,last};
   if(f.address>=0x100a&&f.address<=0x100c&&f.value>=0&&f.value<=(f.address==0x100a?2:1))
     deviceSettings[f.address-0x100a]={f.value,last};
   int input=(f.address>>8)-0x21,control=(f.address&255)-1;
   if(input>=0&&input<2&&control>=0&&control<3&&(f.value==0||f.value==1))
     inputSwitches[input][control]={f.value,last};
   // IN1, playback 1/2, 3/4 and 5/6, output, loopback 1/2 and phone gain observed; IN2 and loopback 3/4 remain provisional.
   constexpr uint16_t ids[]={0x2105,0x4101,0x4102,0x3103,0x3104,0x3203,0x3204,0x3303,0x3304,0x2205,0x4201,0x4202,0x4301,0x4302};
   for(int i=0;i<int(meters.size());i++)if(f.address==ids[i])
       meters[i].observe(f.value,last);
   return true;
 }
};
inline int meterIndex(int first,int channel){
 return first==0?(channel?9:0):first+channel;
}
inline std::string versionLabel(const Reading& r){
 if(r.at==Clock::time_point{})return "Unknown";
 return "V"+std::to_string((unsigned(r.value)>>16)&255)+"."+std::to_string(unsigned(r.value)&65535);
}
inline bool meterFresh(const Reading& r,Clock::time_point now=Clock::now()){
 return r.at!=Clock::time_point{}&&now-r.at<=std::chrono::milliseconds(400);
}
inline int postLevel(int raw,int db,bool muted){
 return muted||db<=-90||raw<=-1000?-1500:std::clamp(raw+db*10,-1500,120);
}
struct MeterView{
 int level=-1500,peak=-1500;
 bool fresh=false,held=false,rawClip=false,estimateClip=false,nearFullScale=false;
};
inline MeterView meterView(const MeterReading& m,bool connected,int gain,bool muted,bool estimate,Clock::time_point now=Clock::now()){
 MeterView v;
 if(!connected)return v;
 auto adjusted=[&](int db){return estimate?postLevel(db,gain,muted):db;};
 v.fresh=meterFresh(m,now);
 v.rawClip=heldAt(m.clipAt,now);
 // At full scale or above, retain a briefly missing report without
 // assuming that a 0.0 dBFS reading proves clipping.
 v.held=!v.fresh&&m.value>=0&&heldAt(m.at,now);
 if(v.fresh||v.held)v.level=adjusted(m.value);
 if(heldAt(m.peakAt,now))v.peak=adjusted(m.peak);
 else if(v.fresh)v.peak=v.level;
 v.estimateClip=estimate&&(reportedOverload(v.level)||reportedOverload(v.peak));
 v.nearFullScale=v.level>=nearFullScaleDb||v.peak>=nearFullScaleDb;
 return v;
}

class Monitor{
 std::mutex guard;
 Snapshot state;
 uint64_t nextGeneration=0;
 std::jthread worker;
 void run(std::stop_token stop){
   unsigned char bytes[64]{};
   auto consume=[&](size_t n){std::lock_guard lock(guard);state.accept(bytes,n);};
   int err=0;
#ifdef _WIN32
   HANDLE h=device();
   if(h==INVALID_HANDLE_VALUE){std::lock_guard lock(guard);state.error=lastError?lastError:1167;return;}
   PHIDP_PREPARSED_DATA p{};HIDP_CAPS caps{};
   if(HidD_GetPreparsedData(h,&p)){HidP_GetCaps(p,&caps);HidD_FreePreparsedData(p);}
   if(caps.InputReportByteLength!=17){
     CloseHandle(h);std::lock_guard lock(guard);state.error=13;return;
   }
   {std::lock_guard lock(guard);state={};state.connected=true;state.generation=++nextGeneration;}
   while(!stop.stop_requested()){
     OVERLAPPED ov{};DWORD n=0;
     if(!ReadFile(h,bytes,17,&n,&ov)){
       err=GetLastError();if(err!=ERROR_IO_PENDING)break;
       if(!GetOverlappedResultEx(h,&ov,&n,100,FALSE)){
         err=GetLastError();CancelIoEx(h,&ov);GetOverlappedResult(h,&ov,&n,TRUE);
         if(err==WAIT_TIMEOUT){err=0;continue;}break;
       }
     }
     err=0;if(!n){err=1167;break;}consume(n);
   }
   CloseHandle(h);
#else
   auto list=hid_enumerate(0x152a,0x8752);
   hid_device* h=nullptr;
   for(auto i=list;i;i=i->next)if(i->interface_number==4){h=hid_open_path(i->path);break;}
   hid_free_enumeration(list);
   if(!h){std::lock_guard lock(guard);state.error=1;return;}
   {std::lock_guard lock(guard);state={};state.connected=true;state.generation=++nextGeneration;}
   while(!stop.stop_requested()){
     int n=hid_read_timeout(h,bytes,sizeof(bytes),100);
     if(n<0){err=1;break;}if(n)consume(n);
   }
   hid_close(h);
#endif
   std::lock_guard lock(guard);auto generation=state.generation;state={};state.generation=generation;state.error=err;
 }
public:
 Snapshot snapshot(){std::lock_guard lock(guard);return state;}
 void resetMeterHold(int index,uint64_t generation){
   std::lock_guard lock(guard);
   if(state.ready()&&state.generation==generation&&index>=0&&index<int(state.meters.size()))state.meters[index].resetHold();
 }
 bool beginHandshake(uint64_t generation){std::lock_guard lock(guard);if(!state.ready()||state.generation!=generation)return false;if(state.handshakeKind())return false;state.beginHandshake();return true;}
 void finishHandshake(uint64_t generation,bool success){std::lock_guard lock(guard);if(state.generation==generation&&state.requestAt!=Clock::time_point{})state.finishHandshake(success);}
 void start(){
   if(worker.joinable()){worker.request_stop();worker.join();}
   {std::lock_guard lock(guard);state={};}
   worker=std::jthread([this](std::stop_token t){
     while(!t.stop_requested()){
       run(t);
       for(int i=0;i<20&&!t.stop_requested();i++)std::this_thread::sleep_for(std::chrono::milliseconds(100));
     }
   });
 }
};
}
