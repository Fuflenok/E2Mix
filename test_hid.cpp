#include "telemetry.h"
#include <iostream>
#include <fstream>
#include <cassert>
int main(int argc,char**argv){
 e2::Snapshot state;
 assert(e2::meterIndex(0,0)==0&&e2::meterIndex(0,1)==9);
 assert(e2::postLevel(-180,-20,false)==-380);
 assert(e2::postLevel(-180,0,true)==-1500);
 assert(e2::postLevel(-180,-90,false)==-1500);
 // A pre-master report of -19 dB must not show output at a closed master.
 assert(e2::postLevel(-190,0,false)==-190);
 assert(e2::postLevel(-190,-20,false)==-390);
 assert(e2::postLevel(-190,-90,false)==-1500);
 assert(e2::postLevel(-190,0,true)==-1500);
 assert(e2::postLevel(-1000,20,false)==-1500);
 unsigned char test[17]={0,0x22,0x33,0x20,1,1,0x31,3,255,255,255,0x3a,0xdb,0xc3,0x66,0x77,0};
 e2::Frame frame{};
 assert(e2::decode(test,17,frame)&&frame.address==0x3103&&frame.value==-198);
 assert(e2::decode(test+1,16,frame));
 assert(!e2::decode(test,16,frame));
 for(int i=1;i<16;++i){test[i]^=1;assert(!e2::decode(test,17,frame));test[i]^=1;}
 // Synthetic valid reports verify channel addressing and independent readings.
 auto feed=[&](uint16_t address,int32_t value){
   test[6]=address>>8;test[7]=address&255;
   for(int i=0;i<4;i++)test[8+i]=uint32_t(value)>>(24-8*i);
   uint16_t crc=65535;
   for(int k=3;k<12;k++){crc^=test[k];for(int bit=0;bit<8;bit++)crc=(crc>>1)^((crc&1)?0xa001:0);}
   test[12]=crc>>8;test[13]=crc&255;
   assert(state.accept(test,17));
 };
 assert(!state.ready());assert(!state.canApplyWorkspace(true));state.connected=true;state.generation=1;
 // A Linux device may be exchanging valid meters without echoing the handshake.
 assert(!state.canApplyWorkspace(true));feed(0x2105,-190);
 assert(state.ready()&&state.canApplyWorkspace(true)&&!state.canApplyWorkspace(false));
 assert(!state.canApplyWorkspace(true,e2::Clock::now()+std::chrono::seconds(2)));
 state.connected=false;assert(!state.canApplyWorkspace(true));state.connected=true;
 // Clear the test reading before the independent meter tests below.
 state.meters={};
 state.beginHandshake();feed(0x1006,1);assert(!state.handshakeKind());state.finishHandshake(true);
 assert(state.ready()&&state.connectionAck.value==1&&state.canApplyWorkspace(true)&&state.canApplyWorkspace(false)&&state.handshakeKind()==1);
 auto ack=state.connectionAck.at;feed(0x1006,0);assert(state.connectionAck.at==ack);
 feed(0x1003,65550);feed(0x1004,65549);assert(state.hardwareVersion.value==65550&&state.firmwareVersion.value==65549);
 assert(e2::versionLabel(state.hardwareVersion)=="V1.14"&&e2::versionLabel(state.firmwareVersion)=="V1.13"&&e2::versionLabel(e2::Reading{})=="Unknown");
 assert(!state.ready(e2::Clock::now()+std::chrono::seconds(2)));
 for(int i=0;i<3;i++){
   assert(state.deviceSettings[i].at==e2::Clock::time_point{});
   feed(0x100a+i,i==0?2:1);auto at=state.deviceSettings[i].at;
   assert(state.deviceSettings[i].value==(i==0?2:1));
   feed(0x100a+i,3);feed(0x100a+i,-1);assert(state.deviceSettings[i].at==at);
 }
 assert(!e2::meterFresh(state.meters[0]));
 // Meter extremes with a valid CRC must refresh the reading, not disappear.
 feed(0x2105,32767);assert(state.meters[0].raw==32767&&state.meters[0].value==120&&e2::meterFresh(state.meters[0]));
 assert(e2::meterView(state.meters[0],true,0,false,false).rawClip);
 feed(0x2105,INT32_MIN);assert(state.meters[0].value==-1500&&state.meters[0].raw==INT32_MIN&&e2::meterFresh(state.meters[0]));
 state.meters={};
 // Deterministic peak/clip timing, including short transient and stale clipping.
 using namespace std::chrono;
 auto t=e2::Clock::time_point(seconds(10));e2::MeterReading m;
 assert(!e2::meterView(m,true,0,false,false,t).fresh);
 m.observe(-240,t);m.observe(-20,t+milliseconds(100));m.observe(-300,t+milliseconds(120));
 auto v=e2::meterView(m,true,0,false,false,t+milliseconds(150));assert(v.level==-300&&v.peak==-20&&!v.rawClip);
 v=e2::meterView(m,true,4,false,true,t+milliseconds(150));assert(v.level==-260&&v.peak==20&&v.estimateClip&&!v.rawClip);
 // Full scale and the near-peak range remain warnings, not overloads.
 {e2::MeterReading nearReading;
  nearReading.observe(-10,t);auto a=e2::meterView(nearReading,true,0,false,false,t);assert(a.nearFullScale&&!a.rawClip&&!a.estimateClip);
  nearReading.observe(-11,t+seconds(3));a=e2::meterView(nearReading,true,0,false,false,t+seconds(3));assert(!a.nearFullScale&&!a.rawClip);
  nearReading.observe(0,t+seconds(6));a=e2::meterView(nearReading,true,0,false,true,t+seconds(6));assert(a.level==0&&a.nearFullScale&&!a.rawClip&&!a.estimateClip);
  a=e2::meterView(nearReading,true,0,false,true,t+seconds(6)+milliseconds(500));assert(a.held&&a.level==0&&!a.rawClip&&!a.estimateClip);
  nearReading.observe(-10,t+seconds(9));a=e2::meterView(nearReading,true,1,false,true,t+seconds(9));assert(a.level==0&&a.nearFullScale&&!a.estimateClip);
  a=e2::meterView(nearReading,true,2,false,true,t+seconds(9));assert(a.level==10&&a.estimateClip&&!a.rawClip);
  nearReading.observe(1,t+seconds(12));a=e2::meterView(nearReading,true,0,false,false,t+seconds(12));assert(a.rawClip&&a.nearFullScale);
 }
 m.observe(1,t+milliseconds(200));v=e2::meterView(m,true,0,false,false,t+milliseconds(750));assert(!v.fresh&&v.held&&v.level==1&&v.rawClip);
 v=e2::meterView(m,true,0,true,true,t+milliseconds(750));assert(v.level==-1500&&v.peak==-1500&&v.rawClip&&!v.estimateClip);
 m.observe(-300,t+milliseconds(800));v=e2::meterView(m,true,0,false,false,t+milliseconds(850));assert(v.fresh&&!v.held&&v.level==-300&&v.peak==1&&v.rawClip);
 {auto reset=m;reset.resetHold();auto after=e2::meterView(reset,true,0,false,false,t+milliseconds(850));assert(after.fresh&&after.level==-300&&after.peak==-300&&!after.rawClip);reset.observe(0,t+milliseconds(900));assert(!e2::meterView(reset,true,0,false,false,t+milliseconds(910)).rawClip);reset.observe(1,t+milliseconds(920));assert(e2::meterView(reset,true,0,false,false,t+milliseconds(930)).rawClip);}
 v=e2::meterView(m,false,0,false,false,t+milliseconds(850));assert(!v.fresh&&!v.rawClip&&v.peak==-1500);
 m.observe(-300,t+milliseconds(2300));v=e2::meterView(m,true,0,false,false,t+milliseconds(2350));assert(v.fresh&&!v.rawClip&&v.peak==-300);
 feed(0x2105,-175);feed(0x2205,-320);
 assert(e2::meterFresh(state.meters[0])&&!e2::meterFresh(state.meters[0],e2::Clock::now()+std::chrono::seconds(1)));
 assert(state.meters[0].value==-175&&state.meters[9].value==-320);
 feed(0x3203,-190);feed(0x3204,-290);
 assert(state.meters[5].value==-190&&state.meters[6].value==-290);
 assert(e2::postLevel(state.meters[5].value,-10,false)==-290);
 feed(0x4201,-220);feed(0x4202,-440);feed(0x4301,-180);feed(0x4302,-330);
 assert(state.meters[10].value==-220&&state.meters[11].value==-440);
 assert(state.meters[12].value==-180&&state.meters[13].value==-330);
 assert(state.monitorMix.at==e2::Clock::time_point{});
 for(int val:{0,25,50,100}){feed(0x1101,val);assert(state.monitorMix.value==val&&state.monitorMix.at!=e2::Clock::time_point{});}
 auto monitorAt=state.monitorMix.at;feed(0x1101,-1);feed(0x1101,101);assert(state.monitorMix.value==100&&state.monitorMix.at==monitorAt);
 feed(0x1102,1);assert(state.phoneGain.value==1&&state.phoneGain.at!=e2::Clock::time_point{});
 auto event=state.phoneGain.at;
 feed(0x1102,7);assert(state.phoneGain.at==event&&state.phoneGain.value==1);
 feed(0x1102,0);assert(state.phoneGain.value==0);
 for(int ch=0;ch<2;ch++)for(int ctl=1;ctl<=3;ctl++){
   auto address=0x2100+256*ch+ctl;
   feed(address,1);
   assert(state.inputSwitches[ch][ctl-1].value==1);
   auto timestamp=state.inputSwitches[ch][ctl-1].at;
   feed(address,2);
   assert(state.inputSwitches[ch][ctl-1].at==timestamp);
   feed(address,0);
   assert(state.inputSwitches[ch][ctl-1].value==0);
 }
 assert(e2::postLevel(-300,20,false)==-100);
 // The Mint capture has a full six-field response but no 0x1006 echo.
 state={};state.connected=true;state.generation=3;feed(0x2105,-190);
 feed(0x1003,65550);feed(0x1004,65549); // old reports must not count
 state.beginHandshake();state.finishHandshake(true);
 feed(0x100a,2);feed(0x100b,1);feed(0x100c,0);feed(0x1101,50);
 assert(!state.handshakeKind()&&!state.canApplyWorkspace(false));
 feed(0x1003,65550);assert(!state.handshakeKind());feed(0x1004,65549);
 assert(state.handshakeKind()==2&&state.canApplyWorkspace(false)&&state.connectionAck.at==e2::Clock::time_point{});
 assert(!state.canApplyWorkspace(false,e2::Clock::now()+std::chrono::seconds(2)));
 state.beginHandshake();state.finishHandshake(false);
 for(auto f:{e2::Frame{0x1003,65550},e2::Frame{0x1004,65549},e2::Frame{0x100a,2},e2::Frame{0x100b,1},e2::Frame{0x100c,0},e2::Frame{0x1101,50}})feed(f.address,f.value);
 assert(!state.handshakeKind()); // failed send cannot confirm a session
 state.beginHandshake(e2::Clock::now()-std::chrono::seconds(4));state.finishHandshake(true);
 feed(0x1006,1);assert(!state.handshakeKind()); // late echo does not qualify
 state={};
 if(argc==2){
 std::ifstream in(argv[1]);std::string line,hex;unsigned long t;
 std::getline(in,line);
 while(in>>t>>hex){
 if(hex.size()!=34)return 2;
 for(int i=0;i<17;i++)test[i]=(unsigned char)std::stoul(hex.substr(i*2,2),nullptr,16);
 if(!state.accept(test,17))return 3;
 }
 if(!state.good)return 4;
 std::cout<<state.good<<" valid frames, rejected "<<state.bad<<", latest meters:";
 for(auto m:state.meters)std::cout<<" "<<m.value;
 if(state.connectionAck.at!=e2::Clock::time_point{})std::cout<<"; connection ack: "<<state.connectionAck.value<<"; HW: "<<state.hardwareVersion.value<<"; FW: "<<state.firmwareVersion.value;
 if(state.monitorMix.at!=e2::Clock::time_point{})std::cout<<"; monitor mix: "<<state.monitorMix.value;
 if(state.phoneGain.at!=e2::Clock::time_point{})std::cout<<"; phone gain: "<<state.phoneGain.value;
 for(int ch=0;ch<2;ch++)for(int ctl=1;ctl<=3;ctl++)
   if(state.inputSwitches[ch][ctl-1].at!=e2::Clock::time_point{})
     std::cout<<"; IN"<<ch+1<<" switch "<<ctl<<": "<<state.inputSwitches[ch][ctl-1].value;
 }
 std::cout<<"\nHID tests passed\n";
}
