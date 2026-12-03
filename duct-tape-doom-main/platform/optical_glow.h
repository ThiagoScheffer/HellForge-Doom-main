#ifndef HELLFORGE_OPTICAL_GLOW_H
#define HELLFORGE_OPTICAL_GLOW_H

#include <algorithm>
#include <cmath>

namespace doom3d {
inline constexpr float kDefaultOpticalGlowIntensity=.35f;
inline constexpr float kMaximumOpticalIntensity=1.5f;

inline float opticalGlowStrength(float value) {
    return std::isfinite(value)?std::clamp(value,0.f,kMaximumOpticalIntensity):0.f;
}

struct OpticalPassPolicy {
    int bloomMode=0;
    float bloomIntensity=0.f,glowIntensity=0.f;
    bool bloomActive() const {return bloomMode!=0&&bloomIntensity>0.f;}
    bool glowActive() const {return glowIntensity>0.f;}
    bool active() const {return bloomActive()||glowActive();}
};

inline OpticalPassPolicy makeOpticalPassPolicy(bool allowed,int bloomMode,float bloomIntensity,
                                               bool glowEnabled,float glowIntensity) {
    if(!allowed)return {};
    bloomMode=std::clamp(bloomMode,0,2);
    bloomIntensity=bloomMode?opticalGlowStrength(bloomIntensity):0.f;
    return {bloomIntensity>0.f?bloomMode:0,bloomIntensity,
            glowEnabled?opticalGlowStrength(glowIntensity):0.f};
}

// Only used when the caller has already identified actual luminous artwork.
inline float opticalGlowPixelWeight(float r,float g,float b,float alpha,bool eligible,bool eye) {
    if(!eligible||eye||alpha<=0.f)return 0.f;
    const float peak=std::max({r,g,b}),floor=std::min({r,g,b});
    const float saturation=peak>0.f?(peak-floor)/peak:0.f;
    const float luminance=r*.2126f+g*.7152f+b*.0722f;
    const float white=std::clamp((luminance-.70f)/.30f,0.f,1.f);
    const float colour=std::clamp((peak-.70f)/.30f,0.f,1.f)*
                       std::clamp((saturation-.20f)/.60f,0.f,1.f);
    return std::clamp(std::max(white,colour)*alpha,0.f,1.f);
}
}
#endif
