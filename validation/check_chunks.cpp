#include "../platform/scene3d/deimos_hd_art.generated.h"
#include <cstdio>
#include <cstring>
using namespace deimos_hd_art;
template<std::size_t N> bool write(const char *path,const Chunk (&chunks)[N],std::size_t bytes){
    FILE *f=std::fopen(path,"wb");if(!f)return false;std::size_t n=0;
    for(const auto &c:chunks){if(c.size>4096||std::fwrite(c.data,1,c.size,f)!=c.size){std::fclose(f);return false;}n+=c.size;}
    return std::fclose(f)==0&&n==bytes;
}
int main(int argc,char **argv){if(argc!=3)return 1;return write(argv[1],color,colorPackedBytes)&&write(argv[2],emission,emissionPackedBytes)?0:2;}
