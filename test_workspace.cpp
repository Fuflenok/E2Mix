#include "workspace.h"
#include <cassert>
#include <chrono>
#include <iostream>
int main(){
#ifdef _WIN32
 winrt::init_apartment(winrt::apartment_type::single_threaded);
#endif
 workspace::ReconnectTracker tracker;
 if(tracker.observe(0,false)||tracker.observe(1,false)||tracker.observe(1,true)||tracker.observe(1,true)||tracker.observe(1,false)||tracker.observe(1,true))return 7;
 if(tracker.observe(2,false)||!tracker.observe(2,true)||tracker.observe(2,true)||tracker.observe(2,false)||tracker.observe(2,true)||!tracker.observe(3,true))return 8;
 auto root=fs::temp_directory_path()/ ("e2mix-cache-test-"+to_string(chrono::steady_clock::now().time_since_epoch().count()));
 auto path=root/"last-session.e2mix";
 Session s;s.tab=2;s.input.level[0]=17;s.mix[2][3].level[1]=-9;s.out[0].route=48;s.phantom[1]=true;
 if(!workspace::save(path,s))return 1;
 if(workspace::serialize(loadFile(path))!=workspace::serialize(s))return 2;
 s.input.level[0]=5;s.phantom[1]=false;
 if(!workspace::save(path,s)||workspace::serialize(loadFile(path))!=workspace::serialize(s))return 3;
 auto dir=root/"presets";auto b=dir/"B.e2mix",a=dir/"A.e2mix";
 if(!workspace::save(b,s)||!workspace::save(a,s))return 4;
 {ofstream f(dir/"notes.txt");f<<"ignore";}
 if(workspace::presets(dir)!=vector<fs::path>{a,b})return 5;
 if(workspace::serialize(loadFile(a))!=workspace::serialize(s))return 6;
 fs::remove(a);fs::remove(b);fs::remove(dir/"notes.txt");fs::remove(dir);fs::remove(path);fs::remove(root);
 cout<<"Workspace persistence passed (no hardware writes)\\n";
}
