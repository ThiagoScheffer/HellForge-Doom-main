#ifndef HELLFORGE_CELESTIAL_BOUNCE_H
#define HELLFORGE_CELESTIAL_BOUNCE_H
#include "baked_lighting.h"
#include "celestial_transmission.h"
namespace doom3d {
// Six channels: legacy/static RGB plus neutral celestial RGB. Preserve the
// clear-weather headroom of 2.7, then keep the lamp contribution fixed when
// live celestial energy changes. The fallback reproduces the old combined bake.
inline void splitBounceRadiance(const float *albedo,const float *lamp,const float *glass,
                                const float *sunEnergy,float visible,float sectorLight,bool split,float *out) {
    float shown[3];
    for(int c=0;c<3;++c)shown[c]=lamp[c]+glass[c]*sunEnergy[c];
    const float before=std::max({shown[0],shown[1],shown[2]});
    fillHeadroom(shown,sectorLight);
    const float kept=before>0?std::max({shown[0],shown[1],shown[2]})/before:1.0f;
    for(int c=0;c<3;++c) {
        out[c]=albedo[c]*(split?lamp[c]*kept:shown[c]+sunEnergy[c]*visible);
        out[c+3]=split?albedo[c]*(visible+glass[c]*kept):0.0f;
    }
}
}
#endif
