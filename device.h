#pragma once
#include <string>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#include <setupapi.h>
#include <hidsdi.h>
#include <vector>
inline thread_local DWORD lastError=0; inline HANDLE device(bool writing=false){lastError=0;
 GUID g; HidD_GetHidGuid(&g);
 auto set=SetupDiGetClassDevsW(&g,NULL,NULL,DIGCF_DEVICEINTERFACE|DIGCF_PRESENT);
 SP_DEVICE_INTERFACE_DATA a{sizeof(a)};
 HANDLE h=INVALID_HANDLE_VALUE;
 for(DWORD i=0;SetupDiEnumDeviceInterfaces(set,NULL,&g,i,&a);++i){
 DWORD n=0;SetupDiGetDeviceInterfaceDetailW(set,&a,NULL,0,&n,NULL);
 if(!n)continue;
 std::vector<char> buf(n);
 auto d=(SP_DEVICE_INTERFACE_DETAIL_DATA_W*)buf.data();d->cbSize=sizeof(*d);
 if(!SetupDiGetDeviceInterfaceDetailW(set,&a,d,n,NULL,NULL))continue;
 std::wstring path=d->DevicePath;
 CharLowerBuffW(path.data(),(DWORD)path.size());if(path.find(L"vid_152a&pid_8752")==path.npos||(writing&&path.find(L"mi_04")==path.npos))continue;
 h=CreateFileW(path.c_str(),writing?GENERIC_WRITE:GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,OPEN_EXISTING,FILE_FLAG_OVERLAPPED,NULL);
 if(h!=INVALID_HANDLE_VALUE)break;lastError=GetLastError();
 }
 SetupDiDestroyDeviceInfoList(set);return h;
}
#endif
