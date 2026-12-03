#include "internal.h"
#include "phobos_hd_art.generated.h"
#include <miniz.h>
#include <cstring>

namespace doom3d {
std::array<GpuTextureRef,2> phobosArtwork;
static bool phobosArtworkAttempted=false;
void preparePhobosArtwork() {
    if(phobosArtworkAttempted)return;
    phobosArtworkAttempted=true;
    using namespace phobos_hd_art;
    auto load=[](const Chunk *chunks,size_t count,size_t packedBytes,size_t bytes) {
        std::vector<unsigned char> packed(packedBytes);
        size_t offset=0;
        for(size_t i=0;i<count;++i) {
            if(chunks[i].size>packedBytes-offset)return GpuTextureRef{};
            std::memcpy(packed.data()+offset,chunks[i].data,chunks[i].size);
            offset+=chunks[i].size;
        }
        if(offset!=packedBytes)return GpuTextureRef{};
        std::vector<unsigned char> pixels(bytes);
        mz_ulong decoded=static_cast<mz_ulong>(pixels.size());
        if(mz_uncompress(pixels.data(),&decoded,packed.data(),static_cast<mz_ulong>(packedBytes))!=MZ_OK||decoded!=pixels.size())return GpuTextureRef{};
        return gpuCreateTexture(GpuFormat::RGBA8,width,height,pixels.data(),width*4,levels);
    };
    try {
        auto base=load(color,sizeof(color)/sizeof(color[0]),colorPackedBytes,colorBytes);
        auto masks=base?load(emission,sizeof(emission)/sizeof(emission[0]),emissionPackedBytes,emissionBytes):GpuTextureRef{};
        if(base&&masks) {phobosArtwork={std::move(base),std::move(masks)};return;}
    } catch(const std::bad_alloc &) {}
    fprintf(stderr,"Phobos Ambient: artwork unavailable, retaining original sky.\n");
}
void resetPhobosArtwork() {phobosArtwork={};phobosArtworkAttempted=false;}
}
