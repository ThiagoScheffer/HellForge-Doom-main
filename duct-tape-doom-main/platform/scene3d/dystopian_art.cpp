#include "internal.h"
#include "dystopian_art.generated.h"
#include <miniz.h>
#include <cstring>

namespace doom3d {
std::array<GpuTextureRef,2> dystopianArtwork;
static bool dystopianArtworkAttempted=false;

void prepareDystopianArtwork() {
    if(dystopianArtworkAttempted)return;
    dystopianArtworkAttempted=true;
    using namespace dystopian_art;
    const auto load=[](const unsigned char *packed,size_t packedBytes) {
        std::vector<unsigned char> pixels(bytes);
        mz_ulong decoded=static_cast<mz_ulong>(pixels.size());
        if(mz_uncompress(pixels.data(),&decoded,packed,static_cast<mz_ulong>(packedBytes))!=MZ_OK||decoded!=pixels.size())
            return GpuTextureRef{};
        return gpuCreateTexture(GpuFormat::RGBA8,width,height,pixels.data(),width*4,levels);
    };
    try {
        auto base=load(color,sizeof(color));
        auto masks=base?load(emission,sizeof(emission)):GpuTextureRef{};
        if(base&&masks) {
            dystopianArtwork={std::move(base),std::move(masks)};
            return;
        }
    } catch(const std::bad_alloc &) {
        // The procedural scenery remains usable under memory pressure.
    }
    fprintf(stderr,"Dystopian Ambient: architecture atlas unavailable, using procedural scenery.\n");
}

// A dedicated Inferno cache uses the same sampler slots, not the approved
// architecture atlas. Lazily allocated only when a Hell profile is needed.
void resetDystopianArtwork() {dystopianArtwork={};dystopianArtworkAttempted=false;}
}
