#include "device.h"
#include <cstdio>
#include <filesystem>
int main(){
 puts("E2Mix | E2x2 input reports only | 30 seconds | no USB writes");
 auto h=device();if(h==INVALID_HANDLE_VALUE){printf("Open failed %lu\n",lastError);Sleep(3000);return 2;}
 PHIDP_PREPARSED_DATA p; HIDP_CAPS caps{};
 if(!HidD_GetPreparsedData(h,&p))return 3;
 auto ok=HidP_GetCaps(p,&caps);HidD_FreePreparsedData(p);
 if(ok!=HIDP_STATUS_SUCCESS||!caps.InputReportByteLength||caps.InputReportByteLength>1024)return 4;
 wchar_t exe[MAX_PATH];GetModuleFileNameW(NULL,exe,MAX_PATH);
 auto path=std::filesystem::path(exe).parent_path()/"e2x2-startup.txt";
 puts("Keep the audio interface connected. Open the official TOPPING Control Center now. Do not change other controls.");
 FILE* f=nullptr;if(_wfopen_s(&f,path.c_str(),L"w"))return 5;
 fprintf(f,"usage %x:%x IN %d OUT %d FEATURE %d\n",caps.UsagePage,caps.Usage,caps.InputReportByteLength,caps.OutputReportByteLength,caps.FeatureReportByteLength);
 std::vector<unsigned char> data(caps.InputReportByteLength);
 auto t=GetTickCount64();int i=0;
 while(i<30000&&GetTickCount64()-t<30000){
 OVERLAPPED o{};DWORD n=0;
 if(!ReadFile(h,data.data(),(DWORD)data.size(),&n,&o)&&GetLastError()!=ERROR_IO_PENDING){fprintf(f,"error %lu\n",GetLastError());break;}
 if(!GetOverlappedResultEx(h,&o,&n,500,false)){auto err=GetLastError();CancelIoEx(h,&o);GetOverlappedResult(h,&o,&n,true);if(err==WAIT_TIMEOUT)continue;fprintf(f,"error %lu\n",err);break;}
 fprintf(f,"%llu ",GetTickCount64()-t);for(DWORD j=0;j<n;j++)fprintf(f,"%02x",data[j]);fprintf(f,"\n");++i; if(i%200==0)fflush(f);
 }CloseHandle(h);fclose(f);printf("%d input reports in e2x2-startup.txt\n",i);Sleep(1000);
}
