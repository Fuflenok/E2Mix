// Mint: stereo bridges live with the background application, not the visible window.
QProcess *bridges=nullptr,*analogBridge=nullptr;
QString analogMode="stereo",analogActual,analogRequest;
QByteArray analogOutput;
bool stereoPairsWanted=false,analogReady=false,autoStartPairs=true,shuttingDownAudio=false;
QString helper(){auto dir=QDir(QCoreApplication::applicationDirPath());auto local=dir.filePath("mint.py");return QFileInfo::exists(local)?local:dir.absoluteFilePath("../lib/e2mix/mint.py");}
void startAnalog(){
 if(stereoPairsWanted&&!shuttingDownAudio&&analogBridge->state()==QProcess::NotRunning){
   analogReady=false;analogActual.clear();analogRequest.clear();analogOutput.clear();
   analogBridge->start("python3",{helper(),"analog","--analog-mode",analogMode,"--managed"});
 }
}
void ensureAudioPairs(){
 if(!stereoPairsWanted||shuttingDownAudio)return;
 if(bridges->state()==QProcess::NotRunning)
   bridges->start("python3",{helper(),"pairs","--no-analog","--managed"});
 startAnalog();
}
void setAudioPairsWanted(bool enabled){
 stereoPairsWanted=enabled;
 if(enabled){note="Starting audio pairs";ensureAudioPairs();}
 else{
   note="Stopping audio pairs";
   for(auto child:{analogBridge,bridges})if(child->state()!=QProcess::NotRunning)child->terminate();
 }
}
bool audioPairsRunning(){return bridges&&analogBridge&&bridges->state()==QProcess::Running&&analogReady;}
void sendAnalogMode(){
 if(!analogReady||!stereoPairsWanted||!analogRequest.isEmpty()||analogActual==analogMode)return;
 analogRequest=analogMode;
 if(analogBridge->write(analogRequest.toUtf8()+"\n")<0){analogRequest.clear();note="Cannot switch Analog mode";}
}
int analogModeIndex(){return analogMode=="mono1"?1:analogMode=="mono2"?2:0;}
bool analogModePending(){return stereoPairsWanted&&(!analogReady||analogActual!=analogMode);}
void setAnalogMode(int index){
 if(index<0||index>2)return;
 analogMode=QStringList{"stereo","mono1","mono2"}[index];
 QSettings("E2Mix","E2Mix").setValue("AnalogMode",analogMode);
 if(!stereoPairsWanted){note="Analog mode saved";return;}
 if(analogBridge->state()==QProcess::NotRunning)startAnalog();
 else sendAnalogMode();
}
void startAudioTools(){
 bridges=new QProcess(windowPanel);analogBridge=new QProcess(windowPanel);
 autoStartPairs=QSettings("E2Mix","E2Mix").value("AutoStartAudioPairs",true).toBool();
 analogMode=QSettings("E2Mix","E2Mix").value("AnalogMode","stereo").toString();
 if(analogMode!="stereo"&&analogMode!="mono1"&&analogMode!="mono2")analogMode="stereo";
 QObject::connect(bridges,&QProcess::started,windowPanel,[]{if(!stereoPairsWanted)bridges->terminate();});
 QObject::connect(analogBridge,&QProcess::started,windowPanel,[]{if(!stereoPairsWanted)analogBridge->terminate();});
 QObject::connect(analogBridge,&QProcess::readyReadStandardOutput,windowPanel,[]{
   analogOutput+=analogBridge->readAllStandardOutput();
   for(int end;(end=analogOutput.indexOf('\n'))>=0;){
     auto line=analogOutput.left(end);analogOutput.remove(0,end+1);
     auto obj=QJsonDocument::fromJson(line).object();
     if(!obj.contains("analog_mode")||!obj.contains("ok"))continue;
     auto actual=obj.value("analog_mode").toString();
     if(actual!="stereo"&&actual!="mono1"&&actual!="mono2")continue;
     auto requested=analogRequest;analogRequest.clear();analogReady=true;analogActual=actual;
     if(!obj.value("ok").toBool()){
       note="Analog switch failed: "+obj.value("error").toString().toStdString();
       if(!obj.value("verified").toBool(true)){analogActual.clear();continue;}
       if(requested==analogMode||requested.isEmpty()){analogMode=actual;QSettings("E2Mix","E2Mix").setValue("AnalogMode",analogMode);}
     }else note="Analog mode: "+actual.toStdString();
     sendAnalogMode();
   }
 });
 QObject::connect(analogBridge,&QProcess::finished,windowPanel,[](int code,QProcess::ExitStatus){
   analogReady=false;analogRequest.clear();analogActual.clear();
   auto msg=analogBridge->readAllStandardError().trimmed();
   if(code&&stereoPairsWanted)note="Analog bridge: "+msg.toStdString();
 });
 QObject::connect(analogBridge,&QProcess::errorOccurred,windowPanel,[](auto error){
   if(error==QProcess::FailedToStart){analogReady=false;note="Cannot start Analog input";}
 });
 QObject::connect(bridges,&QProcess::errorOccurred,windowPanel,[](auto error){if(error==QProcess::FailedToStart)note="Cannot run PipeWire helper";});
 QObject::connect(bridges,&QProcess::finished,windowPanel,[](int code,QProcess::ExitStatus){
   auto msg=bridges->readAllStandardError().trimmed();
   note=stereoPairsWanted?("PipeWire waiting: "+msg.toStdString()):"Stereo pairs stopped";
 });
 QObject::connect(qApp,&QCoreApplication::aboutToQuit,windowPanel,[]{
   shuttingDownAudio=true;stereoPairsWanted=false;
   for(auto child:{analogBridge,bridges})if(child->state()!=QProcess::NotRunning){child->terminate();if(!child->waitForFinished(2000)){child->kill();child->waitForFinished(1000);}}
 });
 auto retry=new QTimer(windowPanel);retry->setInterval(4000);QObject::connect(retry,&QTimer::timeout,windowPanel,ensureAudioPairs);retry->start();
 if(autoStartPairs)setAudioPairsWanted(true);
}
void systemCommand(QString program,QStringList args){
 auto child=new QProcess(windowPanel);
 QObject::connect(child,&QProcess::errorOccurred,child,[child](auto err){
   if(err==QProcess::FailedToStart){note="Missing "+child->program().toStdString();child->deleteLater();}
 });
 QObject::connect(child,&QProcess::finished,child,[child](int code,QProcess::ExitStatus){
   note=code?child->readAllStandardError().trimmed().toStdString():"System audio command completed";
   child->deleteLater();
 });
 child->start(program,args);
}
void audioMenu(){
 QMenu menu;menuHeading(menu,"E2x2 / PipeWire");menu.addSeparator();
 bool running=bridges->state()==QProcess::Running;
 auto toggle=menu.addAction(stereoPairsWanted?"Stop stereo pairs":"Start stereo pairs");
 for(int i=0;i<3;i++){
   auto sub=menu.addMenu(QString::fromStdString(playbackName(i)));
   sub->setEnabled(running);
   auto sink=QString("e2mix.play%1").arg(i);
   for(auto mode:{"1","0"}){
     sub->addAction(*mode=='1'?"Mute":"Unmute",[sink,mode]{systemCommand("pactl",{"set-sink-mute",sink,mode});});
   }
   for(int step=0;step<=100;step+=5){
     auto pct=QString::number(step)+"%";
     sub->addAction(pct,[sink,pct]{systemCommand("pactl",{"set-sink-volume",sink,pct});});
   }
 }
 if(popupStudioMenu(menu)==toggle)setAudioPairsWanted(!stereoPairsWanted);
}

