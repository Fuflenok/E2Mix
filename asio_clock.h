#pragma once
#include <array>
#include <vector>
#include <cstdint>
#include <algorithm>
namespace e2asio {
// Confirmed with local driver API 5.13 and two actual E2x2 snapshots.
using Words=std::array<uint32_t,0xc4/4>;
struct State{
 uint32_t rate=0,mode=0,preferred=0;
 std::vector<int> sizes;
 bool valid=false;
};
inline State parse(const Words& w){
 State s;
 // The reference control center passes word 1 as rate and word 4 as mode.
 // Word 7 holds preferred size; word 8 is the count of following sizes.
 if(w[1]<8000||w[1]>768000||w[8]==0||w[8]>32||w[4]>0x10000||(w[4]!=0&&w[4]!=0x10000))return s;
 s.rate=w[1];s.mode=w[4];s.preferred=w[7];
 for(uint32_t i=0;i<w[8];++i){
   uint32_t n=w[9+i];
   if(n==0||n>65536||(!s.sizes.empty()&&n<=uint32_t(s.sizes.back())))return {};
   s.sizes.push_back(int(n));
 }
 s.valid=std::find(s.sizes.begin(),s.sizes.end(),int(s.preferred))!=s.sizes.end();
 if(!s.valid)return {};
 return s;
}
}
