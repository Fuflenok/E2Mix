#pragma once
#include "model.h"
#include <sstream>
#ifndef _WIN32
#include <QSaveFile>
#include <QStandardPaths>
#endif
namespace workspace {
// A momentary loss of meter freshness is not a new USB connection.
struct ReconnectTracker{
 uint64_t previous=0;
 bool observe(uint64_t generation,bool ready){
   if(!ready||!generation||generation==previous)return false;
   bool reconnect=previous!=0;previous=generation;return reconnect;
 }
};
inline string serialize(Session session){
 ostringstream out;session.draft(nullptr,&out);return out.str();
}
inline fs::path lastPath(){
#ifdef _WIN32
 wchar_t dir[32768]{};auto len=GetEnvironmentVariableW(L"LOCALAPPDATA",dir,DWORD(size(dir)));
 if(!len||len>=size(dir))return {};
 return fs::path(dir)/L"E2Mix"/L"last-session.e2mix";
#else
 auto dir=QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
 if(dir.isEmpty())return {};
 return fs::path(dir.toStdString())/"last-session.e2mix";
#endif
}
inline fs::path presetDirectory(){auto p=lastPath();return p.empty()?fs::path{}:p.parent_path()/"presets";}
inline vector<fs::path> presets(const fs::path& directory){
 vector<fs::path> paths;if(directory.empty())return paths;
 try{for(auto& file:fs::directory_iterator(directory))if(file.is_regular_file()&&!file.is_symlink()&&file.path().extension()==".e2mix")paths.push_back(file.path());}catch(...){}
 sort(paths.begin(),paths.end());return paths;
}
// Last-known UI values only. Saving or loading never sends device commands.
inline bool save(const fs::path& path,const Session& session){
 if(path.empty())return false;
 try{
   fs::create_directories(path.parent_path());auto contents=serialize(session);
#ifdef _WIN32
   auto temp=path;temp+=L".tmp-"+to_wstring(GetCurrentProcessId());
   {ofstream f(temp,ios::binary|ios::trunc);f.write(contents.data(),contents.size());f.close();if(!f){fs::remove(temp);return false;}}
   if(!MoveFileExW(temp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){fs::remove(temp);return false;}
#else
   QSaveFile f(QString::fromStdString(path.string()));
   if(!f.open(QIODevice::WriteOnly)||f.write(contents.data(),contents.size())!=qint64(contents.size())||!f.commit())return false;
#endif
   return true;
 }catch(...){return false;}
}
}
