#include "device.h"
#include <cstdio>
int main(){
 auto h=device();if(h==INVALID_HANDLE_VALUE){printf("No readable E2x2 HID %lu\n",lastError);return 2;}
 PHIDP_PREPARSED_DATA p; HIDP_CAPS caps{};
 if(!HidD_GetPreparsedData(h,&p))return 3;
 HidP_GetCaps(p,&caps);HidD_FreePreparsedData(p);
 printf("usage %x:%x IN %d OUT %d FEATURE %d\n",caps.UsagePage,caps.Usage,caps.InputReportByteLength,caps.OutputReportByteLength,caps.FeatureReportByteLength);
 std::vector<unsigned char> data(caps.InputReportByteLength);
 for(int i=0;i<8;i++){
 OVERLAPPED o{};DWORD n=0;
 if(!ReadFile(h,data.data(),data.size(),&n,&o)&&GetLastError()!=ERROR_IO_PENDING)break;
 if(!GetOverlappedResultEx(h,&o,&n,500,false)){CancelIoEx(h,&o);GetOverlappedResult(h,&o,&n,true);break;}
 for(DWORD j=0;j<n&&j<48;j++)printf("%02x ",data[j]);puts("");
 }CloseHandle(h);
}
