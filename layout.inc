// Studio layout: all positions are logical pixels; DPI/zoom are applied only once.
struct Layout{
 int w,h;
 static constexpr int inputX=12,inputW=338,mixX=360,upperY=64,upperH=414,cardY=115,cardH=353;
 static constexpr int mixW=968,mixCardW=231,trackTop=220,trackBottom=347,inputBottom=393;
 static constexpr int lowerY=488,lowerH=216,destW=432;
 Layout(int widthDip,int heightDip):w(widthDip),h(heightDip){}
 int inputCard(int i)const{return inputX+10+i*160;}
 int mixCard(int i)const{return mixX+10+i*239;}
 int mixFader(int i,int side)const{return mixCard(i)+(side?190:41);}
 int inputFader(int i)const{return inputCard(i)+28;}
 int dest(int i)const{return 12+i*442;}
 int destSlider(int i)const{return dest(i)+39;}
 int destRow(int i)const{return lowerY+64+i*42;}
 int tab(int i)const{return mixX+132+i*83;}
};
string gainText(int value){return value<=-90?"-inf dB":string(value>0?"+":"")+to_string(value)+" dB";}
void section(int x,int y,int w,int h){rounded(x,y,w,h,7,card,border);}
void inset(int x,int y,int w,int h){rounded(x,y,w,h,5,0x1d2426,border);}
string signalText(const e2::MeterView& v,bool estimate){
 if(v.rawClip)return v.held?"OVER HOLD":estimate?"HID OVER":"OVER";
 if(v.estimateClip)return "EST OVER";
 if(v.held&&v.level==0)return "0 dB HOLD";
 if(!v.fresh&&!v.held)return "--";
 return v.level<=-1000?"-inf dBFS":string(v.level<0?"-":v.level>0?"+":"")+to_string(abs(v.level)/10)+"."+to_string(abs(v.level)%10)+(v.held?" HOLD":" dBFS");
}
e2::MeterView signalView(int index,int gain=0,bool mute=false,bool estimate=true){
 if(index<0||index>=int(dataNow.meters.size()))return {};
 return e2::meterView(dataNow.meters[index],dataNow.connected,gain,mute,estimate&&estimatedMeters);
}
void signalReadout(int x,int y,int w,int h,const e2::MeterView& v,bool estimate=true){
 bool clip=v.rawClip||v.estimateClip;label(x,y,w,h,signalText(v,estimate&&estimatedMeters),clip?red:v.nearFullScale?amber:dim,10);
}
// Segmented LED meters, with independent peak and clip caps. No image assets.
void meterSegments(int x,int y,int w,int h,const e2::MeterView& v,bool horizontal=false,int index=-1){
 constexpr int count=20;int extent=horizontal?w:h;
 auto pos=[&](int db){return clamp((db+600)*extent/600,0,extent);};
 int level=pos(v.level),peak=pos(v.peak);
 rounded(x,y,w,h,3,well);
 for(int j=0;j<count;j++){
   int start=j*extent/count,end=(j+1)*extent/count-2;
   if(end<=start)continue;
   int color=0x303a38;
   if(level>start)color=v.held&&v.rawClip?0xa35b57:j>=18?amber:j>=14?0x9fce9b:mint;
   if(horizontal)box(x+start,y+1,end-start,h-2,color);else box(x+1,y+h-end,w-2,end-start,color);
 }
 if(v.peak>-600){int p=min(extent-2,peak);if(horizontal)box(x+p,y,2,h,e2::reportedOverload(v.peak)?red:v.nearFullScale?amber:pale);else box(x,y+h-p-2,w,2,e2::reportedOverload(v.peak)?red:v.nearFullScale?amber:pale);}
 if(v.rawClip||v.estimateClip){if(horizontal)box(x+w-4,y,4,h,red);else box(x,y,w,4,red);}
 if(index>=0)hits.push_back({x,y,w,h,[index](int,int){usb.resetMeterHold(index,dataNow.generation);},false});
}
void meterScale(int x,int y,int w,int h){
 for(int db:{0,-12,-24,-36,-48,-60}){int at=y+(-db)*h/60;label(x,at-8,w,16,to_string(db),dim,10);}
}
// Numeric level entry uses the same edit path as dragging and double-click.
struct GainEntry{Pair* pair=nullptr;int side=0,lo=0,hi=0;string typed;bool replace=true;} gainEntry;
void cancelGainEntry(){gainEntry={};}
bool gainKey(int ch){
 if(!gainEntry.pair)return false;
 if(ch==27){cancelGainEntry();return true;}
 if(ch==13||ch==10){
   if(gainEntry.replace){cancelGainEntry();return true;}
   try{size_t n=0;int value=stoi(gainEntry.typed,&n);if(n!=gainEntry.typed.size()||value<gainEntry.lo||value>gainEntry.hi)throw invalid_argument("level");
     auto* p=gainEntry.pair;int side=gainEntry.side;cancelGainEntry();startUndoGesture();editPair(*p,[&]{level(*p,side,value);});
   }catch(...){routeStatus="Enter a level from "+to_string(gainEntry.lo)+" to "+to_string(gainEntry.hi)+" dB";routeError=true;}
   return true;
 }
 if(ch==8||ch==127){if(gainEntry.replace)gainEntry.typed.clear();else if(!gainEntry.typed.empty())gainEntry.typed.pop_back();gainEntry.replace=false;return true;}
 if((ch>='0'&&ch<='9')||ch=='-'||ch=='+'){
   if(gainEntry.replace){gainEntry.typed.clear();gainEntry.replace=false;}
   if(gainEntry.typed.size()<4&&((ch>='0'&&ch<='9')||gainEntry.typed.empty()))gainEntry.typed+=char(ch);
 }
 return true;
}
void gainField(int x,int y,int w,int h,Pair& a,int side,int lo,int hi){
 bool active=gainEntry.pair==&a&&gainEntry.side==side;
 rounded(x,y,w,h,4,active?soft:well,active?mint:border);
 label(x+2,y,w-4,h,active?gainEntry.typed+"|":gainText(a.level[side]),mint,12);
 hits.push_back({x,y,w,h,[&a,side,lo,hi](int,int){gainEntry={&a,side,lo,hi,to_string(a.level[side]),true};routeStatus="Type dB value, Enter applies / Esc cancels";routeError=false;},false,{},[&a,side,lo,hi](int delta){editPair(a,[&]{level(a,side,clamp(a.level[side]+delta,lo,hi));});}});
}
void vFader(Pair& a,int side,int x,int top,int bottom,int lo,int hi){
 int span=bottom-top;auto position=[=](int value){return bottom-int(round((value-lo)*double(span)/(hi-lo)));};
 int y=position(a.level[side]);rounded(x-3,top,6,span+1,3,well);
 if(bottom>y)rounded(x-2,y,4,bottom-y+1,2,mint);
 int zero=position(0);box(x-10,zero,5,1,dim);box(x+5,zero,5,1,dim);
 rounded(x-13,y-8,26,16,3,0xd7e0da,0x5b6864);box(x-8,y,16,1,0x6c7973);
 hits.push_back({x-20,top-9,40,span+19,[&a,side,lo,hi,bottom,span](int,int py){
   editPair(a,[&]{level(a,side,clamp(lo+int(round((bottom-py)*double(hi-lo)/span)),lo,hi));});},true,[&a,side]{editPair(a,[&]{level(a,side,0);});},[&a,side,lo,hi](int delta){editPair(a,[&]{level(a,side,clamp(a.level[side]+delta,lo,hi));});}});
}
void hFader(Pair& a,int side,int x,int y,int w){
 int spot=x+int(round((a.level[side]+90)*w/90.));rounded(x,y-3,w,6,3,well);
 if(spot>x)rounded(x,y-2,spot-x,4,2,mint);
 rounded(spot-7,y-7,14,14,7,0xd7e0da,0x65746c);
 hits.push_back({x-8,y-11,w+16,23,[&a,side,x,w](int px,int){editPair(a,[&]{level(a,side,clamp(-90+int(round((px-x)*90./w)),-90,0));});},true,[&a,side]{editPair(a,[&]{level(a,side,0);});},[&a,side](int delta){editPair(a,[&]{level(a,side,clamp(a.level[side]+delta,-90,0));});}});
}
void pairToggle(Pair& a,int i,bool* member,int x,int y,int w,int h,string text,int color=mint,bool linked=true){
 control(x,y,w,h,text,[&a,i,member,linked]{editPair(a,[&]{member[i]=!member[i];if(linked&&a.link)member[1-i]=member[i];});},member[i],color);
}
void linkControl(Pair& a,int x,int y,int w,int h){control(x,y,w,h,"Link",[&a]{editPair(a,[&]{a.link=!a.link;if(a.link)a.level[1]=a.level[0];});},a.link);}
void panControl(Pair& a,int i,int defaultPan,int x,int y,int w){
 int cx=x+23,cy=y+15,r=13;rounded(cx-r,cy-r,2*r,2*r,r,well,0x586660);
 double angle=a.pan[i]*2.35/50.;int ex=cx+int(round(sin(angle)*9)),ey=cy-int(round(cos(angle)*9));
 stroke(cx,cy,ex,ey,mint,2);
 string p=a.pan[i]==0?"C":string(a.pan[i]<0?"L ":"R ")+to_string(abs(a.pan[i]));
 label(x+42,y,w-44,30,p,dim,11);
 // Relative drag, so touching the knob never jumps the pan value.
 hits.push_back({x+4,y,w-8,30,[&a,i,started=false,startX=0,startY=0,initial=0](int px,int py)mutable{
   if(!started){started=true;startX=px;startY=py;initial=a.pan[i];return;}
   editPair(a,[&]{a.pan[i]=clamp(initial+(px-startX)-(py-startY),-50,50);});
 },true,[&a,i,defaultPan]{editPair(a,[&]{a.pan[i]=defaultPan;});}});
}
void inputPanel(const Layout& l,bool demo=false){
 section(l.inputX,l.upperY,l.inputW,l.upperH);
 label(l.inputX+8,l.upperY+5,70,37,"INPUT",pale,16);
#ifndef _WIN32
 for(int i=0;i<3;i++)control(l.inputX+82+i*81,l.upperY+9,77,29,i==0?"Stereo":i==1?"Mono 1":"Mono 2",[i]{setAnalogMode(i);},analogModeIndex()==i,analogModePending()?amber:mint);
#else
 if(demo){for(int i=0;i<3;i++)control(l.inputX+82+i*81,l.upperY+9,77,29,i==0?"Stereo":i==1?"Mono 1":"Mono 2",[]{},i==0);}else label(l.inputX+80,l.upperY+5,242,37,"Analog 1/2",dim,12);
#endif
 for(int i=0;i<2;i++){
   int x=l.inputCard(i),y=l.cardY;auto& a=d.input;
   inset(x,y,158,l.cardH);label(x+8,y+5,142,24,"IN "+to_string(i+1),pale,15);
   label(x+7,y+35,76,19,"Gain (dB)",dim,11);gainField(x+7,y+55,76,25,a,i,0,20);
   int f=l.inputFader(i);vFader(a,i,f,l.trackTop,l.inputBottom,0,20);
   auto v=signalView(e2::meterIndex(0,i),a.level[i],routing::inputMuted(a,i));
   meterSegments(x+55,l.trackTop,13,l.inputBottom-l.trackTop,v,false,e2::meterIndex(0,i));
   meterScale(x+69,l.trackTop,18,l.inputBottom-l.trackTop);
   signalReadout(x+5,l.inputBottom+12,82,20,v);
   int b=x+87,bw=64,by=y+45,dh=41;
   control(b,by,bw,30,"MON"+knowledgeSuffix(inputKnowledge(dataNow,i,1)),[i]{toggleInput(i,1);},d.monitor[i]);
   control(b,by+dh,bw,30,"48V"+knowledgeSuffix(inputKnowledge(dataNow,i,2)),[i]{toggleInput(i,2);},d.phantom[i],red);
   control(b,by+2*dh,bw,30,"INST"+knowledgeSuffix(inputKnowledge(dataNow,i,3)),[i]{toggleInput(i,3);},d.instrument[i]);
   pairToggle(a,i,a.mute,b,by+3*dh,bw,30,"Mute",red);
   pairToggle(a,i,a.solo,b,by+4*dh,bw,30,"Solo",amber);
   pairToggle(a,i,a.inv,b,by+5*dh,bw,30,"Phase",mint,false);
 }
}
void mixStrip(const Layout& l,int k){
 int x=l.mixCard(k),y=l.cardY,w=l.mixCardW;auto& a=d.mix[d.tab][k];
 inset(x,y,w,l.cardH);
 label(x+8,y+4,w-16,25,array<string,4>{"IN 1 + 2","Playback 1/2","Playback 3/4","Playback 5/6"}[k],pale,15);
 constexpr int half=108;
 for(int i=0;i<2;i++){
   int cx=x+6+i*111;
   label(cx,y+29,half,17,k==0?(i?"IN 2":"IN 1"):(i?"Right":"Left"),dim,11);
   panControl(a,i,k==0?0:i?50:-50,cx+4,y+47,half-8);
   auto v=signalView(e2::meterIndex(array<int,4>{0,1,10,12}[k],i),a.level[i],routing::mixMuted(d,d.tab,k,i));
   signalReadout(cx,y+79,half,16,v);
   meterSegments(x+(i?147:70),l.trackTop,13,l.trackBottom-l.trackTop,v,false,e2::meterIndex(array<int,4>{0,1,10,12}[k],i));
   vFader(a,i,l.mixFader(k,i),l.trackTop,l.trackBottom,-90,12);
   gainField(cx+5,l.trackBottom+12,half-10,25,a,i,-90,12);
   pairToggle(a,i,a.mute,cx,l.trackBottom+43,52,24,"Mute",red);
   pairToggle(a,i,a.solo,cx+56,l.trackBottom+43,52,24,"Solo",amber);
   pairToggle(a,i,a.inv,cx,l.trackBottom+71,half,24,"Phase",mint,false);
 }
 meterScale(x+92,l.trackTop,47,l.trackBottom-l.trackTop);
 linkControl(a,x+8,l.trackBottom+97,w-16,22);
}
void destinationPanel(const Layout& l,int k){
 int x=l.dest(k),y=l.lowerY,w=l.destW;auto& a=d.out[k];
 section(x,y,w,l.lowerH);
 label(x+8,y+5,145,30,array<string,3>{"Loopback 1/2","Loopback 3/4","Output 1/2"}[k],pale,15);
 bool selectedMix=a.route==16*(d.tab+1),direct=routing::sourceBus(a.route)<0;
 control(x+161,y+7,w-171,28,routeName(a.route)+(direct?" (direct)":"")+"   v",[k]{selectOutput(k);},selectedMix||direct,direct?amber:mint);
 label(x+36,y+36,123,18,"Gain (dB)",dim,10);label(x+248,y+36,175,18,estimatedMeters?"POST est. (dBFS)":"HID dBFS",dim,10);
 for(int i=0;i<2;i++){
   int cy=l.destRow(i);
   label(x+9,cy-11,23,23,i?"R":"L",pale,12);
   hFader(a,i,l.destSlider(k),cy,124);
   gainField(x+179,cy-12,65,24,a,i,-90,0);
   auto v=signalView(e2::meterIndex(k==2?3:5+2*k,i),a.level[i],a.mute[i]);
   meterSegments(x+252,cy-7,105,14,v,true,e2::meterIndex(k==2?3:5+2*k,i));signalReadout(x+359,cy-11,69,23,v);
 }
 box(x+10,y+130,w-20,1,border);
 if(k<2){
   pairToggle(a,0,a.mute,x+12,y+148,100,29,"Mute L",red);
   pairToggle(a,1,a.mute,x+120,y+148,100,29,"Mute R",red);
   linkControl(a,x+228,y+148,w-240,29);
   label(x+12,y+181,w-24,24,"Source: "+routeName(a.route),dim,11);
 }else{
   pairToggle(a,0,a.mute,x+10,y+139,58,26,"Mute L",red);
   pairToggle(a,1,a.mute,x+72,y+139,58,26,"Mute R",red);
   control(x+134,y+139,48,26,"Line",[]{toggleOutput(false);},d.line);
   control(x+186,y+139,62,26,"Phones",[]{toggleOutput(true);},d.hp);
   control(x+252,y+139,111,26,string("HP Gain: ")+(d.phoneGain?"High":"Low")+knowledgeSuffix(gainKnowledge(dataNow)),togglePhoneGain,d.phoneGain,amber,11);
   linkControl(a,x+367,y+139,w-377,26);
   auto m=dataNow.monitorMix;bool known=dataNow.ready()&&m.at!=e2::Clock::time_point{};
   int value=clamp(m.value,0,100),left=x+137,len=167,cy=y+189;
   label(x+8,cy-12,125,24,"Monitor Mix",dim,12);rounded(left,cy-3,len,6,3,well);
   box(left+len/2,cy-6,1,12,dim);
   if(known)rounded(left+len*value/100-5,cy-5,10,10,5,mint);
   label(x+307,cy-12,116,24,known?"IN "+to_string(100-value)+" / PB "+to_string(value):"--",dim,11);
 }
}
#include "windows.inc"
bool refreshDevice(){
 dataNow=usb.snapshot();syncHardware(dataNow);
 static uint64_t seenGeneration=0;static bool wasReady=false;
 static int attempts=0;static auto lastAttempt=e2::Clock::time_point{};
 bool ready=dataNow.ready();
 if(seenGeneration!=dataNow.generation||wasReady!=ready){
   // A previous connection cannot replay pending edits into the next connection.
   liveMix.discard();mixInitialized={};dragging={};cancelGainEntry();clearUndo();
   if(liveMix.active()){routeStatus=ready?"Connected / ? last saved, * sent / hardware events synced":"Device reconnecting / no settings sent";routeError=!ready;}
   seenGeneration=dataNow.generation;wasReady=ready;attempts=0;lastAttempt={};
 }
 // One request on a new connection, with one timed retry if no acknowledgement.
 if(ready&&liveMix.active()&&!dataNow.handshakeKind()&&attempts<2&&e2::Clock::now()-lastAttempt>chrono::seconds(4)){
   liveMix.requestConnection(dataNow.generation);lastAttempt=e2::Clock::now();++attempts;
 }
 if(auto result=liveMix.poll()){
   routeError=!*result;if(!*result){mixInitialized={};clearUndo();}
   routeStatus=*result?"USB sent to E2x2":"USB write failed or incomplete. Check connection and mixer.";
 }
 bool live=dataNow.connected&&e2::Clock::now()-dataNow.last<chrono::milliseconds(500);
 status=live?(dataNow.handshakeKind()?"Connected":attempts>=2&&e2::Clock::now()-lastAttempt>chrono::seconds(4)?(dataNow.requestWrite<0?"USB write failed":"HID / no reply"):"HID / syncing"):dataNow.connected&&dataNow.good?"HID / no data":dataNow.error?"HID retry / "+to_string(dataNow.error):"Connecting";
 return live;
}
void draw(int w,int h,bool demo=false){
 Layout l(w,h);bool live=demo?true:refreshDevice();
 if(!demo&&mixerBlocked()){
   hits.clear();dragging={};cancelGainEntry();box(0,0,w+1,h+1,bg);
   int cx=w/2,cy=h/2;
   rounded(cx-235,cy-116,470,232,12,card,border);
   rounded(cx-28,cy-88,56,48,7,well,border);
   for(int i=0;i<3;i++){int x=cx-17+i*17;stroke(x,cy-77,x,cy-51,dim,2);rounded(x-5,cy-72+i*6,10,6,2,mint);}
   label(cx-220,cy-28,440,38,waitingMessage(),pale,22);
   label(cx-220,cy+18,440,28,"TOPPING E2x2",dim,15);
   label(cx-220,cy+55,440,30,"E2Mix will open automatically when ready",dim,12);
   return;
 }
 hits.clear();box(0,0,w+1,h+1,bg);box(0,0,w,54,0x191e20);box(0,53,w,1,border);
 label(12,0,88,54,"E2Mix",pale,23);label(103,0,117,54,"TOPPING E2x2",dim,12);
 control(232,12,176,30,demo?"Connected":status,probe,dataNow.handshakeKind()!=0&&live);
 control(416,12,152,30,demo?"RATE 48000 AUTO":clockRateLabel(),[]{clockMenu(false);});
 control(576,12,174,30,demo?"QUANTUM 1024 AUTO":clockBufferLabel(),[]{clockMenu(true);});
 control(758,12,128,30,"System audio",audioMenu);control(894,12,100,30,"Presets",presetMenu);
 control(1002,12,97,30,"Save preset",[]{choose(true);});control(1107,12,150,30,"Settings  "+to_string(zoom)+"%",settings);
 label(1261,0,66,54,"0.29.0",dim,12);
 inputPanel(l,demo);section(l.mixX,l.upperY,l.mixW,l.upperH);
 label(l.mixX+8,l.upperY+5,110,37,"MIXER",pale,16);
 for(int i=0;i<3;i++)control(l.tab(i),l.upperY+9,78,29,"Mix "+string(1,'A'+i),[i]{d.tab=i;
#ifdef _WIN32
 windowsMode=false;
#endif
 },!windowsMode&&d.tab==i);
#ifdef _WIN32
 control(l.mixX+395,l.upperY+9,110,29,"Windows",openAudio,windowsMode);
#endif
 control(l.mixX+l.mixW-130,l.upperY+9,120,29,estimatedMeters?"POST est. dBFS":"HID dBFS",toggleMeterMode,true,estimatedMeters?amber:mint);
#ifdef _WIN32
 if(windowsMode){refreshAudio();for(int i=0;i<3;i++)windowsStrip(l,i);int x=l.mixCard(3);inset(x,l.cardY,l.mixCardW,l.cardH);label(x+10,l.cardY+10,l.mixCardW-20,26,"Windows audio",pale,15);label(x+10,l.cardY+55,l.mixCardW-20,22,"Playback volume",dim,12);label(x+10,l.cardY+85,l.mixCardW-20,22,"ASIO may bypass this",dim,12);}
 else
#endif
 for(int i=0;i<4;i++)mixStrip(l,i);
 for(int k=0;k<3;k++)destinationPanel(l,k);
 box(12,h-30,w-24,1,border);
 label(12,h-28,405,27,mixDestination(d,d.tab),dim,11);
 label(423,h-28,630,27,routeStatus,routeError?red:dim,11);
 label(1060,h-28,dataNow.bad?177:267,27,note,dim,11);if(dataNow.bad)label(1237,h-28,90,27,"Rejected: "+to_string(dataNow.bad),red,10);
}
