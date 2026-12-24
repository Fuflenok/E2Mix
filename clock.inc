// Driver clock state is separate from the mixer session and never restored from a draft.
struct ClockState { int rate=0,buffer=0,forcedRate=-1,forcedBuffer=-1,safeMode=-1; vector<int> rates,buffers; string detail="Connecting",asioDetail="Connecting"; } clockState;
void clockMenu(bool buffer);
void refreshClock();
string clockRateLabel(){
#ifdef _WIN32
 return clockState.rate?"RATE  "+to_string(clockState.rate)+" Hz":"RATE  --";
#else
 return clockState.rate?"RATE  "+to_string(clockState.rate)+(clockState.forcedRate==0?" AUTO":" Hz"):"RATE  --";
#endif
}
string clockBufferLabel(){
#ifdef _WIN32
 return clockState.buffer?"ASIO  "+to_string(clockState.buffer)+" frames":"ASIO BUFFER  --";
#else
 return clockState.buffer?"QUANTUM  "+to_string(clockState.buffer)+(clockState.forcedBuffer==0?" AUTO":""):"QUANTUM  --";
#endif
}
#ifdef _WIN32
#include "asio_clock.h"
#include <future>
#include <iomanip>
#include <cwctype>
#include <shellapi.h>
#pragma comment(lib,"shell32.lib")
namespace driverclock {
constexpr wchar_t dll[]=LR"(C:\Program Files\TOPPING Pro\USB Audio Device Driver\x64\ToppingProUsbAudioapi_x64.dll)";
constexpr wchar_t panel[]=LR"(C:\Program Files\TOPPING Pro\TOPPING Professional Control Center\ToppingPro.exe)";
using U=uint32_t;
struct Result { ClockState state; string message; };
struct Api {
 HMODULE module=LoadLibraryExW(dll,nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
 ~Api(){if(module)FreeLibrary(module);}
 template<class T>T get(const char* name){return module?reinterpret_cast<T>(GetProcAddress(module,(string("TUSBAUDIO_")+name).c_str())):nullptr;}
};
// Only accept a NUL-delimited exact device name; do not infer device identity from a count alone.
bool exactName(const array<unsigned char,0x410>& data){
 for(size_t i=0;i+5<data.size();i++)if((i==0||!data[i-1])&&memcmp(data.data()+i,"E2x2",5)==0)return true;
 constexpr unsigned char wide[]={69,0,50,0,120,0,50,0,0,0};
 for(size_t i=0;i+sizeof(wide)<=data.size();i+=2)if((i==0||(!data[i-1]&&!data[i-2]))&&memcmp(data.data()+i,wide,sizeof(wide))==0)return true;
 return false;
}
bool exactDevice(Api& api,U handle){
 // The documented driver export takes a handle, UTF-16 destination and character count.
 auto instance=api.get<U(*)(U,wchar_t*,U)>("GetDeviceInstanceIdString");
 array<wchar_t,1024> id{};
 if(!instance||instance(handle,id.data(),U(id.size())))return false;
 id.back()=0;wstring name(id.data());
 transform(name.begin(),name.end(),name.begin(),[](wchar_t c){return wchar_t(towlower(c));});
 return name.find(L"vid_152a&pid_8752")!=wstring::npos;
}
// Exact vendor instance and ABI: no guessed defaults or raw driver IOCTLs.
void readAsio(Api& api,ClockState& s,int wanted,int wantedMode,string& message){
 auto version=api.get<U(*)()>("GetApiVersion");
 auto count=api.get<U(*)(U*)>("GetASIOInstanceCount");
 auto details=api.get<U(*)(U,void*)>("GetASIOInstanceDetails"),info=api.get<U(*)(U,void*)>("GetASIOInstanceInfo");
 auto set=api.get<U(*)(U,U,U,U)>("SetASIOBufferPreferredSize");
 auto fail=[&](string detail){s.buffer=0;s.safeMode=-1;s.buffers.clear();s.asioDetail=detail;if(wanted||wantedMode>=0)message=detail;};
 if(!version||version()!=0x5000d||!count||!details||!info||!set){fail("ASIO API version not verified");return;}
 U n=0;if(count(&n)||n!=1){fail("Expected exactly one TOPPING ASIO instance");return;}
 alignas(U) array<unsigned char,0x150> data{};
 constexpr wchar_t expected[]=L"{5AF0A297-63D3-43D5-BCAD-838C1494D3B7}";
 if(details(0,data.data())||memcmp(data.data(),expected,sizeof(expected))!=0){fail("Cannot verify TOPPING ASIO instance");return;}
 U id=0;memcpy(&id,data.data()+0x80,sizeof(id));
 e2asio::Words words{};auto err=info(id,words.data());
 auto state=e2asio::parse(words);
 if(err||!state.valid){fail(err?"ASIO read error "+to_string(err):"Unexpected ASIO buffer data");return;}
 auto readback=[&](const e2asio::State& a){s.buffer=a.preferred;s.buffers=a.sizes;s.safeMode=a.mode==0x10000?1:0;s.asioDetail="ASIO preferred buffer size";};
 readback(state);
 if(!wanted&&wantedMode<0)return;
 if(wantedMode>1){message="Invalid ASIO mode";return;}
 U targetBuffer=wanted?U(wanted):state.preferred;
 U targetMode=wantedMode<0?state.mode:wantedMode?0x10000u:0u;
 if(find(state.sizes.begin(),state.sizes.end(),int(targetBuffer))==state.sizes.end()){message="ASIO buffer not supported by driver";return;}
 if(s.rate!=int(state.rate)){message="ASIO sample rate differs from hardware; setting not changed";return;}
 if(targetBuffer==state.preferred&&targetMode==state.mode){message="ASIO setting already applied";return;}
 // Preserve the preferred buffer during Safe mode changes, and vice versa.
 err=set(id,state.rate,targetBuffer,targetMode);
 words={};auto readErr=info(id,words.data());auto actual=e2asio::parse(words);
 if(!readErr&&actual.valid)readback(actual);else{s.buffer=0;s.safeMode=-1;s.buffers.clear();s.asioDetail="ASIO readback unavailable";}
 bool confirmed=!readErr&&actual.valid&&actual.preferred==targetBuffer&&actual.mode==targetMode;
 message=err?"ASIO driver rejected setting: "+to_string(err):!confirmed?"ASIO setting change not confirmed":wantedMode>=0?string("ASIO Safe mode verified: ")+(wantedMode?"on":"off"):"ASIO buffer verified: "+to_string(targetBuffer)+" frames";
}
Result query(int wanted=0,int wantedBuffer=0,int wantedMode=-1){
 Result r;auto& s=r.state;Api api;
 auto enumerate=api.get<U(*)()>("EnumerateDevices"),count=api.get<U(*)()>("GetDeviceCount");
 auto open=api.get<U(*)(U,U*)>("OpenDeviceByIndex"),current=api.get<U(*)(U,U*)>("GetCurrentSampleRate");
 auto close=api.get<U(*)(U)>("CloseDevice");auto props=api.get<U(*)(U,void*)>("GetDeviceProperties");
 auto rates=api.get<U(*)(U,U,U*,U*)>("GetSupportedSampleRates");auto set=api.get<U(*)(U,U)>("SetSampleRate");
 auto fail=[&](string detail){s.detail=s.asioDetail=detail;if(wanted||wantedBuffer||wantedMode>=0)r.message=detail;return r;};
 if(!enumerate||!count||!open||!close||!props||!current||!rates||!set)return fail("TOPPING driver API unavailable");
 auto err=enumerate();if(err)return fail("Driver enumerate error "+to_string(err));
 // Refuse to select among ambiguous devices or modify an unidentified model.
 if(count()!=1)return fail("Expected exactly one TOPPING device");
 U handle=0;err=open(0,&handle);if(err||!handle)return fail("Driver open error "+to_string(err));
 struct Guard{U handle;U(*close)(U);~Guard(){close(handle);}} guard{handle,close};
 array<unsigned char,0x410> data{};err=props(handle,data.data());
 if(!exactDevice(api,handle)&&(err||!exactName(data)))return fail(err?"Device properties error "+to_string(err):"Cannot verify E2x2 model");
 U actual=0,n=0;array<U,32> supported{};
 if(!current(handle,&actual)&&actual>=8000&&actual<=768000)s.rate=actual;
 if(!rates(handle,32,supported.data(),&n)&&n<=32)for(U i=0;i<n;i++)if(supported[i]>=8000&&supported[i]<=768000)s.rates.push_back(supported[i]);
 s.detail=s.rate?"TOPPING hardware sample rate":"Driver rate unavailable";
 if(wanted){
   if(find(s.rates.begin(),s.rates.end(),wanted)==s.rates.end()){r.message="Rate not supported by driver";return r;}
   err=set(handle,wanted);actual=0;
   if(!current(handle,&actual)&&actual>=8000&&actual<=768000)s.rate=actual;else s.rate=0;
   r.message=err?"Driver rejected rate: "+to_string(err):s.rate==wanted?"Rate verified: "+to_string(wanted)+" Hz":"Rate change not confirmed";
 }
 readAsio(api,s,wantedBuffer,wantedMode,r.message);
 return r;
}
// This diagnostic reads only vendor API state. It never writes to the driver.
Result diagnostic(){
 auto r=query();Api api;ostringstream log;
 log<<"\n=== E2Mix clock diagnostic ===\n";
 log<<"sample_rate="<<r.state.rate<<" status="<<r.state.detail<<"\n";
 log<<"supported_rates=";for(int n:r.state.rates)log<<n<<" ";log<<"\n";
 auto version=api.get<U(*)()>("GetApiVersion"),enumerate=api.get<U(*)()>("EnumerateDevices");
 auto count=api.get<U(*)(U*)>("GetASIOInstanceCount");
 auto details=api.get<U(*)(U,void*)>("GetASIOInstanceDetails"),info=api.get<U(*)(U,void*)>("GetASIOInstanceInfo");
 if(version&&enumerate&&count&&details&&info){
   log<<"api_version=0x"<<hex<<version()<<" enumerate=0x"<<enumerate()<<dec<<"\n";
   U n=0;auto rc=count(&n);log<<"asio_count_status=0x"<<hex<<rc<<dec<<" count="<<n<<"\n";
   if(!rc&&n==1){
     alignas(U) array<unsigned char,0x150> data{};rc=details(0,data.data());
     // Only inspect the exact registered TOPPING Pro ASIO driver (no other devices).
     constexpr wchar_t expected[]=L"{5AF0A297-63D3-43D5-BCAD-838C1494D3B7}";
     bool match=!rc&&memcmp(data.data(),expected,sizeof(expected))==0;
     log<<"asio_details_status=0x"<<hex<<rc<<dec<<" vendor_guid_match="<<match<<"\n";
     if(match){
       U id=0;memcpy(&id,data.data()+0x80,sizeof(id));
       array<U,0xc4/4> words{};rc=info(id,words.data());
       log<<"asio_id="<<id<<" info_status=0x"<<hex<<rc<<dec<<"\n";
       if(!rc)for(size_t i=0;i<words.size();i++)log<<"offset_0x"<<hex<<setw(2)<<setfill('0')<<i*4<<"=0x"<<setw(8)<<words[i]<<dec<<" ("<<words[i]<<")\n";
     }
   }
 }else log<<"ASIO API unavailable\n";
 try{
   wchar_t exe[32768]{};auto len=GetModuleFileNameW(nullptr,exe,DWORD(size(exe)));
   if(!len||len>=size(exe))throw runtime_error("path");
   auto path=fs::path(exe).parent_path()/"e2x2-clock.txt";
   ofstream out(path,ios::app);out<<log.str();out.close();
   if(!out)throw runtime_error("write");
   r.message="Clock diagnostic appended to e2x2-clock.txt";
 }catch(...){r.message="Could not save e2x2-clock.txt";}
 return r;
}
std::future<Result> pending;
auto last=chrono::steady_clock::time_point{};
bool menuOpen=false;
void launch(int wanted=0,bool diag=false,int buffer=0,int mode=-1){if(!pending.valid()){last=chrono::steady_clock::now();pending=async(std::launch::async,[wanted,diag,buffer,mode]{return diag?diagnostic():query(wanted,buffer,mode);});}}
}
void refreshClock(){using namespace driverclock;
 if(pending.valid()&&pending.wait_for(chrono::seconds(0))==future_status::ready){try{auto r=pending.get();clockState=move(r.state);if(!r.message.empty()){note=r.message;if(!r.message.starts_with("ASIO buffer verified:")&&!r.message.starts_with("Rate verified:")&&!r.message.starts_with("ASIO Safe mode verified:")&&!r.message.starts_with("ASIO setting already"))MessageBoxW(wnd,winrt::to_hstring(r.message).c_str(),L"E2Mix clock",MB_OK|MB_ICONINFORMATION);}}catch(...){clockState={};clockState.detail="Clock request failed";}}
 if(!menuOpen&&!pending.valid()&&chrono::steady_clock::now()-last>chrono::seconds(5))driverclock::launch();
}
void clockMenu(bool buffer){
 auto menu=CreatePopupMenu();auto heading=winrt::to_hstring(buffer?"ASIO buffer — use TOPPING control center":clockState.detail);
 AppendMenuW(menu,MF_GRAYED,0,heading.c_str());
 auto choices=buffer?clockState.buffers:clockState.rates;int selected=buffer?clockState.buffer:clockState.rate;
 for(size_t i=0;i<choices.size();i++){int n=choices[i];AppendMenuW(menu,MF_STRING|(n==selected?MF_CHECKED:0)|(driverclock::pending.valid()?MF_GRAYED:0),100+i,(to_wstring(n)+(buffer?L" frames":L" Hz")).c_str());}
 int mode=clockState.safeMode;
 if(buffer){AppendMenuW(menu,MF_SEPARATOR,0,nullptr);AppendMenuW(menu,MF_STRING|(mode==1?MF_CHECKED:0)|(mode<0||driverclock::pending.valid()?MF_GRAYED:0),4,L"Safe mode");}
 AppendMenuW(menu,MF_SEPARATOR,0,nullptr);AppendMenuW(menu,MF_STRING,1,L"Open TOPPING Control Center");
 AppendMenuW(menu,MF_STRING,2,L"Refresh driver status");
 AppendMenuW(menu,MF_STRING|(driverclock::pending.valid()?MF_GRAYED:0),3,L"Save read-only clock diagnostic");
 POINT pos{};GetCursorPos(&pos);int id=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY,pos.x,pos.y,0,wnd,nullptr);DestroyMenu(menu);
 if(mixerBlocked())return;
 if(id==1){if((INT_PTR)ShellExecuteW(wnd,L"open",driverclock::panel,nullptr,LR"(C:\Program Files\TOPPING Pro\TOPPING Professional Control Center)",SW_SHOWNORMAL)<=32)note="Cannot open TOPPING Control Center";}
 else if(id==2){driverclock::launch();note=clockState.detail;}
 else if(id==3)driverclock::launch(0,true);
 else if(buffer&&id==4&&mode>=0){
   driverclock::launch(0,false,0,1-mode);
 }
 else if(id>=100&&size_t(id-100)<choices.size()){
   if(choices[id-100]==selected)return;
   if(buffer)driverclock::launch(0,false,choices[id-100]);else driverclock::launch(choices[id-100]);
 }
}
#endif
