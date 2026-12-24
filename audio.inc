// Separate from the hardware mixer. Opening this menu never changes audio.
string playbackName(int i){return "Playback "+to_string(2*i+1)+"/"+to_string(2*i+2);}
#ifdef _WIN32
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <functiondiscoverykeys_devpkey.h>
#pragma comment(lib,"ole32.lib")
#pragma comment(lib,"uuid.lib")
using Endpoint=winrt::com_ptr<IAudioEndpointVolume>;
wstring property(IPropertyStore* store,REFPROPERTYKEY key){
 PROPVARIANT value{};wstring result;
 if(SUCCEEDED(store->GetValue(key,&value))&&value.vt==VT_LPWSTR&&value.pwszVal)result=value.pwszVal;
 PropVariantClear(&value);return result;
}
int matchEndpoint(const wstring &deviceName,const wstring &endpointName){
 if(deviceName!=L"E2x2")return -1;
 for(int i=0;i<3;i++){
   wstring n(winrt::to_hstring(playbackName(i)).c_str());
   if(endpointName==n||endpointName==n+L" (E2x2)")return i;
 }
 return -1;
}
array<Endpoint,3> outputs(){
 array<Endpoint,3> result{};int matches[3]{};
 winrt::com_ptr<IMMDeviceEnumerator> enumerator;
 winrt::com_ptr<IMMDeviceCollection> devices;
 if(FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator),nullptr,CLSCTX_INPROC_SERVER,__uuidof(IMMDeviceEnumerator),enumerator.put_void()))||
 FAILED(enumerator->EnumAudioEndpoints(eRender,DEVICE_STATE_ACTIVE,devices.put())))return result;
 UINT count=0;devices->GetCount(&count);
 for(UINT i=0;i<count;i++){
   winrt::com_ptr<IMMDevice> dev;winrt::com_ptr<IPropertyStore> props;
   if(FAILED(devices->Item(i,dev.put()))||FAILED(dev->OpenPropertyStore(STGM_READ,props.put())))continue;
   auto name=property(props.get(),PKEY_DeviceInterface_FriendlyName);
   int k=matchEndpoint(name,property(props.get(),PKEY_Device_DeviceDesc));
   if(k<0)k=matchEndpoint(name,property(props.get(),PKEY_Device_FriendlyName));
   if(k<0)continue;
   if(++matches[k]>1){result[k]=nullptr;continue;}
   dev->Activate(__uuidof(IAudioEndpointVolume),CLSCTX_INPROC_SERVER,nullptr,result[k].put_void());
 }
 return result;
}
void audioMenu(){
 auto endpoints=outputs();auto menu=CreatePopupMenu();
 AppendMenuW(menu,MF_DISABLED,0,L"Windows playback volume");
 for(int i=0;i<3;i++){
   auto &ep=endpoints[i];float v=0;BOOL mute=FALSE;
   wstring n(winrt::to_hstring(playbackName(i)).c_str());
   if(!ep||FAILED(ep->GetMasterVolumeLevelScalar(&v))||FAILED(ep->GetMute(&mute))){
     AppendMenuW(menu,MF_GRAYED,0,(n+L"   /   unavailable").c_str());continue;
   }
   int pct=int(round(v*100)),base=(i+1)*1000;
   auto sub=CreatePopupMenu();
   AppendMenuW(sub,MF_STRING,base+(mute?202:201),mute?L"Unmute":L"Mute");
   AppendMenuW(sub,MF_SEPARATOR,0,nullptr);
   for(int step=0;step<=100;step+=5)
     AppendMenuW(sub,MF_STRING|(step==pct?MF_CHECKED:0),base+step,(to_wstring(step)+L"%").c_str());
   n+=L"   /   "+to_wstring(pct)+L"%"+(mute?L"   muted":L"");
   AppendMenuW(menu,MF_POPUP,(UINT_PTR)sub,n.c_str());
 }
 POINT pos{};GetCursorPos(&pos);
 int id=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY,pos.x,pos.y,0,wnd,nullptr);
 DestroyMenu(menu);
 if(!id||mixerBlocked())return;
 int i=id/1000-1,cmd=id%1000;if(i<0||i>2||!endpoints[i])return;
 auto &ep=endpoints[i];
 HRESULT hr=cmd<=100?ep->SetMasterVolumeLevelScalar(cmd/100.f,nullptr):ep->SetMute(cmd==201,nullptr);
 float v=0;BOOL muted=FALSE;
 if(FAILED(hr)||FAILED(ep->GetMasterVolumeLevelScalar(&v))||FAILED(ep->GetMute(&muted)))note="Windows audio unavailable";
 else note=playbackName(i)+"   /   "+to_string(int(round(v*100)))+"%"+(muted?"   muted":"");
}
#else
void audioMenu();
int analogModeIndex();
bool analogModePending();
void setAnalogMode(int index);
#endif
