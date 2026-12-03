#include "phobos_hd_art.generated.h"
#include <cstdio>
#include <cstdlib>
#include <cstddef>
using namespace phobos_hd_art;
template<std::size_t N> bool write(const Chunk(&chunks)[N],std::size_t expected,const char *path){
    FILE *f=std::fopen(path,"wb");if(!f)return false;
    std::size_t n=0;for(const auto& c:chunks){if(c.size>4096||std::fwrite(c.data,1,c.size,f)!=c.size){std::fclose(f);return false;}n+=c.size;}
    return std::fclose(f)==0&&n==expected;
}
int main(int argc,char** argv){return argc==3&&write(color,colorPackedBytes,argv[1])&&write(emission,emissionPackedBytes,argv[2])?0:1;}
