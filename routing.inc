#include "live.h"
routing::Live liveMix;
string routeStatus="Mix, Loopback and Output are live.";
bool routeError=false;
bool transmit(const vector<routing::Report>& packets,string label,uint64_t expectedGeneration=0){
 auto current=usb.snapshot();
 if(liveMix.active()&&(!current.ready()||(expectedGeneration&&current.generation!=expectedGeneration))){routeError=true;routeStatus="Device not ready or changed / no settings sent";return false;}
 int n=routing::writeSerialized(packets,[generation=current.generation]{return sameConnection(generation);});
 routeError=n!=int(packets.size());
 if(!routeError)routeStatus="USB sent   /   "+label+"   /   no device readback";
 else if(n<0)routeStatus="E2x2 write unavailable. Check USB access and close ToppingPro.";
 else routeStatus="USB write incomplete: "+to_string(n)+" of "+to_string(packets.size())+". Check the mixer.";
 return !routeError;
}
// A sent setting is not a readback. Only track it for this HID connection.
struct DeviceSettingCommand{int value=-1;uint64_t generation=0;e2::Clock::time_point at{};};
array<DeviceSettingCommand,3> deviceSettingCommands{};
constexpr const char* deviceSettingNames[]={"Brightness","Automatic standby","Mobile applications"};
constexpr const char* brightnessNames[]={"Dim","Normal","Bright"};
int deviceSettingValue(const e2::Snapshot& snapshot,int i,bool& observed){
 observed=false;if(!snapshot.ready())return -1;
 auto& r=snapshot.deviceSettings[i];auto& sent=deviceSettingCommands[i];
 if(r.at!=e2::Clock::time_point{}&&(sent.generation!=snapshot.generation||r.at>sent.at)){observed=true;return r.value;}
 return sent.generation==snapshot.generation?sent.value:-1;
}
string deviceSettingLabel(const e2::Snapshot& snapshot,int i){
 bool observed=false;int v=deviceSettingValue(snapshot,i,observed);
 return string(deviceSettingNames[i])+": "+(v<0?"Unknown":i==0?brightnessNames[v]:v?"On":"Off")+(v>=0&&!observed?" *":"");
}
void setDeviceSetting(int i,int value){
 if(i<0||i>2||value<0||value>(i==0?2:1))return;
 auto current=usb.snapshot();if(!current.ready()){routeStatus="Device not ready";routeError=true;return;}
 auto started=e2::Clock::now();
 if(transmit({routing::encode(0x100a+i,value)},deviceSettingNames[i],current.generation))
   deviceSettingCommands[i]={value,current.generation,started};
}
bool setOutputEnabled(bool phones,bool target){
 bool &enabled=phones?d.hp:d.line;
 if(enabled==target)return true;
 bool original=enabled;auto current=usb.snapshot();
 if(!transmit({routing::encode(phones?0x3401:0x3402,target)},phones?"Phones":"Line",current.generation))return false;
 enabled=target;rememberUndo(current.generation,[phones,original]{return setOutputEnabled(phones,original);});return true;
}
void toggleOutput(bool phones){setOutputEnabled(phones,!(phones?d.hp:d.line));}
void togglePhoneGain(){
 auto current=usb.snapshot();if(!current.ready()){routeStatus="Device not ready";routeError=true;return;}syncHardware(current);
 bool target=!d.phoneGain; // Explicitly write the opposite of the displayed state.
 auto started=e2::Clock::now();
 if(transmit({routing::encode(0x1102,target)},"Headphone gain",current.generation)){
   gainIgnoreBefore=started;gainCommandGeneration=current.generation;d.phoneGain=target;
 }
}
void toggleInput(int channel,int control){
 auto current=usb.snapshot();if(!current.ready()){routeStatus="Device not ready";routeError=true;return;}syncHardware(current);
 bool &value=d.inputSwitchValue(channel,control);
 bool target=!value;
 auto started=e2::Clock::now();
 if(transmit({routing::inputSwitch(channel,control,target)}, "Input "+to_string(channel+1),current.generation)){
   inputIgnoreBefore[channel][control-1]=started;inputCommandGeneration[channel][control-1]=current.generation;value=target;
 }
}
string mixDestination(const Session& s,int bus){
 string result="Mix "+string(1,'A'+bus)+" -> ";
 string destinations;
 for(int k=0;k<3;k++)if(s.out[k].route==16*(bus+1)){
   if(!destinations.empty())destinations+=", ";
   destinations+=k==0?"LB 1/2":k==1?"LB 3/4":"OUTPUT";
 }
 return result+(destinations.empty()?"not routed":destinations)+(s.out[2].route==16*(bus+1)?"":" | Output bypasses this mix");
}
bool setOutputSource(int pair,int id,uint64_t generation){
 if(mixerBlocked()||!routing::validSource(id))return false;
 int original=d.out[pair].route;
 string dest=pair==2?"Output 1/2":pair?"Loopback 3/4":"Loopback 1/2";
 if(transmit(routing::activateSource(d,pair,id),routeName(id)+" -> "+dest,generation)){
   d.out[pair].route=id;if(int bus=routing::sourceBus(id);bus>=0)mixInitialized[bus]=generation;
   if(original!=id)rememberUndo(generation,[pair,original,generation]{return setOutputSource(pair,original,generation);});return true;
 }
 if(int bus=routing::sourceBus(id);bus>=0)mixInitialized[bus]=0;
 return false;
}
void selectOutput(int pair){
 auto current=usb.snapshot();if(liveMix.active()&&!current.ready()){routeStatus="Device not ready";routeError=true;return;}
 int id=0;
#ifdef _WIN32
 HMENU menu=CreatePopupMenu();
 AppendMenuW(menu,MF_DISABLED,0,pair==2?L"Live output - lower volume first":L"Send source to E2x2 now");
 for(int value:routing::sources){
   if(value==256||value==4096)AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
   auto text=winrt::to_hstring(routeName(value));
   AppendMenuW(menu,MF_STRING|(value==d.out[pair].route?MF_CHECKED:0),value,text.c_str());
 }
 POINT p{};GetCursorPos(&p);
 id=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY,p.x,p.y,0,wnd,nullptr);
 DestroyMenu(menu);
