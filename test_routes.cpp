#include "live.h"
#include <cassert>
#include <cstdio>
int main(int argc,char**argv){
#ifdef _WIN32
 winrt::init_apartment();
#endif
 using namespace routing;
 Report a={0,0x22,0x33,32,1,1,50,5,0,0,0,16,0,0,102,119,0};
 assert(selectSource(0,16)[0]==a);
 for(int i=0;i<2;i++)for(int id:sources){
   auto p=selectSource(i,id).at(0);
   assert(allowed(p)&&p[6]==50+i&&p[7]==5&&p[10]*256+p[11]==id);
 }
 assert(allowed(encode(0x3105,16))&&!allowed(encode(0x3205,17)));
 Session d;
 {
   Session target;target.phoneGain=true;target.phantom[0]=true;target.out[0].route=16;
   auto safe=startupReports(target,false),full=startupReports(target,true);
   assert(full.size()==safe.size()+2);
   assert(all_of(full.begin(),full.end(),allowed));
   assert(find(safe.begin(),safe.end(),encode(0x1102,1))==safe.end());
   assert(find(safe.begin(),safe.end(),encode(0x2102,1))==safe.end());
   assert(find(full.begin(),full.end(),encode(0x1102,1))!=full.end());
   assert(find(full.begin(),full.end(),encode(0x2102,1))!=full.end());
   assert(find(safe.begin(),safe.end(),encode(0x2202,0))!=safe.end());
   assert(find(safe.begin(),safe.end(),encode(0x3205,16))!=safe.end());
   for(int pair=0;pair<3;pair++)for(int i=0;i<2;i++){
     assert(full[pair*2+i]==encode(outputBase(pair)+i+1,0));
     assert(full[full.size()-6+pair*2+i]==master(target.out[pair],pair)[i]);
   }
   for(auto r:full)assert(r[6]*256+r[7]!=0x1101);
   target.out[0].route=999;bool rejected=false;try{startupReports(target,false);}catch(const invalid_argument&){rejected=true;}assert(rejected);
 }

 // Source selection must write the entire matrix even when cached values are unchanged,
 // and the selected destination must recover its saved master gain.
 for(int bus=0;bus<3;bus++)for(int pair=0;pair<3;pair++){
   Session session;
   session.mix[bus][1].mute[1]=true;session.out[pair].level[0]=-9;
   auto r=activateSource(session,pair,16*(bus+1));
   assert(r.size()==21&&all_of(r.begin(),r.end(),allowed));
   assert(r[0]==encode(outputBase(pair)+1,0)&&r[1]==encode(outputBase(pair)+2,0));
   auto matrix=mix(session,bus);assert(equal(matrix.begin(),matrix.end(),r.begin()+2));
   assert(r[18]==selectSource(pair,16*(bus+1))[0]);
   assert(r[19]==master(session.out[pair],pair)[0]&&r[20]==master(session.out[pair],pair)[1]);
   Pending firstEdit;firstEdit.merge(matrix,matrix,true);assert(firstEdit.take()==matrix);
 }
 assert(activateSource(d,2,256).size()==5);
 Pending pending;
 auto ig=inputGain(d.input);
 assert(ig[0]==encode(0x2104,33554432)&&ig[1]==encode(0x2204,33554432));
 d.input.level[0]=20;d.input.inv[0]=true;
 auto changed=inputGain(d.input);
 assert(changed[0]==encode(0x2104,-335544320)&&allowed(changed[0]));
 pending.merge(ig,changed);assert(pending.take()==vector<Report>{changed[0]});
 d.input.solo[1]=true;assert(inputGain(d.input)[0]==encode(0x2104,0));
 for(int ch=0;ch<2;ch++)for(int ctl=1;ctl<=3;ctl++)
   assert(allowed(inputSwitch(ch,ctl,true))&&allowed(inputSwitch(ch,ctl,false)));
 for(int ch=0;ch<2;ch++)for(int ctl=1;ctl<=3;ctl++){
   d.inputSwitchValue(ch,ctl)=true;assert(d.inputSwitchValue(ch,ctl));
   d.inputSwitchValue(ch,ctl)=false;assert(!d.inputSwitchValue(ch,ctl));
 }
 for(int db=0;db<=20;db++){
   assert(allowed(encode(0x2104,inputCoefficient(db))));
   assert(abs(inputCoefficient(db)-33554432.*pow(10.,db/20.))<40.);
 }
 for(int addr:{0x100a,0x100b,0x100c}){
   for(int v=0;v<=(addr==0x100a?2:1);v++)assert(allowed(encode(addr,v)));
   assert(!allowed(encode(addr,-1))&&!allowed(encode(addr,addr==0x100a?3:2)));
 }
 assert(!allowed(encode(0x1006,1))); // handshake is deliberately separate from mixer writes
 assert(send({encode(0x1006,1)},[]{return false;},true)==-1); // stale token: never open HID
 assert(send({encode(0x1006,2)},[]{return true;},true)==-1); // malformed request: never open HID
 assert(!allowed(encode(0x2102,2))&&!allowed(encode(0x2204,335544321)));
 d=Session{};
 for(int id:sources)assert(selectSource(2,id).at(0)==encode(0x3105,id));
 for(int v:{0,1,50,100})assert(!allowed(encode(0x1101,v))); // physical knob: no host writes
 for(int addr:{0x1102,0x3401,0x3402}){
   assert(allowed(encode(addr,0))&&allowed(encode(addr,1))&&!allowed(encode(addr,2)));
 }
 for(int i=0;i<3;i++){
   int addr=i==2?0x3101:0x3201+i*256;
   Pair p;auto init=master(p,i);
   assert(init[0]==encode(addr,33554432)&&allowed(init[1]));
   p.level[0]=-20;auto low=master(p,i);
   assert(low[0]==encode(addr,3355443));pending.merge(init,low);
   p.mute[0]=true;pending.merge(low,master(p,i));
   assert(pending.take()==vector<Report>{encode(addr,0)});
   assert(!allowed(encode(addr,-1))&&!allowed(encode(addr,33554433))&&!allowed(encode(addr+2,1)));
 }
 auto base=mix(d,0);
 pending.merge(base,base);assert(pending.take().empty());
 level(d.mix[0][1],0,-10);
 auto moved=mix(d,0);pending.merge(base,moved);
 level(d.mix[0][1],0,-15);
 auto end=mix(d,0);pending.merge(moved,end);
 auto writes=pending.take();
 assert(writes.size()==4&&equal(writes.begin(),writes.end(),end.begin()+4));
 d.mix[0][1].pan[0]=0;
 pending.merge(end,mix(d,0));assert(pending.take().size()==2);
 d=Session{};

 for(int k=0;k<3;k++){
  auto commands=mix(d,k);
  assert(commands.size()==16);
  for(auto p:commands)assert(allowed(p));
  assert(commands[4]==encode(0x5113+k*256,33554400));
  assert(commands[5]==encode(0x5123+k*256,0));
  assert(commands[7]==encode(0x5124+k*256,33554400));
 }
 // Every stereo pair on every bus: fader, mute, unmute and pending deltas.
 for(int bus=0;bus<3;bus++)for(int pair=0;pair<4;pair++){
   Session session;
   session.mix[bus][pair].link=true;
   auto original=mix(session,bus);
   auto &p=session.mix[bus][pair];
   level(p,0,-20);
   auto low=mix(session,bus);
   int n=pair*4;
   for(int i=n;i<n+4;i++)assert(abs((long long)int32_t((uint32_t(low[i][8])<<24)|(uint32_t(low[i][9])<<16)|(uint32_t(low[i][10])<<8)|low[i][11]))<=3355500);
   pending.merge(original,low);assert(pending.take().size()==4);
   p.mute[0]=p.mute[1]=true;
   auto silent=mix(session,bus);
   for(int i=n;i<n+4;i++)assert(silent[i]==encode(silent[i][6]*256+silent[i][7],0));
   for(int i=0;i<16;i++)if(i<n||i>=n+4)assert(silent[i]==original[i]);
   assert(mixMuted(session,bus,pair,0)&&mixMuted(session,bus,pair,1));
   pending.merge(low,silent);assert(pending.take().size()==4);
   p.mute[0]=p.mute[1]=false;
   assert(mix(session,bus)==low);
 }
 for(int bus=0;bus<3;bus++)for(int pair=0;pair<4;pair++){
   Session session;auto &p=session.mix[bus][pair];p.link=false;
   auto base=mix(session,bus);level(p,0,-12);assert(p.level[1]==0);
   auto independent=mix(session,bus);assert(independent[pair*4+2]==base[pair*4+2]&&independent[pair*4+3]==base[pair*4+3]);
   for(int side=0;side<2;side++){
     Session phase;auto &ch=phase.mix[bus][pair];ch.pan[side]=0;
     auto positive=mix(phase,bus);ch.inv[side]=true;auto negative=mix(phase,bus);
     int j=pair*4+side*2;assert(negative[j]==encode(positive[j][6]*256+positive[j][7],-16777200));
     assert(negative[j+1]==encode(positive[j+1][6]*256+positive[j+1][7],-16777200));
   }
   p.solo[1]=true;auto solo=mix(session,bus);
   for(int n=0;n<16;n++)if(n!=pair*4+2&&n!=pair*4+3)assert(solo[n]==encode(solo[n][6]*256+solo[n][7],0));
 }
 d.mix[0][1].solo[0]=true;
 assert(mix(d,0)[7]==encode(0x5124,0));
 d.mix[0][1].mute[0]=true;
 assert(mix(d,0)[4]==encode(0x5113,0));
 if(argc>1){
  auto s=loadFile(argv[1]);auto &p=s.mix[0][1];
  printf("Loopback12=%d playback L/R=%d,%d pan=%d,%d\n",s.out[0].route,p.level[0],p.level[1],p.pan[0],p.pan[1]);
  for(int k=0;k<3;k++)for(auto r:mix(s,k))assert(allowed(r));
 }
 // Preset apply is an ordinary, complete guarded mixer transaction. No flash writes.
 Session preset;preset.phantom[0]=true;preset.phantom[1]=false;preset.phoneGain=true;
 auto safePreset=presetReports(preset,false),fullPreset=presetReports(preset,true);
 assert(fullPreset==startupReports(preset,true));
 assert(all_of(safePreset.begin(),safePreset.end(),allowed));
 for(auto& report:safePreset){int addr=report[6]*256+report[7];assert(addr!=0x2102&&addr!=0x2202&&addr!=0x1102);}
 assert(fullPreset.size()==safePreset.size()+3);
 auto undo=undoReports(preset);assert(undo.size()==safePreset.size()-4&&all_of(undo.begin(),undo.end(),allowed));
 for(auto& report:undo){int addr=report[6]*256+report[7];assert(addr!=0x2101&&addr!=0x2102&&addr!=0x2103&&addr!=0x2201&&addr!=0x2202&&addr!=0x2203&&addr!=0x1102);}
 for(int bus=0;bus<3;bus++)for(auto& report:mix(preset,bus))assert(find(safePreset.begin(),safePreset.end(),report)!=safePreset.end());
 for(int pair=0;pair<3;pair++)for(auto& report:selectSource(pair,preset.out[pair].route))assert(find(safePreset.begin(),safePreset.end(),report)!=safePreset.end());
 auto badPreset=preset;badPreset.out[0].route=999;bool rejected=false;try{presetReports(badPreset,false);}catch(...){rejected=true;}assert(rejected);
 // Reset sends the complete neutral matrix and never enables phantom or high HP gain.
 auto defaults=resetMixerSession();auto reset=resetReports();
 assert(reset==startupReports(defaults,false)&&all_of(reset.begin(),reset.end(),allowed));
 for(int addr:{0x2102,0x2202,0x1102,0x2101,0x2201,0x2103,0x2203}){
   assert(find(reset.begin(),reset.end(),encode(addr,0))!=reset.end());
   assert(find(reset.begin(),reset.end(),encode(addr,1))==reset.end());
 }
 assert(defaults.input.level[0]==0&&defaults.input.level[1]==0&&defaults.tab==0);
 for(int bus=0;bus<3;bus++){
   auto m=mix(defaults,bus);
   for(int side=0;side<2;side++)assert(defaults.mix[bus][0].level[side]==0&&defaults.mix[bus][0].pan[side]==0);
   for(int i=0;i<4;i++)assert(m[i]==encode(m[i][6]*256+m[i][7],16777200));
   for(auto r:m)assert(find(reset.begin(),reset.end(),r)!=reset.end());
   for(int p=0;p<4;p++)for(int side=0;side<2;side++)assert(!defaults.mix[bus][p].mute[side]&&!defaults.mix[bus][p].solo[side]&&!defaults.mix[bus][p].inv[side]);
 }
 for(int p=0;p<3;p++)for(int side=0;side<2;side++){
   assert(defaults.out[p].route==(p==0?512:p==1?768:256));
   assert(reset[p*2+side]==encode(outputBase(p)+side+1,0));
   assert(reset[reset.size()-6+p*2+side]==master(defaults.out[p],p)[side]);
 }
 puts("routing tests passed, no device writes");
}
