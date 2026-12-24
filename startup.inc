bool autoApplyOnStartup=false,autoApplyOnReconnect=false,restoreSensitiveOnStartup=false,startupInProgress=false;
workspace::ReconnectTracker reconnectTracker;
uint64_t pendingReconnectGeneration=0;
e2::Clock::time_point reconnectPendingAt{};
e2::Clock::time_point startupReadyAt{};
optional<Session> startupSession;
std::atomic_bool startupCancel=false;
std::future<int> startupFuture;
Session startupTarget;
Session startupPrevious;
uint64_t startupGeneration=0;
e2::Clock::time_point startupStarted{};
enum class ApplyMode{Startup,Preset,Reset,Reconnect,Undo};
ApplyMode applyMode=ApplyMode::Startup;
bool startupSensitive=false;
string applyName;
int startupCount=0;
bool beginApplySession(const Session& target,const string& name,ApplyMode mode,uint64_t expectedGeneration=0){
 if(startupInProgress)return false;
 auto current=usb.snapshot();
 bool explicitApply=mode==ApplyMode::Preset||mode==ApplyMode::Reset||mode==ApplyMode::Undo;
 if(!current.canApplyWorkspace(explicitApply)||(expectedGeneration&&current.generation!=expectedGeneration)){
   routeError=true;routeStatus=current.ready()?"Startup waiting for device response":"No live HID data / workspace not sent";return false;
 }
 try{
   bool sensitive=mode!=ApplyMode::Reconnect&&mode!=ApplyMode::Reset&&mode!=ApplyMode::Undo&&restoreSensitiveOnStartup;
   auto reports=mode==ApplyMode::Reset?routing::resetReports():mode==ApplyMode::Undo?routing::undoReports(target):
     mode==ApplyMode::Preset||mode==ApplyMode::Reconnect?routing::presetReports(target,sensitive):routing::startupReports(target,sensitive);
   startupPrevious=d;startupTarget=target;startupSession.reset();pendingReconnectGeneration=0;startupInProgress=true;
   startupGeneration=current.generation;startupSensitive=sensitive;applyMode=mode;applyName=name;
   startupCount=int(reports.size());startupCancel=false;dragging={};cancelGainEntry();startupStarted=e2::Clock::now();
   routeStatus="Sending workspace...";note="Applying "+name;
   startupFuture=std::async(std::launch::async,[reports=move(reports),generation=startupGeneration]{
     liveMix.discardAndWait();
     return routing::writeSerialized(reports,[generation]{return !startupCancel&&sameConnection(generation);});
   });
   return true;
 }catch(...){startupInProgress=false;routeError=true;routeStatus="Invalid workspace / no settings sent";return false;}
}
void maybeApplyStartup(){
 auto current=usb.snapshot();
 bool reconnected=reconnectTracker.observe(current.generation,current.ready());
 if(pendingReconnectGeneration&&(!autoApplyOnReconnect||!current.connected||current.generation!=pendingReconnectGeneration||e2::Clock::now()-reconnectPendingAt>chrono::seconds(12))){
   startupSession.reset();pendingReconnectGeneration=0;
   routeStatus="Reconnect restore cancelled / no automatic writes";
 }
 if(reconnected&&autoApplyOnReconnect&&!startupInProgress&&!startupSession){
   startupSession=d;pendingReconnectGeneration=current.generation;reconnectPendingAt=e2::Clock::now();
   routeStatus="Reconnect / waiting for verified response";
 }
 if(startupInProgress){
   if(!startupFuture.valid()||startupFuture.wait_for(chrono::milliseconds(0))!=std::future_status::ready)return;
   int n=-1;try{n=startupFuture.get();}catch(...){}
   startupInProgress=false;
   if(n!=startupCount||!sameConnection(startupGeneration)){
     routeError=true;routeStatus="Mixer apply incomplete / outputs may be muted. Check mixer.";note=applyName+" failed";return;
   }
   bool preserveSensitive=(applyMode==ApplyMode::Preset||applyMode==ApplyMode::Reconnect||applyMode==ApplyMode::Undo)&&!startupSensitive;
   for(int ch=0;ch<2;ch++)for(int ctl=1;ctl<=3;ctl++){
     bool value=startupTarget.inputSwitchValue(ch,ctl);
     if(applyMode==ApplyMode::Undo||(ctl==2&&!startupSensitive&&(preserveSensitive||value)))startupTarget.inputSwitchValue(ch,ctl)=d.inputSwitchValue(ch,ctl);
     else{inputIgnoreBefore[ch][ctl-1]=startupStarted;inputCommandGeneration[ch][ctl-1]=startupGeneration;}
   }
   if(!startupSensitive&&(preserveSensitive||startupTarget.phoneGain))startupTarget.phoneGain=d.phoneGain;
   else{gainIgnoreBefore=startupStarted;gainCommandGeneration=startupGeneration;}
   d=startupTarget;mixInitialized.fill(startupGeneration);syncHardware(usb.snapshot());routeError=false;
   if(applyMode==ApplyMode::Preset||applyMode==ApplyMode::Reset){
     startUndoGesture();rememberUndo(startupGeneration,[previous=startupPrevious,generation=startupGeneration]()mutable{
       // Never turn phantom power or high headphone gain back on via Undo.
       // Preserve the live physical switch state, not the old workspace's values.
       previous.tab=d.tab;
       for(int ch=0;ch<2;ch++){previous.monitor[ch]=d.monitor[ch];previous.instrument[ch]=d.instrument[ch];}
       return beginApplySession(previous,"Undo workspace",ApplyMode::Undo,generation);
     });
   }
   routeStatus=applyMode==ApplyMode::Reset?"Mixer defaults sent / 48V off, HP gain low":preserveSensitive?"Workspace sent / 48V and HP gain unchanged":"Workspace sent / not device readback";note=applyName;return;
 }
 if(!startupSession)return;
 bool reconnect=pendingReconnectGeneration!=0;
 if(!reconnect&&!autoApplyOnStartup){startupSession.reset();return;}
 // Do not time out while unplugged. A live HID stream without a verified
 // handshake must not leave the waiting screen permanently locked.
 if(!reconnect){
   if(!current.ready())startupReadyAt={};
   else if(startupReadyAt==e2::Clock::time_point{})startupReadyAt=e2::Clock::now();
   else if(!current.canApplyWorkspace(false)&&e2::Clock::now()-startupReadyAt>chrono::seconds(12)){
     startupSession.reset();startupReadyAt={};routeError=true;
     routeStatus="Startup restore skipped / no verified response";return;
   }
 }
 if(!current.canApplyWorkspace(false))return;
 auto target=*startupSession;startupSession.reset();pendingReconnectGeneration=0;startupReadyAt={};
 beginApplySession(target,reconnect?"Reconnected workspace":"Last session",reconnect?ApplyMode::Reconnect:ApplyMode::Startup,current.generation);
}
void applyPresetFile(const fs::path& path){
 try{auto target=loadFile(path);auto n=path.stem().u8string();beginApplySession(target,string((char*)n.data(),n.size()),ApplyMode::Preset);}
 catch(...){routeError=true;routeStatus="Invalid preset / no settings sent";}
}

void resetMixer(){
 beginApplySession(resetMixerSession(),"Mixer defaults",ApplyMode::Reset);
}
