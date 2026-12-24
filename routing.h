#pragma once
#include "model.h"
#ifndef _WIN32
#include <hidapi/hidapi.h>
#else
#pragma comment(lib,"hid.lib")
#endif
namespace routing {
using Report=array<unsigned char,17>;
constexpr int sources[]={16,32,48,256,512,768,4096,8192,12288};
inline bool validSource(int id){return find(begin(sources),end(sources),id)!=end(sources);}
// Plain E2x2 (8752), not OTG. Report ID, header, address, big-endian
// value, two zero bytes for host commands, trailer and padding.
inline Report encode(int address,int value){
 auto v=static_cast<uint32_t>(value);
 return {0,0x22,0x33,0x20,1,1,(unsigned char)(address>>8),(unsigned char)address,
 (unsigned char)(v>>24),(unsigned char)(v>>16),(unsigned char)(v>>8),(unsigned char)v,
 0,0,0x66,0x77,0};
}
inline int outputBase(int pair){
 if(pair<0||pair>2)throw invalid_argument("output");
 return pair==2?0x3100:0x3200+pair*256;
}
inline bool inputMuted(const Pair& p,int channel){
 return p.mute[channel]||((p.solo[0]||p.solo[1])&&!p.solo[channel]);
}
inline int inputCoefficient(int db){
 // Quantize the gain multiplier in millionths and convert to Q25,
 // matching the control center's integer and single-precision scaling.
 double units=std::round(1000000.*pow(10.,clamp(db,0,20)/20.));
 return int(float(units*0.33554432)*100.f);
}
inline vector<Report> inputGain(const Pair& p){
 vector<Report> result;
 for(int i=0;i<2;i++){
   int gain=inputMuted(p,i)?0:inputCoefficient(p.level[i]);
   result.push_back(encode(0x2104+256*i,p.inv[i]?-gain:gain));
 }
 return result;
}
inline Report inputSwitch(int channel,int control,bool on){
 if(channel<0||channel>1||control<1||control>3)throw invalid_argument("input switch");
 return encode(0x2100+channel*256+control,on);
}
inline vector<Report> master(const Pair& p,int pair){
 vector<Report> result;
 for(int i=0;i<2;i++){
   int db=clamp(p.level[i],-90,0);
   int gain=p.mute[i]||db==-90?0:int(lround(33554432.*pow(10.,db/20.)));
   result.push_back(encode(outputBase(pair)+1+i,gain));
 }
 return result;
}
inline vector<Report> selectSource(int pair,int id){
 if(!validSource(id))throw invalid_argument("source");
 return {encode(outputBase(pair)+5,id)};
}
inline bool mixMuted(const Session& s,int bus,int channel,int side){
 bool solo=false;
 for(auto& p:s.mix[bus])solo|=p.solo[0]||p.solo[1];
 auto &p=s.mix[bus][channel];
 return p.mute[side]||(solo&&!p.solo[side]);
}
inline vector<Report> mix(const Session &s,int bus){
 if(bus<0||bus>2)throw invalid_argument("mix");
 vector<Report> commands;
 for(int ch=0;ch<8;ch++){
   auto &p=s.mix[bus][ch/2];int i=ch%2;
   int db=clamp(p.level[i],-90,12);
   int gain=(mixMuted(s,bus,ch/2,i)||db==-90)?0:int(lround(335544.32*pow(10.,db/20.)));
   if(p.inv[i])gain=-gain;
   int left=50-clamp(p.pan[i],-50,50);
   int address=0x5111+256*bus+ch;
   commands.push_back(encode(address,gain*left));
   commands.push_back(encode(address+16,gain*(100-left)));
 }
 return commands;
}
// Source selection must initialize both the complete selected bus and destination
// gain: the saved UI state is not a readback of device coefficients.
inline int sourceBus(int id){return id==16?0:id==32?1:id==48?2:-1;}
inline vector<Report> activateSource(const Session& s,int pair,int id){
 auto source=selectSource(pair,id);auto levels=master(s.out[pair],pair);
 vector<Report> result={encode(outputBase(pair)+1,0),encode(outputBase(pair)+2,0)};
 if(int bus=sourceBus(id);bus>=0){auto coefficients=mix(s,bus);result.insert(result.end(),coefficients.begin(),coefficients.end());}
 result.insert(result.end(),source.begin(),source.end());
 result.insert(result.end(),levels.begin(),levels.end());
 return result;
}
inline bool allowed(const Report&r){
 int addr=r[6]*256+r[7];
 uint32_t v=0;for(int j=8;j<12;j++)v=v*256+r[j];
 if(encode(addr,int(v))!=r)return false;
 if(r[6]==0x21||r[6]==0x22){
   if(r[7]>=1&&r[7]<=3)return v<=1;
   if(r[7]==4)return abs((long long)int32_t(v))<=335544320;
   return false;
 }
 if(addr==0x100a)return v<=2;
 if(addr==0x100b||addr==0x100c)return v<=1;
 if(addr==0x1102||addr==0x3401||addr==0x3402)return v<=1;
 if(r[6]>=0x31&&r[6]<=0x33&&(r[7]==1||r[7]==2))return v<=33554432;
 if(addr==0x3105||addr==0x3205||addr==0x3305)return validSource(int(v));
 return r[6]>=0x51&&r[6]<=0x53&&((r[7]>=17&&r[7]<=24)||(r[7]>=33&&r[7]<=40))&&
 abs((long long)int32_t(v))<=133583000;
}
// Apply only previously tested mixer commands. Mute master outputs during routing changes.
inline vector<Report> startupReports(const Session& s,bool sensitiveOn){
 vector<Report> reports;
 auto add=[&](const vector<Report>& v){reports.insert(reports.end(),v.begin(),v.end());};
 for(int pair=0;pair<3;pair++)for(int side=1;side<=2;side++)reports.push_back(encode(outputBase(pair)+side,0));
 add(inputGain(s.input));
 for(int bus=0;bus<3;bus++)add(mix(s,bus));
 for(int pair=0;pair<3;pair++)add(selectSource(pair,s.out[pair].route));
 for(int ch=0;ch<2;ch++){
   reports.push_back(inputSwitch(ch,1,s.monitor[ch]));
   reports.push_back(inputSwitch(ch,3,s.instrument[ch]));
   if(!s.phantom[ch]||sensitiveOn)reports.push_back(inputSwitch(ch,2,s.phantom[ch]));
 }
 if(!s.phoneGain||sensitiveOn)reports.push_back(encode(0x1102,s.phoneGain));
 reports.push_back(encode(0x3401,s.hp));reports.push_back(encode(0x3402,s.line));
 for(int pair=0;pair<3;pair++)add(master(s.out[pair],pair));
 if(!all_of(reports.begin(),reports.end(),allowed))throw invalid_argument("startup reports");
 return reports;
}
// Presets are explicit mixer changes, not writes to nonvolatile device memory.
// By default leave both phantom switches and headphone gain untouched.
inline vector<Report> presetReports(const Session& s,bool sensitive){
 auto reports=startupReports(s,sensitive);
 if(!sensitive)reports.erase(remove_if(reports.begin(),reports.end(),[](const Report& r){
   int address=r[6]*256+r[7];return address==0x2102||address==0x2202||address==0x1102;
 }),reports.end());
 return reports;
}
// Undo of a workspace may restore the matrix and destinations but must never
// write the physical input switches or headphone gain.
inline vector<Report> undoReports(const Session& s){
 auto reports=presetReports(s,false);
 reports.erase(remove_if(reports.begin(),reports.end(),[](const Report& r){
   int address=r[6]*256+r[7];return address==0x2101||address==0x2201||address==0x2103||address==0x2203;
 }),reports.end());return reports;
}
// The reset is explicit and always switches sensitive controls OFF.
// This is an ordinary RAM mixer transaction, never a firmware reset.
inline vector<Report> resetReports(){return startupReports(resetMixerSession(),false);}
inline int send(const vector<Report>& packets,const function<bool()>& permit={},bool connectionRequest=false){
 if(packets.empty()||(permit&&!permit()))return -1;
 // The only non-mixer report admitted is the exact E2x2 startup connection request.
 if(connectionRequest){if(packets.size()!=1||packets[0]!=encode(0x1006,1))return -1;}
 else if(!all_of(packets.begin(),packets.end(),allowed))return -1;
 int sent=0;
#ifdef _WIN32
 auto h=device(true);if(h==INVALID_HANDLE_VALUE)return -1;
 PHIDP_PREPARSED_DATA p{};HIDP_CAPS caps{};
 if(HidD_GetPreparsedData(h,&p)){HidP_GetCaps(p,&caps);HidD_FreePreparsedData(p);}
 if(caps.OutputReportByteLength!=17||caps.InputReportByteLength!=17){CloseHandle(h);return -1;}
 for(auto &r:packets){
   if(permit&&!permit())break;
   OVERLAPPED o{};DWORD n=0;
   if(!WriteFile(h,r.data(),17,&n,&o)){
     if(GetLastError()!=ERROR_IO_PENDING)break;
     if(!GetOverlappedResultEx(h,&o,&n,250,FALSE)){
       CancelIoEx(h,&o);GetOverlappedResult(h,&o,&n,TRUE);break;
     }
   }
   if(n!=17)break;
   sent++;Sleep(3);
 }
 CloseHandle(h);
#else
 auto list=hid_enumerate(0x152a,0x8752);
 hid_device* h=nullptr;
 for(auto i=list;i;i=i->next)if(i->interface_number==4){h=hid_open_path(i->path);break;}
 hid_free_enumeration(list);
 if(!h)return -1;
 for(auto &r:packets){if(permit&&!permit())break;if(hid_write(h,r.data(),r.size())!=int(r.size()))break;sent++;QThread::msleep(3);}
 hid_close(h);
#endif
 return sent;
}
}