#else
 QMenu menu;menuHeading(menu,pair==2?"Live output - lower volume first":"Send source to E2x2 now");menu.addSeparator();
 for(int value:routing::sources){
   auto item=menu.addAction(QString::fromStdString(routeName(value)));
   item->setCheckable(true);item->setChecked(value==d.out[pair].route);item->setData(value);
 }
 if(auto item=popupStudioMenu(menu))id=item->data().toInt();
#endif
 setOutputSource(pair,id,current.generation);
}

bool undoPair(Pair* pair,Pair original,int bus);
template<class F> bool editPair(Pair& a,F change){
 auto current=usb.snapshot();
 if(liveMix.active()&&!current.ready()){routeError=true;routeStatus="Device not ready / no settings sent";return false;}
 auto original=a;
 auto record=[&]{if(a!=original)rememberUndo(current.generation,[pair=&a,original,bus=d.tab]{return undoPair(pair,original,bus);});};
 auto submit=[&](auto before,auto after,bool force=false){if(!liveMix.submit(before,after,current.generation,force)){a=original;routeError=true;routeStatus="Connection changed / edit discarded";return false;}return true;};
 if(&a==&d.input){
   auto before=routing::inputGain(a);
   change();
   if(!submit(before,routing::inputGain(a)))return false;record();return true;
 }
 for(int i=0;i<3;i++)if(&a==&d.out[i]){
   auto before=routing::master(a,i);
   change();
   if(!submit(before,routing::master(a,i)))return false;record();return true;
 }
 int bus=d.tab;
 for(auto& p:d.mix[bus])if(&p==&a){
   auto before=routing::mix(d,bus);
   change();
   if(!submit(before,routing::mix(d,bus),mixInitialized[bus]!=current.generation))return false;
   mixInitialized[bus]=current.generation;record();return true;
 }
 change();record();return true;
}
bool undoPair(Pair* pair,Pair original,int bus){
 int active=d.tab;d.tab=bus;
 bool ok=editPair(*pair,[&]{*pair=original;});d.tab=active;return ok;
}
