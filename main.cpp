#include "model.h"
#include "workspace.h"
#include <future>
#include <atomic>
#include <optional>
int zoom=100;
bool estimatedMeters=true; // Follow the faders by default; raw HID is a diagnostic mode.
constexpr int scales[]={50,60,70,75,80,90,100,110,120,125,130,140,150,175,200};
void settings();
void presetMenu();
void applyPresetFile(const fs::path& path);
void resetMixer();
void toggleMeterMode();
bool mixerBlocked();
string waitingMessage();
bool offlineUiTest=false; // Explicit Windows self-test only; never enabled during normal operation.
#ifdef _WIN32
#include <commdlg.h>
#include <shellapi.h>
#pragma comment(lib,"shell32.lib")
HWND wnd;HDC dc;
int dpi=96;
int px(int n){return MulDiv(n,dpi*zoom,9600);}
int dip(int n){return MulDiv(n,9600,dpi*zoom);}
RECT pixels(int x,int y,int w,int h){return {px(x),px(y),px(x+w),px(y+h)};}
#else
#include <hidapi/hidapi.h>
QPainter* dc;
#endif
constexpr int W=1340,H=740,bg=0x111416,card=0x1b2023,pale=0xe7eeeb,dim=0xa2aea8,blue=0x9cdbb4,grey=0x30383a,red=0xf28a84;
Session d;std::array<uint64_t,3> mixInitialized{};string note="New session",status;
struct Hit{int x,y,w,h;function<void(int,int)> action;bool drag;function<void()> reset{};function<void(int)> wheel{};};
vector<Hit> hits;
function<void(int,int)> dragging;
// One reversible user gesture, scoped to the current USB connection.
function<bool()> undoAction;
uint64_t undoGeneration=0;
bool undoRunning=false,undoGestureRecorded=false;
void startUndoGesture(){undoGestureRecorded=false;}
void clearUndo(){undoAction={};undoGeneration=0;undoGestureRecorded=false;}
void rememberUndo(uint64_t generation,function<bool()> action){
 if(undoRunning||undoGestureRecorded)return;
 undoAction=move(action);undoGeneration=generation;undoGestureRecorded=true;
}
void box(int x,int y,int w,int h,int color){
#ifdef _WIN32
 RECT r=pixels(x,y,w,h);SetDCBrushColor(dc,RGB(color>>16,color>>8,color));FillRect(dc,&r,(HBRUSH)GetStockObject(DC_BRUSH));
#else
 dc->fillRect(x,y,w,h,QColor::fromRgb(color));
#endif
}
void label(int x,int y,int w,int h,string s,int color=pale,int size=13){
#ifdef _WIN32
 static HFONT fonts[256]{};
 size=clamp(px(size),1,255);
 if(!fonts[size])fonts[size]=CreateFontW(-size,0,0,0,600,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
 SelectObject(dc,fonts[size]);SetTextColor(dc,RGB(color>>16,color>>8,color));SetBkMode(dc,TRANSPARENT);
 RECT r=pixels(x,y,w,h);auto str=winrt::to_hstring(s);
 DrawTextW(dc,str.c_str(),-1,&r,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS|DT_NOPREFIX);
#else
 QFont f("Sans Serif");f.setPixelSize(size);f.setWeight(QFont::DemiBold);dc->setFont(f);dc->setPen(QColor::fromRgb(color));dc->drawText(QRect(x,y,w,h),Qt::AlignCenter,dc->fontMetrics().elidedText(QString::fromStdString(s),Qt::ElideRight,w));
#endif
}
// Flat native geometry, rendered at the selected DPI and scale.
constexpr int border=0x30383a,well=0x13181a,soft=0x252c2e,mint=0x9cdbb4,amber=0xe8c37a;
void rounded(int x,int y,int w,int h,int radius,int fill,int outline=-1){
 if(w<=0||h<=0)return;
#ifdef _WIN32
 auto r=pixels(x,y,w,h);auto brush=SelectObject(dc,GetStockObject(DC_BRUSH));
 auto pen=SelectObject(dc,GetStockObject(outline<0?NULL_PEN:DC_PEN));
 SetDCBrushColor(dc,RGB(fill>>16,fill>>8,fill));if(outline>=0)SetDCPenColor(dc,RGB(outline>>16,outline>>8,outline));
 RoundRect(dc,r.left,r.top,r.right,r.bottom,max(1,px(radius*2)),max(1,px(radius*2)));
 SelectObject(dc,pen);SelectObject(dc,brush);
#else
 dc->save();dc->setRenderHint(QPainter::Antialiasing,true);dc->setBrush(QColor::fromRgb(fill));
 if(outline<0)dc->setPen(Qt::NoPen);else dc->setPen(QPen(QColor::fromRgb(outline),1));
 dc->drawRoundedRect(QRectF(x+.5,y+.5,w-1,h-1),radius,radius);dc->restore();
#endif
}
void stroke(int x1,int y1,int x2,int y2,int color,int weight=1){
#ifdef _WIN32
 auto pen=CreatePen(PS_SOLID,max(1,px(weight)),RGB(color>>16,color>>8,color));auto old=SelectObject(dc,pen);
 MoveToEx(dc,px(x1),px(y1),nullptr);LineTo(dc,px(x2),px(y2));SelectObject(dc,old);DeleteObject(pen);
#else
 dc->save();dc->setRenderHint(QPainter::Antialiasing,true);dc->setPen(QPen(QColor::fromRgb(color),weight,Qt::SolidLine,Qt::RoundCap));dc->drawLine(x1,y1,x2,y2);dc->restore();
#endif
}
void control(int x,int y,int w,int h,string s,function<void()> fn,bool on=false,int color=mint,int size=12){
 rounded(x,y,w,h,4,on?color:soft,on?-1:border);label(x+3,y,w-6,h,s,on?bg:pale,size);
 hits.push_back({x,y,w,h,[fn](int,int){fn();},false});
}
void button(int x,int y,int w,string s,function<void()> fn,bool on=false,int color=mint){control(x,y,w,26,s,fn,on,color);}
#ifndef _WIN32
// Use one theme for every Qt popup, including cascaded submenus and tray.
const char* studioMenuStyle=R"QSS(
QMenu {
    background-color: #1b2023;
    color: #e7eeeb;
    border: 1px solid #48554e;
    border-radius: 6px;
    padding: 6px;
    min-width: 210px;
    font-size: 13px;
}
QMenu::item {
    padding: 6px 26px 6px 30px;
    min-height: 18px;
    border: 1px solid transparent;
    border-radius: 4px;
}
QMenu::item:selected { background-color: #34493e; color: #f0fff4; }
QMenu::item:disabled { color: #a2aea8; }
QMenu::item:selected:disabled { background-color: transparent; }
QMenu::separator { height: 1px; background-color: #39433e; margin: 5px 7px; }
QMenu::indicator { width: 13px; height: 13px; }
QMenu::indicator:unchecked { border: 1px solid #68766d; border-radius: 3px; background-color: #13181a; }
QMenu::indicator:checked { border: 1px solid #9cdbb4; border-radius: 3px; background-color: #9cdbb4; }
QMenu::indicator:disabled { border-color: #48554e; }
)QSS";
void menuHeading(QMenu& menu,const QString& text){
 // A disabled title action gets normal item height/padding; Fusion's section
 // separator geometry can squash or crop its text under a custom palette.
 auto a=menu.addAction(text);a->setEnabled(false);QFont font=a->font();font.setBold(true);a->setFont(font);
}
QMenu* activeStudioMenu=nullptr;
QAction* popupStudioMenu(QMenu& menu){
 if(mixerBlocked())return nullptr;
 menu.ensurePolished();menu.adjustSize();
 QPoint p=QCursor::pos();QScreen* screen=QGuiApplication::screenAt(p);
 if(!screen)screen=QGuiApplication::primaryScreen();
 if(screen){
   QRect bounds=screen->availableGeometry().adjusted(4,4,-4,-4);QSize size=menu.sizeHint();
   // Leave room for an entire child menu to the right of the parent where
   // possible. Qt may otherwise clamp the child on top of its parent at
   // the screen edge. Menus are deliberately limited to two levels.
   int childWidth=0;
   for(auto item:menu.actions())if(auto child=item->menu()){
     child->ensurePolished();childWidth=max(childWidth,child->sizeHint().width());
   }
   int reserve=childWidth>0&&size.width()+childWidth+12<=bounds.width()?childWidth+12:0;
   int x=clamp(p.x(),bounds.left(),max(bounds.left(),bounds.right()-size.width()-reserve+1));
   int y=p.y()+5;
   if(y+size.height()>bounds.bottom()+1&&p.y()-size.height()-5>=bounds.top())y=p.y()-size.height()-5;
   y=clamp(y,bounds.top(),max(bounds.top(),bounds.bottom()-size.height()+1));
   p=QPoint(x,y);
 }
 activeStudioMenu=&menu;
 auto chosen=menu.exec(p);
 activeStudioMenu=nullptr;
 return mixerBlocked()?nullptr:chosen;
}
#endif
#include "telemetry.h"
e2::Monitor usb;
e2::Snapshot dataNow;
e2::Clock::time_point gainIgnoreBefore{};
std::array<std::array<e2::Clock::time_point,3>,2> inputIgnoreBefore{};
uint64_t gainCommandGeneration=0;
std::array<std::array<uint64_t,3>,2> inputCommandGeneration{};
// 0 = unknown, 1 = locally commanded, 2 = observed on this connection.
int switchKnowledge(const e2::Snapshot& snapshot,const e2::Reading& reading,e2::Clock::time_point ignoreBefore,uint64_t commanded){
 if(!snapshot.ready())return 0;
 if(reading.at>ignoreBefore)return 2;
 return commanded&&commanded==snapshot.generation?1:0;
}
int inputKnowledge(const e2::Snapshot& snapshot,int channel,int control){return switchKnowledge(snapshot,snapshot.inputSwitches[channel][control-1],inputIgnoreBefore[channel][control-1],inputCommandGeneration[channel][control-1]);}
int gainKnowledge(const e2::Snapshot& snapshot){return switchKnowledge(snapshot,snapshot.phoneGain,gainIgnoreBefore,gainCommandGeneration);}
string knowledgeSuffix(int k){return k==0?"?":k==1?"*":"";}

void syncHardware(const e2::Snapshot& snapshot){
 if(snapshot.ready()&&snapshot.phoneGain.at>gainIgnoreBefore)
   d.phoneGain=snapshot.phoneGain.value!=0;
 if(snapshot.ready())for(int ch=0;ch<2;ch++)for(int ctl=1;ctl<=3;ctl++){
   const auto& reading=snapshot.inputSwitches[ch][ctl-1];
   if(reading.at>inputIgnoreBefore[ch][ctl-1])
     d.inputSwitchValue(ch,ctl)=reading.value!=0;
 }
}
bool sameConnection(uint64_t generation){auto current=usb.snapshot();return current.ready()&&current.generation==generation;}
void probe(){usb.start();}
string routeName(int id){
 switch(id){
 case 16:return "Mix A";case 32:return "Mix B";case 48:return "Mix C";
 case 4096:return "IN 1";case 8192:return "IN 2";case 12288:return "IN 1+2";
 case 256:return "Playback 1/2";
 case 512:return "Playback 3/4";
 case 768:return "Playback 5/6";
 default:return "Source ID   "+to_string(id);
 }
}
void openFile(fs::path p){
 try{auto tmp=loadFile(p);d=tmp;clearUndo();mixInitialized={};gainCommandGeneration=0;inputCommandGeneration={};syncHardware(usb.snapshot());auto n=p.filename().u8string();note=string((char*)n.data(),n.size());}
 catch(...){note="Cannot load E2x2 workspace";}
}
void choose(bool save,bool apply=false){
 auto directory=workspace::presetDirectory();
 try{if(!directory.empty())fs::create_directories(directory);}catch(...){}

#ifdef _WIN32
 wchar_t path[4096]{};OPENFILENAMEW o{sizeof(o)};o.hwndOwner=wnd;o.lpstrFile=path;o.nMaxFile=4096;
 o.lpstrInitialDir=directory.empty()?nullptr:directory.c_str();
 o.lpstrFilter=save?L"Mix draft\0*.e2mix\0":L"E2x2 workspace\0*.TPwork;*.config;*.e2mix\0";
 o.Flags=OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|(save?OFN_OVERWRITEPROMPT:OFN_FILEMUSTEXIST);o.lpstrDefExt=L"e2mix";
 if(!(save?GetSaveFileNameW(&o):GetOpenFileNameW(&o)))return;
 fs::path p(path);
#else
 auto initial=QString::fromStdString(directory.string());
 auto path=save?QFileDialog::getSaveFileName(nullptr,"Save preset",initial,"Preset (*.e2mix)"):QFileDialog::getOpenFileName(nullptr,apply?"Open and apply preset":"Load draft only",initial,"E2x2 (*.TPwork *.config *.e2mix)");
 if(path.isEmpty())return;
 fs::path p(path.toStdString());
 if(save&&p.extension()!=".e2mix"){p+=".e2mix";if(fs::exists(p)){note="Choose a new draft name";return;}}
#endif
 if(mixerBlocked())return;
 if(!save){if(apply)applyPresetFile(p);else openFile(p);return;}
 if(p.extension()!=".e2mix"){note="Save as .e2mix only";return;}
 syncHardware(usb.snapshot());note=workspace::save(p,d)?"Preset saved":"Save failed";
}
#include "audio.inc"
#include "routing.inc"
#include "clock.inc"
#include "layout.inc"
#include "startup.inc"
bool mixerBlocked(){
 if(offlineUiTest)return false;
 auto current=usb.snapshot();
 return !current.ready()||current.generation!=dataNow.generation||startupInProgress||startupSession.has_value();
}
bool blockMixerInput(){
 if(!mixerBlocked())return false;
 dragging={};cancelGainEntry();hits.clear();return true;
}
bool canUndo(){return bool(undoAction)&&undoGeneration==usb.snapshot().generation&&!mixerBlocked();}
void undoLast(){
 if(!canUndo())return;
 cancelGainEntry();dragging={};auto action=move(undoAction);undoAction={};
 undoRunning=true;bool ok=action();undoRunning=false;
 if(ok){if(!startupInProgress){routeStatus="Last mixer change undone";routeError=false;}clearUndo();}
 else {undoAction=move(action);routeStatus="Undo could not be applied";routeError=true;}
}
void wheelAt(int x,int y,int steps,bool coarse){
 if(!steps||blockMixerInput()||dragging)return;
 for(const auto& hit:hits)if(hit.wheel&&x>=hit.x&&x<hit.x+hit.w&&y>=hit.y&&y<hit.y+hit.h){
   auto adjust=hit.wheel;cancelGainEntry();startUndoGesture();adjust(steps*(coarse?5:1));return;
 }
}
string waitingMessage(){
 if(!usb.snapshot().ready())return "Waiting for audio interface...";
 return startupInProgress?"Applying mixer settings...":"Connecting to audio interface...";
}
// Resume the local UI session, optionally apply it after the handshake.
string savedSession;
bool restoreSession(){
 try{
   auto path=workspace::lastPath();if(path.empty()||!fs::exists(path))return false;
   d=loadFile(path);if(autoApplyOnStartup)startupSession=d;savedSession=workspace::serialize(d);note="Last session";
   routeStatus="Restored local session / hardware readback limited";
   syncHardware(usb.snapshot());return true;
 }catch(...){note="Last session invalid";return false;}
}
void persistSession(bool force=false){
 if(startupInProgress||startupSession.has_value())return;
 // Keep physical changes while minimized, and capture a final reading on normal close.
 syncHardware(usb.snapshot());
 static auto last=chrono::steady_clock::time_point{};
 auto now=chrono::steady_clock::now();if(!force&&now-last<chrono::seconds(2))return;last=now;
 auto serialized=workspace::serialize(d);
 if(serialized!=savedSession&&workspace::save(workspace::lastPath(),d))savedSession=move(serialized);
}

void press(int x,int y,bool doubleClick=false){
 if(blockMixerInput())return;
 startUndoGesture();
 cancelGainEntry();
 dragging={};for(auto h:hits)if(x>=h.x&&x<h.x+h.w&&y>=h.y&&y<h.y+h.h){
 if(doubleClick&&h.reset){h.reset();break;}
 if(h.drag){dragging=h.action;dragging(x,y);}else h.action(x,y);break;}
}

#include "platform.inc"
