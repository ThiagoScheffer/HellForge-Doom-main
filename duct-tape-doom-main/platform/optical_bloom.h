#ifndef HELLFORGE_OPTICAL_BLOOM_H
#define HELLFORGE_OPTICAL_BLOOM_H
#include "material_light_policy.h"
namespace doom3d {
// Coverage is a texture-space hint, not a screen-space brightness estimate.
inline float opticalCoverage(float coverage) {
    return std::isfinite(coverage)?std::clamp(coverage,0.f,1.f):1.f;
}
// Artistic emission-to-halo coefficients; never used by world light emitters.
inline float opticalBloomWeight(doom_material_light::Kind kind,float coverage,bool signal) {
    using K=doom_material_light::Kind;
    float strength=.35f;
    switch(kind) {
    case K::None: strength=.35f;break; // Unclassified custom masks remain restrained.
    case K::Indicator:case K::ArtworkIndicator:case K::ConsoleDot:case K::MiniIndicator:case K::GreenPixel:strength=1.f;break;
    case K::Signal:case K::ConsolePulse:strength=1.f;break;
    case K::ArtworkAccent:case K::SecurityStrip:strength=1.f;break;
    case K::Fixture:strength=.85f;break;
    case K::Diffuser:case K::ArtworkDiffuser:case K::ArtworkLowerDiffuser:strength=.35f;break;
    case K::Display:strength=.25f;break;
    case K::ScreenText:strength=.15f;break;
    case K::ExitDoor:strength=.45f;break;
    case K::ArtworkStep:case K::Bookshelf:strength=.30f;break;
    case K::Fire:strength=.35f;break;
    case K::Liquid:strength=.25f;break;
    case K::Glass:return 0.f;
    case K::Custom:strength=.45f;break;
    }
    if(signal)strength=1.f;
    // Large emissive masks should not fog an entire room. Compact sources
    // keep their nominal halo even on a large texture with sparse emission.
    return strength*(1.f-.5f*std::clamp((opticalCoverage(coverage)-.10f)/.65f,0.f,1.f));
}
}
#endif
