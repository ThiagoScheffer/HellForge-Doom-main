#ifndef HELLFORGE_OPTICAL_GLOW_H
#define HELLFORGE_OPTICAL_GLOW_H

#include "optical_bloom.h"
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

// Broad optical diffusion has its own material budget. Keep large luminous
// surfaces and decorative artwork restrained; never grant emission eligibility.
inline float opticalGlowMaterialWeight(doom_material_light::Kind kind,float coverage,bool signal) {
    using K=doom_material_light::Kind;
    float strength=.20f;
    switch(kind) {
    case K::None: strength=.20f;break;
    case K::Indicator:case K::ArtworkIndicator:case K::ConsoleDot:case K::MiniIndicator:case K::GreenPixel:
    case K::Signal:case K::ConsolePulse:case K::ArtworkAccent:case K::SecurityStrip:strength=1.f;break;
    case K::Fixture:strength=.75f;break;
    case K::Diffuser:case K::ArtworkDiffuser:case K::ArtworkLowerDiffuser:strength=.25f;break;
    case K::Display:strength=.18f;break;
    case K::ScreenText:strength=.10f;break;
    case K::ExitDoor:strength=.40f;break;
    case K::ArtworkStep:case K::Bookshelf:strength=.20f;break;
    case K::Fire:strength=.20f;break;
    case K::Liquid:strength=.18f;break;
    case K::Glass:return 0.f;
    case K::Custom:strength=.35f;break;
    }
    if(signal)strength=1.f;
    return strength*(1.f-.65f*std::clamp((opticalCoverage(coverage)-.10f)/.65f,0.f,1.f));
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
