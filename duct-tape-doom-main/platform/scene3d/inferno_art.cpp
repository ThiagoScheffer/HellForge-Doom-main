#include "internal.h"
#include "inferno_art.generated.h"
#include <miniz.h>
#include <cstring>

namespace doom3d {
std::array<GpuTextureRef,2> infernoArtwork;
static bool infernoArtworkAttempted=false;
void prepareInfernoArtwork() {
    if(infernoArtworkAttempted)return;
    infernoArtworkAttempted=true;
    using namespace inferno_art;
    auto load=[](const char *const *chunks,size_t packedBytes,size_t bytes,GpuFormat format,int stride) {
        std::vector<unsigned char> packed(packedBytes);
        for(size_t offset=0;offset<packedBytes;offset+=12000)
            std::memcpy(packed.data()+offset,chunks[offset/12000],std::min(size_t(12000),packedBytes-offset));
        std::vector<unsigned char> pixels(bytes);
        mz_ulong decoded=static_cast<mz_ulong>(pixels.size());
        if(mz_uncompress(pixels.data(),&decoded,packed.data(),static_cast<mz_ulong>(packedBytes))!=MZ_OK||decoded!=pixels.size())return GpuTextureRef{};
        return gpuCreateTexture(format,width,height,pixels.data(),width*stride,levels);
    };
    try {
        auto base=load(color,colorPackedBytes,colorBytes,GpuFormat::RGBA8,4);
        auto masks=base?load(emission,emissionPackedBytes,emissionBytes,GpuFormat::R8,1):GpuTextureRef{};
        if(base&&masks) {infernoArtwork={std::move(base),std::move(masks)};return;}
    } catch(const std::bad_alloc &) {}
    fprintf(stderr,"Inferno Ambient: artwork unavailable, retaining original Hell scenery.\n");
}
void resetInfernoArtwork() {infernoArtwork={};infernoArtworkAttempted=false;}
}
