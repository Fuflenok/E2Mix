#ifdef _WIN32
bool windowsMode=false;
struct OutputState{
 int percent=0;bool muted=false,ready=false;
 bool refresh(Endpoint ep){
   float volume=0;BOOL mute=FALSE;
   ready=ep&&SUCCEEDED(ep->GetMasterVolumeLevelScalar(&volume))&&SUCCEEDED(ep->GetMute(&mute));
   if(ready){percent=int(round(volume*100));muted=mute!=FALSE;}
   return ready;
 }
};
array<Endpoint,3> systemOutputs;
array<OutputState,3> current;
ULONGLONG nextRead=0;
void refreshAudio(){
 if(GetTickCount64()<nextRead)return;
 nextRead=GetTickCount64()+350;
 for(int k=0;k<3;k++)current[k].refresh(systemOutputs[k]);
}
void openAudio(){
 systemOutputs=outputs();nextRead=0;refreshAudio();windowsMode=true;
}
void changeAudio(int k,int pct){
 auto ep=systemOutputs[k];auto &s=current[k];
 if(!s.refresh(ep)){note="Endpoint unavailable. Click WINDOWS to retry.";return;}
 bool toggle=pct<0,target=!s.muted;
 HRESULT result=toggle?ep->SetMute(target,nullptr):ep->SetMasterVolumeLevelScalar(clamp(pct,0,100)/100.f,nullptr);
 if(FAILED(result)||!s.refresh(ep)||(toggle?s.muted!=target:abs(s.percent-pct)>1)){
    note="Windows did not confirm the change";return;
 }
 note=playbackName(k)+"   /   "+to_string(s.percent)+"%"+(s.muted?"   MUTED":"   ON");
}
void windowsStrip(const Layout& l,int k){
 int x=l.mixCard(k),w=l.mixCardW,c=x+w/2,top=l.trackTop,bottom=l.trackBottom,span=bottom-top;
 auto &s=current[k];inset(x,l.cardY,w,l.cardH);
 label(x+8,l.cardY+5,w-16,27,playbackName(k),pale,15);
 label(x+8,l.cardY+40,w-16,24,"Windows stereo",dim,12);
 if(!s.ready){label(x+8,top,w-16,30,"Unavailable",dim,13);return;}
 rounded(c-3,top,6,span+1,3,well);int y=bottom-s.percent*span/100;
 if(y<bottom)rounded(c-2,y,4,bottom-y+1,2,mint);
 rounded(c-13,y-8,26,16,3,0xd7e0da,0x65746c);
 if(k==0){meterSegments(c+38,top,12,span,signalView(1,0,false,false));meterSegments(c+54,top,12,span,signalView(2,0,false,false));}
 hits.push_back({c-22,top-9,44,span+19,[=](int,int py){changeAudio(k,clamp(int(round(100.*(bottom-py)/span)),0,100));},true});
 label(x+8,bottom+12,w-16,25,to_string(s.percent)+"%",mint,15);
 control(x+12,bottom+43,w-24,28,s.muted?"Unmute":"Mute",[k]{changeAudio(k,-1);},s.muted,red);
}
#else
constexpr bool windowsMode=false;
#endif
