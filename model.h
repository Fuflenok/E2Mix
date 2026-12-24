#pragma once
#include "device.h"
#include <array>
#include <filesystem>
#include <fstream>
#include <cmath>
#include <algorithm>
#include <vector>
#include <functional>
#include <stdexcept>
#ifdef _WIN32
#include <winrt/Windows.Data.Json.h>
#pragma comment(lib,"windowsapp.lib")
using Json=winrt::Windows::Data::Json::JsonObject;
#else
#include <QtWidgets>
#include <QJsonDocument>
#include <QJsonObject>
#include <QThread>
using Json=QJsonObject;
#endif
using namespace std;
namespace fs=std::filesystem;
struct Pair{
 int level[2]{0,0},pan[2]{-50,50};
 bool mute[2]{},solo[2]{},inv[2]{},link=true;
 int route=0;
 bool operator==(const Pair&) const=default;
};
struct Session{
 Pair input, mix[3][4], out[3];
 int tab=0;
 bool line=true,hp=true,phoneGain=false;
 bool monitor[2]{},phantom[2]{},instrument[2]{};
 bool& inputSwitchValue(int channel,int control){
   if(channel<0||channel>1||control<1||control>3)throw invalid_argument("input switch");
   return control==1?monitor[channel]:control==2?phantom[channel]:instrument[channel];
 }
 Session(){
 input.link=false;
 for(auto& m:mix){m[0].link=false;m[0].pan[0]=m[0].pan[1]=0;}
 out[0].route=512;out[1].route=768;out[2].route=256;
 }
 void read(string data){
 if(data.size()>2000000)throw runtime_error("size");
#ifdef _WIN32
 auto root=Json::Parse(winrt::to_hstring(data));
 auto group=[&](string k){return root.GetNamedObject(winrt::to_hstring(k));};
 auto val=[](Json j,string k)->int{
 auto v=j.GetNamedValue(winrt::to_hstring(k));
 if(v.ValueType()==winrt::Windows::Data::Json::JsonValueType::Boolean)return v.GetBoolean();
 return int(clamp(v.GetNumber(),-100000.,100000.));};
#else
 auto root=QJsonDocument::fromJson(QByteArray::fromStdString(data)).object();
 auto group=[&](string k){return root.value(QString::fromStdString(k)).toObject();};
 auto val=[](Json j,string k)->int{auto v=j.value(QString::fromStdString(k));
 if(v.isBool())return v.toBool();if(!v.isDouble())throw runtime_error("field");return v.toInt();};
#endif
 tab=clamp(val(root,"Mixer_main"),0,2);
 phoneGain=val(root,"Gain_Enable");
 for(int i=0;i<2;i++){
 auto j=group("IN"+to_string(i+1));
 monitor[i]=val(j,"MONIEnable");phantom[i]=val(j,"P48VEnable");instrument[i]=val(j,"INSTEnable");
 input.level[i]=clamp(val(j,"IN_volume"),0,20);
 input.mute[i]=val(j,"MUTEEnable");input.inv[i]=val(j,"ANTIEnable");input.solo[i]=val(j,"SOLOEnable");
 }
 for(int m=0;m<3;m++){
 auto j=group("MixSave"+string(1,'A'+m));
 for(int c=0;c<4;c++){
 auto &a=mix[m][c];string p="MixParmeter_"+to_string(c+1)+".";
 a.link=val(j,p+"LinkEnable");
 for(int i=0;i<2;i++){
 string s=i?"_R":"_L";
 a.level[i]=clamp(val(j,p+"Mix_volume"+s),0,102)-90;
 a.pan[i]=(i?1:-1)*(clamp(val(j,p+"Mix_channel"+s),0,100)-50);
 a.mute[i]=val(j,p+"MUTEEnable"+s);a.solo[i]=val(j,p+"SOLOEnable"+s);a.inv[i]=val(j,p+"ANTIEnable"+s);
 }}
 auto k=group(m==0?"Loopback12":m==1?"Loopback34":"OUT12");
 auto &b=out[m];b.link=val(k,"LinkEnable");b.route=val(k,"ChannelOUT_mode");
 if(m==2){hp=val(k,"HPEnable");line=val(k,"LINEOUTEnable");}
 for(int i=0;i<2;i++){
 string s=i?"_R":"_L";b.level[i]=clamp(val(k,"OUT_volume"+s),0,90)-90;
 b.mute[i]=val(k,"MUTEEnable"+s);b.inv[i]=val(k,"ANTIEnable");}
 }
 }
 // This file is a local mix draft, never a firmware or vendor workspace write.
 void draft(istream* in,ostream* os){
 auto field=[&](auto &v,int lo=0,int hi=1){
 if(os)*os<<int(v)<<' ';
 else{int n;if(!(*in>>n)||n<lo||n>hi)throw runtime_error("bad draft");v=n;}
 };
 bool extended=true;
 if(os)*os<<"E2MIX2\n";else{string magic;*in>>magic;if(magic!="E2MIX1"&&magic!="E2MIX2")throw runtime_error("format");extended=magic=="E2MIX2";}
 field(tab,0,2);field(hp);field(line);
 if(extended){field(phoneGain);for(int i=0;i<2;i++){field(monitor[i]);field(phantom[i]);field(instrument[i]);}}
 auto pair=[&](Pair &a){
 field(a.link);field(a.route,-100000,100000);
 for(int i=0;i<2;i++){field(a.level[i],&a==&input?0:-90,&a==&input?20:12);field(a.pan[i],-50,50);field(a.mute[i]);field(a.solo[i]);field(a.inv[i]);}
 if(os)*os<<"\n";
 };
 pair(input);for(auto&m:mix)for(auto &a:m)pair(a);for(auto&a:out)pair(a);
 }
};
// E2Mix neutral mixer configuration, not a vendor firmware factory reset.
inline Session resetMixerSession(){
 return Session{};
}
inline Session loadFile(fs::path p){
 if(fs::file_size(p)>2000000)throw runtime_error("too large");
 ifstream f(p,ios::binary);if(!f)throw runtime_error("read");
 Session d;if(f.peek()=='E')d.draft(&f,nullptr);
 else{string data((istreambuf_iterator<char>(f)),{});d.read(data);}
 for(auto &p:d.out)for(auto &v:p.level)v=min(v,0);
 return d;
}
inline void level(Pair&a,int i,int n){a.level[i]=n;if(a.link)a.level[1-i]=n;}
