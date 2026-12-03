#include "internal.h"
#include "megacity_hd_art.generated.h"
#include "hd_asset_chunks.h"
#include <miniz.h>

namespace doom3d {
std::array<GpuTextureRef,2> megacityArtwork;
static bool megacityArtworkAttempted=false;
void prepareMegacityArtwork() {
    if(megacityArtworkAttempted)return;
    megacityArtworkAttempted=true;
    using namespace megacity_hd_art;
    auto load=[](const Chunk *chunks,size_t count,size_t packedBytes,size_t bytes) {
        std::vector<unsigned char> packed;
        if(!hd_asset::decodeBase64(chunks,count,packedBytes,packed))return GpuTextureRef{};
        std::vector<unsigned char> pixels(bytes);
        mz_ulong decoded=static_cast<mz_ulong>(pixels.size());
        if(mz_uncompress(pixels.data(),&decoded,packed.data(),static_cast<mz_ulong>(packedBytes))!=MZ_OK||decoded!=pixels.size())return GpuTextureRef{};
        return gpuCreateTexture(GpuFormat::RGBA8,width,height,pixels.data(),width*4,levels);
    };
    try {
        auto base=load(color,sizeof(color)/sizeof(color[0]),colorPackedBytes,colorBytes);
        auto masks=base?load(emission,sizeof(emission)/sizeof(emission[0]),emissionPackedBytes,emissionBytes):GpuTextureRef{};
        if(base&&masks) {megacityArtwork={std::move(base),std::move(masks)};return;}
    } catch(const std::bad_alloc &) {}
    fprintf(stderr,"Megacity Ambient: HD artwork unavailable, retaining original sky.\n");
}
void resetMegacityArtwork() {megacityArtwork={};megacityArtworkAttempted=false;}
}