// One outstanding request at a time: status cannot overwrite a pending write.
QProcess* clockProcess=nullptr;
auto lastClock=chrono::steady_clock::time_point{};
void clockCommand(QStringList args,bool write=false){
 if(clockProcess)return;
 auto child=new QProcess(windowPanel);clockProcess=child;lastClock=chrono::steady_clock::now();
 QObject::connect(child,&QProcess::errorOccurred,child,[child](QProcess::ProcessError e){
   if(e!=QProcess::FailedToStart)return;
   clockState={};clockState.detail="PipeWire helper unavailable";clockProcess=nullptr;child->deleteLater();
 });
 QObject::connect(child,&QProcess::finished,child,[child,write](int code,QProcess::ExitStatus exit){
   auto doc=QJsonDocument::fromJson(child->readAllStandardOutput());auto obj=doc.object();
   if(code!=0||exit!=QProcess::NormalExit||!obj.contains("forcedRate")||!obj.contains("forcedBuffer")){
     clockState={};clockState.detail="PipeWire clock unavailable";
     if(write)note=child->readAllStandardError().trimmed().toStdString();
   }else{
     clockState.rate=obj.value("rate").toInt();clockState.buffer=obj.value("buffer").toInt();
     clockState.forcedRate=obj.value("forcedRate").toInt(-1);clockState.forcedBuffer=obj.value("forcedBuffer").toInt(-1);
     clockState.detail="PipeWire settings (global)";if(write)note="Clock setting verified";
   }
   clockProcess=nullptr;child->deleteLater();
 });
 child->start("python3",QStringList{helper()}+args);
 QTimer::singleShot(15000,child,[child]{if(child->state()!=QProcess::NotRunning)child->kill();});
}
void refreshClock(){if(!clockProcess&&chrono::steady_clock::now()-lastClock>chrono::seconds(2))clockCommand({"clock-status"});}
void clockMenu(bool buffer){
 QMenu menu;menuHeading(menu,buffer?"PipeWire quantum - all devices":"PipeWire sample rate - all devices");
 menuHeading(menu,QString::fromStdString(clockState.detail));menu.addSeparator();
 int forced=buffer?clockState.forcedBuffer:clockState.forcedRate;
 vector<int> choices=buffer?vector<int>{0,32,64,128,256,512,1024,2048}:vector<int>{0,44100,48000,88200,96000,176400,192000};
 for(int n:choices){auto a=menu.addAction(n?QString::number(n)+(buffer?" frames":" Hz"):"Automatic");a->setCheckable(true);a->setChecked(n==forced);a->setEnabled(!clockProcess&&forced>=0);a->setData(n);}
 if(auto a=popupStudioMenu(menu);a&&a->data().isValid()){
   clockCommand({"clock",buffer?"--buffer":"--rate",a->data().toString()},true);
 }
}
