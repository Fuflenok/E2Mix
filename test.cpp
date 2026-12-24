#include "model.h"
#include <cassert>
#include <sstream>
int main(int argc,char**argv){
#ifdef _WIN32
 winrt::init_apartment();
#endif
 for(int i=1;i<argc;i++){
 auto d=loadFile(argv[i]);
 level(d.mix[0][1],0,-18);assert(d.mix[0][1].level[1]==-18);
 d.mix[1][1].link=false;level(d.mix[1][1],0,-12);
 assert(d.mix[1][1].level[1]!=-12&&d.mix[0][1].level[0]==-18);
 d.phoneGain=true;d.monitor[0]=true;d.phantom[1]=true;d.instrument[0]=true;
 stringstream s,t;d.draft(nullptr,&s);Session b;b.draft(&s,nullptr);b.draft(nullptr,&t);assert(s.str()==t.str());
 bool caught=false;try{b.read("{}");}catch(...){caught=true;}assert(caught);
 puts("import, link, buses, draft, malformed: OK");}
}
