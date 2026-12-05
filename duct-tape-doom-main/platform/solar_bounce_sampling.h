#ifndef HELLFORGE_SOLAR_BOUNCE_SAMPLING_H
#define HELLFORGE_SOLAR_BOUNCE_SAMPLING_H
#include "baked_lighting.h"
namespace doom3d {
using SolarBounceDirections=std::array<std::array<float,3>,16>;
inline SolarBounceDirections solarBounceDirections(const float normal[3]) {
    SolarBounceDirections result{};
    // A fixed, staggered cosine-weighted quadrature. Compatible normals use
    // identical directions independent of strip index, cell or worker.
    for(int n=0;n<16;++n) {
        const int ring=n&3,angle=n>>2;
        cosineDirection(normal,(ring+.5f)/4.f,std::fmod((angle+.5f)/4.f+ring*.0618034f,1.f),result[n].data());
    }
    return result;
}
inline std::array<float,3> solarBounceColor(const std::array<float,3> &muted) {
    // Input retains 25% chroma; recover 50% chroma for sunlight only.
    const float grey=.299f*muted[0]+.587f*muted[1]+.114f*muted[2];
    std::array<float,3> result{};
    for(int c=0;c<3;++c)result[c]=std::clamp(grey+2.f*(muted[c]-grey),0.f,1.f);
    return result;
}
inline float solarBounceAnchor(float original,int cell,int extent,int count,int step) {
    if(count<=1)return original;
    const int previous=(count-2)*step+step/2,last=std::min((count-1)*step+step/2,extent-1);
    if(last<previous+step&&cell>=previous)
        return count-2.f+std::clamp((cell-previous)/(float)std::max(1,last-previous),0.f,1.f);
    return original;
}
// Existing camera bake.w carries a tint in 0..4. Multiples of 8 carry
// a distinct solar-only gain (integer percent), leaving the tint range free.
inline float packSolarBounceControls(float tint,float intensity,bool solar,float lunarShare) {
    const float requested=solar?std::clamp(intensity,0.f,100.f)*(125.f/60.f):100.f;
    const float gain=solar?requested+(100.f-requested)*std::clamp(lunarShare,0.f,1.f):100.f;
    return std::clamp(tint,0.f,4.f)+8.f*std::round(gain);
}
inline float solarBounceControlGain(float packed) {return std::floor(packed/8.f)*.01f;}
}
#endif
