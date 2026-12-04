#include "liquid_detail_map.h"
#include <cassert>
#include <cstdio>
#include <fstream>
int main(int argc,char **argv){
 using namespace doom3d::liquid_detail;
 for(unsigned k=1;k<=6;++k){auto a=build(k),b=build(k);assert(a==b);assert(a.size()==349524);
 for(int c=0;c<4;++c){unsigned lo=255,hi=0;for(int i=0;i<size*size;++i){lo=std::min(lo,unsigned(a[i*4+c]));hi=std::max(hi,unsigned(a[i*4+c]));}assert(hi-lo>25);}
 // Periodicity of all noise scales including negative positions.
 for(int n:{5,13,37,91})for(int i=0;i<50;++i){float u=i*.037f,v=i*.015f;assert(std::abs(noise(u,v,n,k)-noise(u+1.f,v-1.f,n,k))<.0001f);}
 if(argc>1){std::ofstream f(std::string(argv[1])+"/material_"+std::to_string(k)+".rgba",std::ios::binary);f.write(reinterpret_cast<const char*>(a.data()),a.size());assert(f.good());}}
 puts("PASS: 6 deterministic 256x256 RGBA8 material maps, complete mip chain, channel range and periodicity.");
}
