// Atmospheric Light Immersion 1.0: pure weather and precipitation policy.
#pragma once
#include <algorithm>
#include <cmath>
#include <array>
#include "flash_lighting.h"
namespace doom_atmospheric_light {
inline float unit(float x) {return std::isfinite(x)?std::clamp(x,0.f,1.f):0.f;}
inline float intensity(float x) {return std::isfinite(x)?std::clamp(x,0.f,2.f):1.f;}
inline int quality(int q) {return std::clamp(q,0,2);}
inline int candidates(int q) {return 4+4*quality(q);}
inline int rainSamples(int q) {return quality(q)==0?1:2;}
struct Air {float scatter=0,diffusion=0,densityScale=1;};
// Fog and precipitation govern water/aerosol scattering; night only raises
// perceived optical diffusion. No response to disabled sun or dark rooms.
inline Air evaluate(bool enabled,bool scatter,bool diffuse,float rain,float fog,float night,float exposure,
                    float scatterStrength,float diffusionStrength) {
    if(!enabled)return {};
    const float open=unit(exposure),dark=unit(night);
    const float moisture=std::max(unit(rain)*.85f,unit(fog))*open;
    return {scatter?moisture*intensity(scatterStrength):0.f,
        diffuse?std::min(1.8f,intensity(diffusionStrength)*open*(.15f*dark+moisture*(.45f+1.25f*dark))):0.f,
        scatter?1.f+.8f*moisture*std::min(1.f,intensity(scatterStrength)):1.f};
}
inline float openAmount(const doom_flash_t &f,float x,float y,float z) {
    if(f.strength<=0.f||f.position[3]<=0.f||f.direction[3]>0.f)return 0.f;
    const float dx=x-f.position[0],dy=y-f.position[1],dz=z-f.position[2];
    const float t=doom_flash_reach(dx,dy,dz,&f);
    return f.strength*t*t*(3.f-2.f*t)*doom_flash_emission(dx,dy,dz,&f);
}
// Preserve the light's hue and bound overlapping sources in display space.
inline std::array<float,3> coupleRain(std::array<float,3> base,const std::array<float,3>& light) {
    const float peak=std::max({0.f,light[0],light[1],light[2]});
    const float scale=.9f/std::max(1.f,peak);
    for(int c=0;c<3;++c)base[c]=unit(base[c]+std::max(0.f,light[c])*scale);
    return base;
}
}
