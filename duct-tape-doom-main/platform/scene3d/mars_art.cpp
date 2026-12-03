#include "internal.h"
#include "mars_planet.generated.h"
#include <miniz.h>
#include <cstring>

namespace doom3d {
static bool marsArtworkAttempted=false;
void prepareMarsArtwork() {
    if(marsArtworkAttempted)return;
    marsArtworkAttempted=true;
    using namespace mars_planet_art;
    try {
        std::vector<unsigned char> pixels(bytes);
        mz_ulong decoded=static_cast<mz_ulong>(pixels.size());
        if(mz_uncompress(pixels.data(),&decoded,packed,static_cast<mz_ulong>(sizeof(packed)))!=MZ_OK||
           decoded!=pixels.size()) {
            fprintf(stderr,"Mars artwork: embedded texture could not be decompressed; using procedural fallback.\n");
            return;
        }
        marsArtwork=gpuCreateTexture(GpuFormat::RGBA8,width,height,pixels.data(),width*4,levels);
        if(!marsArtwork)
            fprintf(stderr,"Mars artwork: GPU texture unavailable; using procedural fallback.\n");
    } catch(const std::bad_alloc &) {
        fprintf(stderr,"Mars artwork: insufficient memory; using procedural fallback.\n");
    }
}

void resetMarsArtwork() {marsArtwork=nullptr;marsArtworkAttempted=false;}
}
