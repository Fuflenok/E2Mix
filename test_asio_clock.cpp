#include "asio_clock.h"
#include <iostream>
int main(){
 using namespace e2asio;
 Words w{};w[0]=w[1]=48000;w[4]=0x10000;w[5]=2120;w[6]=2424;w[7]=2048;w[8]=9;
 for(int i=0;i<9;i++)w[9+i]=8u<<i;
 auto a=parse(w);if(!a.valid||a.preferred!=2048||a.mode!=0x10000||a.sizes.size()!=9||a.rate!=48000)return 1;
 w[5]=584;w[6]=696;w[7]=512;
 auto b=parse(w);if(!b.valid||b.preferred!=512||b.sizes!=a.sizes||b.mode!=a.mode)return 2;
 w[8]=50;if(parse(w).valid)return 3;w[8]=9;
 w[7]=123;if(parse(w).valid)return 4;w[7]=512;
 w[4]=123;if(parse(w).valid)return 5;w[4]=0;
 if(!parse(w).valid)return 6;
 w[5]=80;w[6]=72;w[7]=8;auto unsafe=parse(w);if(!unsafe.valid||unsafe.mode!=0||unsafe.preferred!=8)return 8;
 w[10]=8;if(parse(w).valid)return 7;
 std::cout<<"ASIO buffer snapshots and invalid data checks passed\n";
}
