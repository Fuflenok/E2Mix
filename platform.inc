#ifdef _WIN32
struct BackBuffer {
 HDC mem=nullptr; HBITMAP image=nullptr; HGDIOBJ original=nullptr;
 int width=0,height=0;
 void clear(){
   if(mem&&original)SelectObject(mem,original);
   if(image)DeleteObject(image);
   if(mem)DeleteDC(mem);
   mem=nullptr;image=nullptr;original=nullptr;
 }
 bool fit(HDC out,int w,int h){
   if(image&&width==w&&height==h)return true;
   clear();
   mem=CreateCompatibleDC(out);image=CreateCompatibleBitmap(out,w,h);
   if(!mem||!image){clear();return false;}
   original=SelectObject(mem,image);width=w;height=h;
   return true;
 }
 ~BackBuffer(){clear();}
} buffer;
constexpr DWORD style=WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX;
wstring ini(){
 wchar_t dir[MAX_PATH]{};
 if(!GetEnvironmentVariableW(L"LOCALAPPDATA",dir,MAX_PATH))return {};
 return wstring(dir)+L"\\E2Mix.ini";
}
void toggleMeterMode(){estimatedMeters=!estimatedMeters;WritePrivateProfileStringW(L"Display",L"PostMeters",estimatedMeters?L"1":L"0",ini().c_str());}
void saveWindowPosition(){
 if(!wnd||IsIconic(wnd)||offlineUiTest)return;RECT r{};if(!GetWindowRect(wnd,&r))return;
 WritePrivateProfileStringW(L"Display",L"WindowX",to_wstring(r.left).c_str(),ini().c_str());
 WritePrivateProfileStringW(L"Display",L"WindowY",to_wstring(r.top).c_str(),ini().c_str());
}
SIZE sizeFor(int percent){
 RECT r{0,0,MulDiv(W,dpi*percent,9600),MulDiv(H,dpi*percent,9600)};
 AdjustWindowRectExForDpi(&r,style,FALSE,0,dpi);
 return {r.right-r.left,r.bottom-r.top};
}
RECT workArea(HWND h){
 MONITORINFO mi{sizeof(mi)};
 GetMonitorInfoW(MonitorFromWindow(h,MONITOR_DEFAULTTOPRIMARY),&mi);
 return mi.rcWork;
}
bool fits(int z,RECT a){
 auto sz=sizeFor(z);
 return sz.cx<=a.right-a.left&&sz.cy<=a.bottom-a.top;
}
void applyZoom(int requested,RECT a,int x,int y){
 zoom=scales[0];
 for(int z:scales)if(z<=requested&&fits(z,a))zoom=z;
 auto sz=sizeFor(zoom);
 SetWindowPos(wnd,nullptr,clamp<long>(x,a.left,max(a.left,a.right-sz.cx)),clamp<long>(y,a.top,max(a.top,a.bottom-sz.cy)),sz.cx,sz.cy,SWP_NOACTIVATE|SWP_NOZORDER);
 InvalidateRect(wnd,nullptr,FALSE);
}
void presetMenu(){
 auto menu=CreatePopupMenu();auto paths=workspace::presets(workspace::presetDirectory());
 AppendMenuW(menu,MF_STRING,1,L"Open and apply file...");
 AppendMenuW(menu,MF_STRING,2,L"Load draft only...");
 AppendMenuW(menu,MF_STRING,3,L"Manage preset folder...");
 AppendMenuW(menu,MF_STRING|(canUndo()?0:MF_GRAYED),5,L"Undo last change\tCtrl+Z");
 AppendMenuW(menu,MF_STRING|(usb.snapshot().ready()?0:MF_GRAYED),4,L"Reset mixer to defaults (0 dB outputs)");AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
 for(size_t i=0;i<paths.size()&&i<500;i++)AppendMenuW(menu,MF_STRING,1000+i,paths[i].stem().c_str());
 if(paths.empty())AppendMenuW(menu,MF_GRAYED,0,L"No saved presets");
 POINT pt{};GetCursorPos(&pt);int chosen=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY,pt.x,pt.y,0,wnd,nullptr);DestroyMenu(menu);
 if(mixerBlocked())return;
 if(chosen==1)choose(false,true);else if(chosen==2)choose(false);else if(chosen==3){
   try{auto path=workspace::presetDirectory();if(!path.empty()){fs::create_directories(path);ShellExecuteW(wnd,L"open",path.c_str(),nullptr,nullptr,SW_SHOWNORMAL);}}catch(...){note="Cannot open preset folder";}
 }else if(chosen==4)resetMixer();else if(chosen==5)undoLast();else if(chosen>=1000&&size_t(chosen-1000)<paths.size())applyPresetFile(paths[chosen-1000]);
}
void settings(){
 auto menu=CreatePopupMenu();auto a=workArea(wnd);
 AppendMenuW(menu,MF_DISABLED,0,L"Interface scale");
 for(int z:scales)AppendMenuW(menu,MF_STRING|(z==zoom?MF_CHECKED:0)|(fits(z,a)?0:MF_GRAYED),z,(to_wstring(z)+L"%").c_str());
 AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
 AppendMenuW(menu,MF_STRING|(autoApplyOnStartup?MF_CHECKED:0),400,L"Apply last workspace on startup");
 AppendMenuW(menu,MF_STRING|(autoApplyOnReconnect?MF_CHECKED:0),402,L"Restore mixer on USB reconnect");
 AppendMenuW(menu,MF_STRING|(restoreSensitiveOnStartup?MF_CHECKED:0),401,L"Restore 48V / high headphone gain on startup");
 auto snapshot=usb.snapshot();
 auto deviceMenu=CreatePopupMenu();
 for(int i=0;i<3;i++){
   if(i>0)AppendMenuW(deviceMenu,MF_SEPARATOR,0,nullptr);
   bool observed=false;int value=deviceSettingValue(snapshot,i,observed);
   auto flags=MF_STRING|(snapshot.ready()?0:MF_GRAYED);
   if(i>0&&value>=0){
     auto text=winrt::to_hstring(string(deviceSettingNames[i])+(!observed?" *":""));
     AppendMenuW(deviceMenu,flags|(value==1?MF_CHECKED:0),500+i*10+1-value,text.c_str());
   }else{
     AppendMenuW(deviceMenu,MF_DISABLED,0,winrt::to_hstring(deviceSettingLabel(snapshot,i)).c_str());
     for(int v=0;v<=(i==0?2:1);v++){
       string name=i==0?brightnessNames[v]:v?"On":"Off";
       AppendMenuW(deviceMenu,flags|(v==value?MF_CHECKED:0),500+i*10+v,winrt::to_hstring(name).c_str());
     }
   }
 }
 AppendMenuW(menu,MF_POPUP,(UINT_PTR)deviceMenu,L"Device settings");
 AppendMenuW(menu,MF_DISABLED,0,winrt::to_hstring(string("Connection: ")+(snapshot.handshakeKind()==1?"ACK":snapshot.handshakeKind()==2?"status reply":snapshot.requestWrite<0?"write failed":"awaiting response")).c_str());
 AppendMenuW(menu,MF_DISABLED,0,winrt::to_hstring("Hardware: "+e2::versionLabel(snapshot.hardwareVersion)).c_str());
 AppendMenuW(menu,MF_DISABLED,0,winrt::to_hstring("Firmware: "+e2::versionLabel(snapshot.firmwareVersion)).c_str());
 POINT pt{px(W-160),px(43)};ClientToScreen(wnd,&pt);
 int chosen=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY,pt.x,pt.y,0,wnd,nullptr);
 DestroyMenu(menu);
 if(mixerBlocked())return;
 if(chosen>=500&&chosen<=521){setDeviceSetting((chosen-500)/10,(chosen-500)%10);return;}
 if(chosen==400){
   autoApplyOnStartup=!autoApplyOnStartup;WritePrivateProfileStringW(L"Startup",L"ApplyWorkspace",autoApplyOnStartup?L"1":L"0",ini().c_str());note="Startup setting saved";return;
 }
 if(chosen==402){autoApplyOnReconnect=!autoApplyOnReconnect;WritePrivateProfileStringW(L"Startup",L"RestoreOnReconnect",autoApplyOnReconnect?L"1":L"0",ini().c_str());note="Reconnect setting saved";return;}
 if(chosen==401){restoreSensitiveOnStartup=!restoreSensitiveOnStartup;WritePrivateProfileStringW(L"Startup",L"RestoreSensitive",restoreSensitiveOnStartup?L"1":L"0",ini().c_str());note="Startup setting saved";return;}
 if(chosen){
   RECT r{};GetWindowRect(wnd,&r);applyZoom(chosen,a,r.left,r.top);
   if(!WritePrivateProfileStringW(L"Display",L"Scale",to_wstring(zoom).c_str(),ini().c_str()))note="Could not save scale";
 }
}
LRESULT CALLBACK handler(HWND h,UINT m,WPARAM w,LPARAM l){
 RECT r;GetClientRect(h,&r);
 int x=dip(short(LOWORD(l))),y=dip(short(HIWORD(l)));
 switch(m){
 case WM_DPICHANGED:{
   dpi=LOWORD(w);
   RECT *rect=reinterpret_cast<RECT*>(l);
   MONITORINFO mi{sizeof(mi)};
   GetMonitorInfoW(MonitorFromRect(rect,MONITOR_DEFAULTTONEAREST),&mi);
   if(wnd)applyZoom(zoom,mi.rcWork,rect->left,rect->top);
   return 0;}
 case WM_ERASEBKGND:return 1;
 case WM_SIZE:
   dragging={};hits.clear();
   if(GetCapture()==h)ReleaseCapture();
   if(w!=SIZE_MINIMIZED) InvalidateRect(h,nullptr,FALSE);
   return 0;
 case WM_CHAR:if(blockMixerInput())return 0;if(gainKey(int(w))){InvalidateRect(h,NULL,FALSE);return 0;}break;
 case WM_KEYDOWN:if((GetKeyState(VK_CONTROL)&0x8000)&&(w=='Z'||w=='S')){
   if(!blockMixerInput()){if(w=='Z')undoLast();else{dragging={};cancelGainEntry();choose(true);}InvalidateRect(h,NULL,FALSE);}return 0;
 }break;
 case WM_MOUSEWHEEL:{POINT p{short(LOWORD(l)),short(HIWORD(l))};ScreenToClient(h,&p);
   wheelAt(dip(p.x),dip(p.y),GET_WHEEL_DELTA_WPARAM(w)/WHEEL_DELTA,(GET_KEYSTATE_WPARAM(w)&MK_SHIFT)!=0);InvalidateRect(h,NULL,FALSE);return 0;}
 case WM_LBUTTONDBLCLK:
 case WM_LBUTTONDOWN:press(x,y,m==WM_LBUTTONDBLCLK);if(dragging)SetCapture(h);InvalidateRect(h,NULL,FALSE);return 0;
 case WM_MOUSEMOVE:if(!blockMixerInput()&&dragging&&(w&MK_LBUTTON)){dragging(x,y);InvalidateRect(h,NULL,FALSE);}return 0;
 case WM_CAPTURECHANGED:dragging={};return 0;
 case WM_LBUTTONUP:dragging={};ReleaseCapture();return 0;
 case WM_TIMER:refreshDevice();refreshClock();maybeApplyStartup();if(blockMixerInput())EndMenu();persistSession();if(!IsIconic(h))InvalidateRect(h,NULL,FALSE);return 0;
 case WM_DESTROY:KillTimer(h,1);PostQuitMessage(0);return 0;
 case WM_EXITSIZEMOVE:saveWindowPosition();return 0;
 case WM_CLOSE:if(startupInProgress)startupCancel=true;saveWindowPosition();persistSession(true);DestroyWindow(h);return 0;
 case WM_PAINT:{
 PAINTSTRUCT ps;auto out=BeginPaint(h,&ps);
 if(r.right>0&&r.bottom>0){
   bool buffered=buffer.fit(out,r.right,r.bottom);
   dc=buffered?buffer.mem:out;
   draw(W,H);
   if(buffered)BitBlt(out,0,0,r.right,r.bottom,dc,0,0,SRCCOPY);
 }
 EndPaint(h,&ps);return 0;}
 }
 return DefWindowProcW(h,m,w,l);
}
// Offline render of the real layout for visual regression checks. No device I/O.
int studioPreview(){
 dpi=96;zoom=100;auto now=e2::Clock::now();dataNow={};dataNow.connected=true;dataNow.generation=1;dataNow.last=now;dataNow.requestWrite=1;dataNow.responseMask=0x7e;
 dataNow.monitorMix={50,now};
 for(int i=0;i<14;i++){int v=-100-(i*47)%350;dataNow.meters[i].observe(v+35,now-chrono::milliseconds(80));dataNow.meters[i].observe(v,now);}
 d.input.level[0]=6;d.input.level[1]=3;d.monitor[0]=true;d.mix[0][1].level[0]=-8;d.mix[0][1].level[1]=-8;d.out[0].route=16;
 BITMAPINFO info{};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);info.bmiHeader.biWidth=W;info.bmiHeader.biHeight=-H;info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;info.bmiHeader.biCompression=BI_RGB;
 void* bits=nullptr;HDC mem=CreateCompatibleDC(nullptr);HBITMAP image=CreateDIBSection(mem,&info,DIB_RGB_COLORS,&bits,nullptr,0);
 if(!mem||!image||!bits)return 1;auto prev=SelectObject(mem,image);dc=mem;draw(W,H,true);GdiFlush();
 BITMAPFILEHEADER header{};header.bfType=0x4d42;header.bfOffBits=sizeof(header)+sizeof(BITMAPINFOHEADER);header.bfSize=header.bfOffBits+W*H*4;
 ofstream out("studio-preview.bmp",ios::binary);out.write(reinterpret_cast<char*>(&header),sizeof(header));out.write(reinterpret_cast<char*>(&info.bmiHeader),sizeof(BITMAPINFOHEADER));out.write(reinterpret_cast<char*>(bits),W*H*4);out.close();
 SelectObject(mem,prev);DeleteObject(image);DeleteDC(mem);dc=nullptr;return out?0:2;
}
int WINAPI WinMain(HINSTANCE ins,HINSTANCE,LPSTR args,int){
 winrt::init_apartment(winrt::apartment_type::single_threaded);if(string(args)=="--preview")return studioPreview();SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);dpi=GetDpiForSystem();autoApplyOnStartup=GetPrivateProfileIntW(L"Startup",L"ApplyWorkspace",0,ini().c_str())!=0;restoreSensitiveOnStartup=GetPrivateProfileIntW(L"Startup",L"RestoreSensitive",0,ini().c_str())!=0;autoApplyOnReconnect=GetPrivateProfileIntW(L"Startup",L"RestoreOnReconnect",0,ini().c_str())!=0;if(string(args)!="--test")probe();
 if(string(args)!="--test"&&!restoreSession())try{
 fs::path dir=LR"(C:\Program Files\TOPPING Pro\TOPPING Professional Control Center\TPwork)";
 fs::path best;for(auto&f:fs::directory_iterator(dir))
 if(f.path().extension()==".TPwork"&&(best.empty()||f.last_write_time()>fs::last_write_time(best)))best=f.path();
 if(!best.empty())openFile(best);
 }catch(...){}
 WNDCLASSW cls{};cls.style=CS_HREDRAW|CS_VREDRAW|CS_DBLCLKS;cls.hInstance=ins;cls.lpszClassName=L"E2MixWindow";cls.lpfnWndProc=handler;cls.hCursor=LoadCursor(NULL,IDC_ARROW);
 if(!RegisterClassW(&cls))return 1;
 auto area=workArea(nullptr);
 zoom=scales[0];int pref=GetPrivateProfileIntW(L"Display",L"Scale",100,ini().c_str());
 for(int z:scales)if(z<=pref&&fits(z,area))zoom=z;
 auto sz=sizeFor(zoom);
 wnd=CreateWindowW(cls.lpszClassName,L"E2Mix 0.29.0   /   E2x2",style,area.left+(area.right-area.left-sz.cx)/2,area.top+(area.bottom-area.top-sz.cy)/2,sz.cx,sz.cy,NULL,NULL,ins,NULL);
 if(!wnd)return 2;
 if(string(args)!="--test"){
   estimatedMeters=GetPrivateProfileIntW(L"Display",L"PostMeters",1,ini().c_str())!=0;
   constexpr int absent=0x7fffffff;
   int x=int(GetPrivateProfileIntW(L"Display",L"WindowX",absent,ini().c_str())),y=int(GetPrivateProfileIntW(L"Display",L"WindowY",absent,ini().c_str()));
   if(x!=absent&&y!=absent){POINT p{x,y};MONITORINFO mi{sizeof(mi)};if(GetMonitorInfoW(MonitorFromPoint(p,MONITOR_DEFAULTTONEAREST),&mi))applyZoom(pref,mi.rcWork,x,y);}
 }
 if(string(args)=="--test"){
   array<unsigned char,0x410> identity{};
   memcpy(identity.data(),"E2x2",5);if(!driverclock::exactName(identity))return 16;
   memcpy(identity.data(),"E2x2 OTG",9);if(driverclock::exactName(identity))return 17;
   if(matchEndpoint(L"E2x2",L"Playback 3/4")!=1||matchEndpoint(L"E2x2 OTG",L"Playback 1/2")!=-1)return 10;
   if(GetWindowLongW(wnd,GWL_STYLE)&(WS_THICKFRAME|WS_MAXIMIZEBOX))return 3;
   Layout l(W,H);
   // Offline UI must ignore stale hit targets and abandon active edits.
   bool clicked=false;hits.push_back({0,0,100,100,[&](int,int){clicked=true;},false});
   dragging=[&](int,int){clicked=true;};press(10,10);
   if(clicked||dragging||!hits.empty()||!mixerBlocked())return 29;
   SendMessageW(wnd,WM_PAINT,0,0);if(!hits.empty())return 30;
   offlineUiTest=true;
   for(int z:scales){
     if(!fits(z,area))continue;
     applyZoom(z,area,area.left,area.top);
     RECT r{};GetClientRect(wnd,&r);
     if(zoom!=z||r.right!=px(W)||r.bottom!=px(H))return z;
     SendMessageW(wnd,WM_PAINT,0,0);
     d.tab=0;press(l.tab(1)+25,l.upperY+22);if(d.tab!=1)return 5;
     SendMessageW(wnd,WM_PAINT,0,0);
     press(l.mixFader(1,0),l.trackTop);
     if(!dragging||d.mix[1][1].level[0]!=12)return 6;
     dragging(0,l.trackBottom);if(d.mix[1][1].level[0]!=-90)return 7;dragging={};
     press(l.inputFader(0),l.trackTop);if(!dragging||d.input.level[0]!=20)return 14;
     dragging(0,l.inputBottom);dragging={};if(d.input.level[0]!=0)return 15;
     for(int k=0;k<3;k++){
       press(l.destSlider(k)+124,l.destRow(0));if(!dragging||d.out[k].level[0]!=0)return 12;
       dragging(l.destSlider(k),0);dragging={};if(d.out[k].level[0]!=-90)return 13;
     }
     auto dbl=[&](int x,int y){SendMessageW(wnd,WM_LBUTTONDBLCLK,MK_LBUTTON,MAKELPARAM(px(x),px(y)));};
     d.input.level[0]=14;d.input.level[1]=7;d.input.mute[0]=true;
     dbl(l.inputFader(0),l.trackTop+40);if(d.input.level[0]!=0||d.input.level[1]!=7||!d.input.mute[0]||dragging)return 18;
     for(int bus=0;bus<3;bus++){
       d.tab=bus;SendMessageW(wnd,WM_PAINT,0,0);
       for(int k=0;k<4;k++){
         auto& p=d.mix[bus][k];p.link=false;p.level[0]=-25;p.level[1]=-35;
         dbl(l.mixFader(k,1),l.trackTop+40);if(p.level[0]!=-25||p.level[1]!=0||dragging)return 19;
         p.link=true;p.level[0]=p.level[1]=-30;p.pan[0]=7;p.mute[0]=true;
         dbl(l.mixFader(k,0),l.trackTop+40);if(p.level[0]!=0||p.level[1]!=0||p.pan[0]!=7||!p.mute[0]||dragging)return 20;
         dbl(l.mixCard(k)+30,l.cardY+60);if(p.pan[0]!=(k==0?0:-50))return 22;
       }
     }
     for(int k=0;k<3;k++){
       auto& p=d.out[k];p.level[0]=p.level[1]=-40;p.link=true;
       dbl(l.destSlider(k)+45,l.destRow(1));if(p.level[0]!=0||p.level[1]!=0||dragging)return 21;
     }
     d.tab=0;SendMessageW(wnd,WM_PAINT,0,0);
     d.mix[0][1].pan[0]=-20;int panX=l.mixCard(1)+30,panY=l.cardY+60;
     press(panX,panY);if(!dragging||d.mix[0][1].pan[0]!=-20)return 27;
     dragging(panX+12,panY);dragging={};if(d.mix[0][1].pan[0]!=-8)return 28;
     auto& numeric=d.mix[0][1];numeric.link=true;numeric.level[0]=numeric.level[1]=-5;
     press(l.mixCard(1)+40,l.trackBottom+23);if(!gainEntry.pair)return 24;
     gainKey('-');gainKey('1');gainKey('7');gainKey(13);if(numeric.level[0]!=-17||numeric.level[1]!=-17||gainEntry.pair)return 25;
     press(l.mixCard(1)+40,l.trackBottom+23);gainKey('9');gainKey('9');gainKey(13);if(numeric.level[0]!=-17||!gainEntry.pair)return 26;gainKey(27);
     wheelAt(l.mixFader(1,0),l.trackTop+40,1,false);if(numeric.level[0]!=-16||numeric.level[1]!=-16||!canUndo())return 31;
     wheelAt(l.mixFader(1,0),l.trackTop+40,1,true);if(numeric.level[0]!=-11||numeric.level[1]!=-11)return 32;
     undoLast();if(numeric.level[0]!=-16||numeric.level[1]!=-16||canUndo())return 33;
     press(l.mixFader(1,0),l.trackTop);if(!dragging)return 34;dragging(0,l.trackBottom);dragging={};
     if(numeric.level[0]!=-90)return 35;undoLast();if(numeric.level[0]!=-16||numeric.level[1]!=-16)return 36;
     for(auto& hit:hits)if(hit.x<0||hit.y<0||hit.x+hit.w>W||hit.y+hit.h>H)return 23;
   }
 for(auto ep:outputs()){
    OutputState o;if(ep&&!o.refresh(ep))return 11;
 }
 DestroyWindow(wnd);return 0;
 }
 liveMix.start(sameConnection,[](uint64_t g){return usb.beginHandshake(g);},[](uint64_t g,bool ok){usb.finishHandshake(g,ok);});SetTimer(wnd,1,50,NULL);ShowWindow(wnd,SW_SHOW);MSG msg;
 while(GetMessageW(&msg,NULL,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}return 0;
}
#else
#include <QLocalServer>
#include <QLocalSocket>
#include <QLockFile>
#include <QSystemTrayIcon>
#include <QSaveFile>
#include <QStandardPaths>
#include <QSettings>
#include <QWheelEvent>
QWidget* windowPanel;
void toggleMeterMode(){estimatedMeters=!estimatedMeters;QSettings("E2Mix","E2Mix").setValue("PostMeters",estimatedMeters);}
#include "pipewire.inc"
bool fits(int z){
 auto space=windowPanel->screen()->availableGeometry().size();
 return W*z/100<=space.width()-16&&H*z/100<=space.height()-48;
}
void applyZoom(int wanted){
 zoom=scales[0];for(int z:scales)if(z<=wanted&&fits(z))zoom=z;
 auto area=windowPanel->screen()->availableGeometry();
 windowPanel->setFixedSize(qRound(W*zoom/100.),qRound(H*zoom/100.));
 auto frame=windowPanel->frameGeometry();
 windowPanel->move(max(area.left(),min(frame.left(),area.right()-frame.width()+1)),max(area.top(),min(frame.top(),area.bottom()-frame.height()+1)));
}
QString autostartPath(){
 return QDir(QStandardPaths::writableLocation(QStandardPaths::ConfigLocation)).filePath("autostart/e2mix-autostart.desktop");
}
bool loginAutostart(){
 auto path=autostartPath();
 if(QFileInfo::exists(path)){
   QSettings entry(path,QSettings::IniFormat);entry.beginGroup("Desktop Entry");
   if(entry.value("Hidden",false).toBool()||!entry.value("X-GNOME-Autostart-enabled",true).toBool())return false;
 }
 return true; // Installed package provides the system-wide default entry.
}
bool setLoginAutostart(bool enabled){
 auto path=autostartPath();if(!QDir().mkpath(QFileInfo(path).absolutePath()))return false;
 QSaveFile file(path);
 QByteArray contents="[Desktop Entry]\nType=Application\nName=E2Mix\nComment=TOPPING E2x2 background mixer\nExec=E2Mix --background\nTryExec=E2Mix\nIcon=e2mix\nTerminal=false\n";
 contents+=enabled?"Hidden=false\nX-GNOME-Autostart-enabled=true\n":"Hidden=true\nX-GNOME-Autostart-enabled=false\n";
 return file.open(QIODevice::WriteOnly)&&file.write(contents)==contents.size()&&file.commit();
}
QIcon mixerIcon(){
 auto themed=QIcon::fromTheme("e2mix");
 if(!themed.isNull())return themed;
 auto installed=QDir(QCoreApplication::applicationDirPath()).absoluteFilePath("../share/icons/hicolor/128x128/apps/e2mix.png");
 auto icon=QIcon(QFileInfo::exists(installed)?installed:QCoreApplication::applicationDirPath()+"/e2mix.png");
 if(!icon.isNull())return icon;
 QPixmap pix(48,48);pix.fill(Qt::transparent);QPainter painter(&pix);
 painter.setRenderHint(QPainter::Antialiasing);painter.setPen(Qt::NoPen);painter.setBrush(QColor(35,40,48));painter.drawRoundedRect(1,1,46,46,10,10);
 for(int i=0;i<3;i++){int x=11+i*12;painter.setBrush(QColor(85,187,255));painter.drawRoundedRect(x+4,8,2,32,1,1);painter.setBrush(QColor(229,234,242));painter.drawRoundedRect(x,12+i*7,10,6,2,2);}
 painter.end();return QIcon(pix);
}
void showPanel(){windowPanel->showNormal();windowPanel->raise();windowPanel->activateWindow();}
bool endingApplication=false;
void presetMenu(){
 QMenu menu;auto paths=workspace::presets(workspace::presetDirectory());
 auto open=menu.addAction("Open and apply file...");auto draft=menu.addAction("Load draft only...");auto manage=menu.addAction("Manage preset folder...");
 auto undo=menu.addAction("Undo last change    Ctrl+Z");undo->setEnabled(canUndo());
 auto reset=menu.addAction("Reset mixer to defaults (0 dB outputs)");reset->setEnabled(usb.snapshot().ready());menu.addSeparator();
 for(size_t i=0;i<paths.size()&&i<500;i++){auto item=menu.addAction(QString::fromStdString(paths[i].stem().string()));item->setData(int(i)+1000);}
 if(paths.empty())menu.addAction("No saved presets")->setEnabled(false);
 if(auto a=popupStudioMenu(menu)){
   if(a==open)choose(false,true);else if(a==draft)choose(false);else if(a==manage){
     try{auto path=workspace::presetDirectory();if(!path.empty()){fs::create_directories(path);if(!QDesktopServices::openUrl(QUrl::fromLocalFile(QString::fromStdString(path.string()))))note="Cannot open preset folder";}}catch(...){note="Cannot open preset folder";}
   }else if(a==undo)undoLast();else if(a==reset)resetMixer();else if(a->data().toInt()>=1000&&size_t(a->data().toInt()-1000)<paths.size())applyPresetFile(paths[a->data().toInt()-1000]);
 }
}
void settings(){
 QMenu menu;auto scaleMenu=menu.addMenu("Interface scale: "+QString::number(zoom)+"%");
 for(int z:scales){
 auto a=scaleMenu->addAction(QString::number(z)+"%");a->setCheckable(true);a->setChecked(z==zoom);a->setEnabled(fits(z));a->setData(z);
 }
 menu.addSeparator();auto restore=menu.addAction("Apply last workspace on startup");restore->setCheckable(true);restore->setChecked(autoApplyOnStartup);
 auto reconnect=menu.addAction("Restore mixer on USB reconnect");reconnect->setCheckable(true);reconnect->setChecked(autoApplyOnReconnect);
 auto sensitive=menu.addAction("Restore 48V / high headphone gain on startup");sensitive->setCheckable(true);sensitive->setChecked(restoreSensitiveOnStartup);
 menu.addSeparator();
 auto autostart=menu.addAction("Start E2Mix on login");autostart->setCheckable(true);autostart->setChecked(loginAutostart());
 auto audioAuto=menu.addAction("Start audio pairs automatically");audioAuto->setCheckable(true);audioAuto->setChecked(autoStartPairs);
 auto snapshot=usb.snapshot();auto deviceMenu=menu.addMenu("Device settings");
 for(int i=0;i<3;i++){
   if(i>0)deviceMenu->addSeparator();
   bool observed=false;int value=deviceSettingValue(snapshot,i,observed);
   if(i>0&&value>=0){
     // Boolean settings are direct toggles once state is known. Unknown state
     // keeps two explicit choices so no hardware state is guessed.
     auto item=deviceMenu->addAction(QString::fromStdString(string(deviceSettingNames[i])+(!observed?" *":"")));
     item->setCheckable(true);item->setChecked(value==1);item->setEnabled(snapshot.ready());item->setData(500+i*10+1-value);
   }else{
     menuHeading(*deviceMenu,QString::fromStdString(deviceSettingLabel(snapshot,i)));
     for(int v=0;v<=(i==0?2:1);v++){
       auto item=deviceMenu->addAction(i==0?brightnessNames[v]:v?"On":"Off");
       item->setCheckable(true);item->setChecked(v==value);item->setEnabled(snapshot.ready());item->setData(500+i*10+v);
     }
   }
 }
 menu.addAction(QString::fromStdString(string("Connection: ")+(snapshot.handshakeKind()==1?"ACK":snapshot.handshakeKind()==2?"status reply":snapshot.requestWrite<0?"write failed":"awaiting response")))->setEnabled(false);
 menu.addAction(QString::fromStdString("Hardware: "+e2::versionLabel(snapshot.hardwareVersion)))->setEnabled(false);
 menu.addAction(QString::fromStdString("Firmware: "+e2::versionLabel(snapshot.firmwareVersion)))->setEnabled(false);
 auto quit=menu.addAction("Quit E2Mix");
 if(auto a=popupStudioMenu(menu)){
   if(a==restore){autoApplyOnStartup=!autoApplyOnStartup;QSettings("E2Mix","E2Mix").setValue("ApplyWorkspaceOnStartup",autoApplyOnStartup);note="Startup setting saved";}
   else if(a==reconnect){autoApplyOnReconnect=!autoApplyOnReconnect;QSettings("E2Mix","E2Mix").setValue("RestoreOnReconnect",autoApplyOnReconnect);note="Reconnect setting saved";}
   else if(a==sensitive){restoreSensitiveOnStartup=!restoreSensitiveOnStartup;QSettings("E2Mix","E2Mix").setValue("RestoreSensitiveOnStartup",restoreSensitiveOnStartup);note="Startup setting saved";}
   else if(a==autostart){note=setLoginAutostart(!loginAutostart())?"Login startup setting saved":"Cannot save login startup setting";}
   else if(a==audioAuto){autoStartPairs=!autoStartPairs;QSettings("E2Mix","E2Mix").setValue("AutoStartAudioPairs",autoStartPairs);setAudioPairsWanted(autoStartPairs);}
   else if(a==quit){endingApplication=true;QCoreApplication::quit();}
   else if(a->data().toInt()>=500){int id=a->data().toInt()-500;setDeviceSetting(id/10,id%10);}
   else if(a->data().isValid()&&find(begin(scales),end(scales),a->data().toInt())!=end(scales)){applyZoom(a->data().toInt());QSettings("E2Mix","E2Mix").setValue("Scale",zoom);}
 }
}
class Panel:public QWidget{
 void moveEvent(QMoveEvent*e)override{QWidget::moveEvent(e);if(isVisible()&&!isMinimized())QSettings("E2Mix","E2Mix").setValue("WindowPosition",pos());}
 void closeEvent(QCloseEvent*e)override{
   if(!endingApplication&&QSystemTrayIcon::isSystemTrayAvailable()){dragging={};cancelGainEntry();persistSession(true);hide();e->ignore();return;}
   endingApplication=true;e->accept();QCoreApplication::quit();
 }
 void resizeEvent(QResizeEvent*e)override{dragging={};hits.clear();QWidget::resizeEvent(e);update();}
 void paintEvent(QPaintEvent*)override{QPainter painter(this);dc=&painter;painter.scale(zoom/100.,zoom/100.);draw(W,H);}
 void mousePressEvent(QMouseEvent*e)override{if(e->button()==Qt::LeftButton){press(e->position().x()*100/zoom,e->position().y()*100/zoom);update();}}
 void mouseDoubleClickEvent(QMouseEvent*e)override{if(e->button()==Qt::LeftButton){press(e->position().x()*100/zoom,e->position().y()*100/zoom,true);update();}}
 void mouseMoveEvent(QMouseEvent*e)override{if(!blockMixerInput()&&dragging&&(e->buttons()&Qt::LeftButton)){dragging(e->position().x()*100/zoom,e->position().y()*100/zoom);update();}}
 void mouseReleaseEvent(QMouseEvent*)override{dragging={};}
 void wheelEvent(QWheelEvent*e)override{wheelAt(e->position().x()*100/zoom,e->position().y()*100/zoom,e->angleDelta().y()/120,e->modifiers().testFlag(Qt::ShiftModifier));update();e->accept();}
 void keyPressEvent(QKeyEvent*e)override{
   if(blockMixerInput()){e->ignore();return;}
   if(e->modifiers().testFlag(Qt::ControlModifier)&&(e->key()==Qt::Key_Z||e->key()==Qt::Key_S)){
     if(e->key()==Qt::Key_Z)undoLast();else{dragging={};cancelGainEntry();choose(true);}update();e->accept();return;
   }
   if(gainEntry.pair){int ch=e->key()==Qt::Key_Escape?27:e->key()==Qt::Key_Return||e->key()==Qt::Key_Enter?13:e->key()==Qt::Key_Backspace?8:e->text().isEmpty()?0:e->text()[0].unicode();if(gainKey(ch)){update();e->accept();return;}}
   QWidget::keyPressEvent(e);
 }
};
int main(int argc,char** argv){
 QApplication app(argc,argv);QApplication::setStyle("Fusion");
 QPalette palette;palette.setColor(QPalette::Window,QColor::fromRgb(card));palette.setColor(QPalette::WindowText,QColor::fromRgb(pale));
 palette.setColor(QPalette::Base,QColor::fromRgb(well));palette.setColor(QPalette::AlternateBase,QColor::fromRgb(soft));palette.setColor(QPalette::Text,QColor::fromRgb(pale));
 palette.setColor(QPalette::Button,QColor::fromRgb(soft));palette.setColor(QPalette::ButtonText,QColor::fromRgb(pale));palette.setColor(QPalette::Highlight,QColor::fromRgb(mint));palette.setColor(QPalette::HighlightedText,QColor::fromRgb(bg));
 palette.setColor(QPalette::Disabled,QPalette::Text,QColor::fromRgb(dim));palette.setColor(QPalette::Disabled,QPalette::ButtonText,QColor::fromRgb(dim));app.setPalette(palette);app.setStyleSheet(QString::fromLatin1(studioMenuStyle));
 QCoreApplication::setApplicationName("E2Mix");app.setQuitOnLastWindowClosed(false);
 auto args=app.arguments();bool background=args.contains("--background");
 if(background&&!loginAutostart())return 0;
 // Runtime directory is private to the logged-in user. Holding the lock for
 // the entire process prevents multiple HID writers and duplicate audio nodes.
 QString runtime=QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
 if(runtime.isEmpty()||!QFileInfo(runtime).isDir())return 2;
 QString socketName=QDir(runtime).filePath("e2mix-session.sock");
 QLockFile lock(QDir(runtime).filePath("e2mix-session.lock"));lock.setStaleLockTime(0);
 if(!lock.tryLock(0)){
   if(background)return 0;
   // A concurrent first launch may not yet be listening.
   for(int i=0;i<12;i++){
     QLocalSocket client;client.connectToServer(socketName);
     if(client.waitForConnected(150)){client.disconnectFromServer();return 0;}
     QThread::msleep(100);
   }
   QMessageBox::information(nullptr,"E2Mix","E2Mix is already running but could not be opened.");
   return 1;
 }
 QLocalServer server;server.setSocketOptions(QLocalServer::UserAccessOption);
 QLocalServer::removeServer(socketName);
 if(!server.listen(socketName))return 2;
 autoApplyOnStartup=QSettings("E2Mix","E2Mix").value("ApplyWorkspaceOnStartup",false).toBool();
 restoreSensitiveOnStartup=QSettings("E2Mix","E2Mix").value("RestoreSensitiveOnStartup",false).toBool();
 autoApplyOnReconnect=QSettings("E2Mix","E2Mix").value("RestoreOnReconnect",false).toBool();
 liveMix.start(sameConnection,[](uint64_t g){return usb.beginHandshake(g);},[](uint64_t g,bool ok){usb.finishHandshake(g,ok);});probe();
 QString file;for(int i=1;i<args.size();i++)if(!args[i].startsWith("--")){file=args[i];break;}
 if(!file.isEmpty())openFile(file.toStdString());else restoreSession();
 QObject::connect(&app,&QCoreApplication::aboutToQuit,&app,[]{if(startupInProgress)startupCancel=true;persistSession(true);});
 Panel panel;windowPanel=&panel;panel.setFocusPolicy(Qt::StrongFocus);
 auto icon=mixerIcon();app.setWindowIcon(icon);panel.setWindowIcon(icon);
 panel.setWindowFlag(Qt::WindowMaximizeButtonHint,false);QSettings display("E2Mix","E2Mix");
 estimatedMeters=display.value("PostMeters",true).toBool();
 auto position=display.value("WindowPosition");if(position.isValid()&&QGuiApplication::screenAt(position.toPoint()))panel.move(position.toPoint());
 applyZoom(display.value("Scale",100).toInt());
 panel.setWindowTitle("E2Mix 0.29.0   /   E2x2");
 QMenu trayMenu;
 auto showAction=trayMenu.addAction("Open E2Mix");QObject::connect(showAction,&QAction::triggered,&panel,showPanel);
 auto audioAction=trayMenu.addAction("Stop stereo pairs");QObject::connect(audioAction,&QAction::triggered,&panel,[]{setAudioPairsWanted(!stereoPairsWanted);});
 QObject::connect(&trayMenu,&QMenu::aboutToShow,&panel,[&]{audioAction->setText(stereoPairsWanted?"Stop stereo pairs":"Start stereo pairs");});
 trayMenu.addSeparator();
 auto quit=trayMenu.addAction("Quit E2Mix");QObject::connect(quit,&QAction::triggered,&app,[&]{endingApplication=true;app.quit();});
 QSystemTrayIcon tray(icon,&app);tray.setContextMenu(&trayMenu);tray.setToolTip("E2Mix - TOPPING E2x2");tray.show();
 QObject::connect(&tray,&QSystemTrayIcon::activated,&panel,[](QSystemTrayIcon::ActivationReason reason){
   if(reason==QSystemTrayIcon::Trigger||reason==QSystemTrayIcon::DoubleClick)showPanel();
 });
 QObject::connect(&server,&QLocalServer::newConnection,&panel,[&]{
   while(auto client=server.nextPendingConnection()){client->disconnectFromServer();client->deleteLater();}
   showPanel();
 });
 startAudioTools();
 QTimer refresh;QObject::connect(&refresh,&QTimer::timeout,&panel,[&]{
   refreshDevice();refreshClock();maybeApplyStartup();if(blockMixerInput()&&activeStudioMenu)activeStudioMenu->close();persistSession();
   if(panel.isVisible()){panel.update();if(refresh.interval()!=50)refresh.setInterval(50);}
   else if(refresh.interval()!=200)refresh.setInterval(200);
   auto text=QString("E2Mix | %1 | %2").arg(QString::fromLatin1(dataNow.ready()?"USB connected":"USB waiting"),QString::fromLatin1(audioPairsRunning()?"Audio pairs active":stereoPairsWanted?"Audio pairs waiting":"Audio pairs stopped"));
   if(tray.toolTip()!=text)tray.setToolTip(text);
 });refresh.start(50);
 if(!background)panel.show();
 else QTimer::singleShot(5000,&panel,[]{if(!QSystemTrayIcon::isSystemTrayAvailable())showPanel();});
 int result=app.exec();
 if(startupInProgress)startupCancel=true;
 if(startupFuture.valid())startupFuture.wait();
 liveMix.stop();
 return result;
}
#endif
