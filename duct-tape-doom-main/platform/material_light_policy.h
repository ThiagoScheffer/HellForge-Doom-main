#ifndef DOOM_MATERIAL_LIGHT_POLICY_H
#define DOOM_MATERIAL_LIGHT_POLICY_H

#include "emissive.h"
#include "lighting_model.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace doom_material_light {

enum class Kind : uint8_t { None, Indicator, Display, Fixture, Diffuser, Glass, Fire, Liquid, Custom,
                            Signal, ArtworkIndicator, ArtworkDiffuser, ArtworkLowerDiffuser, ArtworkStep, ArtworkAccent,
                            ConsoleDot, ConsolePulse, GreenPixel, ExitDoor, Bookshelf, SecurityStrip, MiniIndicator, ScreenText,
                            Teleport };

enum class EmitterShape : uint8_t { Point, Strip, Panel };
enum class EmitterAnimation : uint8_t { Steady, SignalPulse, SectorFlicker, TextureState };

struct EmitterProfile {
    float radius;
    float power;
    float minimumFixtureOutput;
    float maximumStrength=1.f;
    EmitterShape shape=EmitterShape::Point;
    EmitterAnimation animation=EmitterAnimation::Steady;
    bool live=false;
};
inline constexpr EmitterProfile artworkProfile(Kind kind) {
    switch (kind) {
    // Compact warning lamps need a usable contribution even in dark sectors.
    case Kind::Signal: return {56.f, 1.4f, .65f, .50f, EmitterShape::Point, EmitterAnimation::SignalPulse, true};
    case Kind::ArtworkIndicator: return {48.f, 1.15f, .35f, .30f, EmitterShape::Point, EmitterAnimation::TextureState, true};
    case Kind::ArtworkDiffuser: return {160.f, 1.35f, .25f, .90f, EmitterShape::Strip, EmitterAnimation::SectorFlicker};
    case Kind::ArtworkLowerDiffuser: return {128.f, 1.35f, .25f, .75f, EmitterShape::Strip, EmitterAnimation::SectorFlicker};
    case Kind::ArtworkStep: return {32.f, 1.15f, .45f, .16f, EmitterShape::Point, EmitterAnimation::Steady, true};
    case Kind::ArtworkAccent: return {72.f, 1.20f, .35f, .38f, EmitterShape::Strip, EmitterAnimation::Steady};
    case Kind::ConsoleDot: return {24.f, 1.15f, .45f, .12f, EmitterShape::Point, EmitterAnimation::Steady, true};
    case Kind::ConsolePulse: return {24.f, 1.4f, .65f, .12f, EmitterShape::Point, EmitterAnimation::SignalPulse, true};
    case Kind::GreenPixel: return {40.f, 1.15f, .45f, .22f, EmitterShape::Point, EmitterAnimation::Steady, true};
    case Kind::ExitDoor: return {56.f, 1.4f, .65f, .50f, EmitterShape::Point, EmitterAnimation::TextureState, true};
    case Kind::Bookshelf: return {64.f, 1.2f, .35f, .28f, EmitterShape::Point, EmitterAnimation::Steady};
    case Kind::SecurityStrip: return {56.f, 1.2f, .35f, .30f, EmitterShape::Strip, EmitterAnimation::Steady};
    case Kind::MiniIndicator: return {32.f, 1.15f, .45f, .18f, EmitterShape::Point, EmitterAnimation::Steady, true};
    case Kind::ScreenText: return {64.f, 1.2f, .35f, .25f, EmitterShape::Panel, EmitterAnimation::Steady};
    case Kind::Teleport: return {96.f, .17f, .55f};
    default: return {0.f, 1.f, 0.f};
    }
}
// Only promote single-category, fingerprint-corrected artwork. The legacy
// image has one emitter centroid/color; mixed masks need a separate design.
inline Kind artworkKind(float total, float led, float diffuse, float skull, float signal) {
    if (!(total > 0.f) || skull > 0.f) return Kind::None;
    constexpr float tolerance = 1e-7f;
    if (signal > 0.f && led == 0.f && diffuse == 0.f &&
        std::abs(total-signal) <= tolerance) return Kind::Signal;
    if (led > 0.f && signal == 0.f && diffuse == 0.f &&
        std::abs(total-led) <= tolerance) return Kind::ArtworkIndicator;
    if (diffuse > 0.f && signal == 0.f && led == 0.f &&
        std::abs(total-diffuse) <= tolerance) return Kind::ArtworkDiffuser;
    return Kind::None;
}
inline float artworkWeight(Kind kind, float coverage, float legacy) {
    if (!(coverage > 0.f)) return legacy;
    switch (kind) {
    case Kind::Signal: return std::clamp(coverage*128.f, .32f, .50f);
    case Kind::ArtworkIndicator: return std::max(legacy, std::clamp(coverage*8.f, .035f, .45f));
    case Kind::ArtworkDiffuser: return legacy;
    default: return legacy;
    }
}

inline Kind classify(int rule, bool flat, bool indicator, bool explicitMask,
                     bool correctedLed, bool correctedDiffuse, float weight) {
    if (!(weight > 0.f)) return Kind::None;
    if (indicator) return Kind::Indicator;
    switch (rule) {
    case DOOM_EMISSIVE_LAMP: return Kind::Fixture;
    case DOOM_EMISSIVE_PANEL: return Kind::Display;
    case DOOM_EMISSIVE_DIFFUSE: return Kind::Diffuser;
    case DOOM_EMISSIVE_TELEPORT: return Kind::Teleport;
    case DOOM_EMISSIVE_GLASS: return Kind::Glass;
    case DOOM_EMISSIVE_LAVA:
    case DOOM_EMISSIVE_MAGMA: return flat ? Kind::Liquid : Kind::Fire;
    case DOOM_EMISSIVE_SLIME: return Kind::Liquid;
    default:
        if (explicitMask) return Kind::Custom;
        if (correctedDiffuse) return Kind::Diffuser;
        if (correctedLed) return Kind::Indicator;
        return Kind::Fixture;
    }
}

// Match shaders/common.glsl signalGlow(), using the same interpolated level time.
inline float signalGlow(float time) {
    return .12f + .88f * (.5f - .5f * std::cos(time * 2.617994f));
}

inline float animationGain(EmitterAnimation animation,float time) {
    return animation==EmitterAnimation::SignalPulse?signalGlow(time):1.f;
}

inline float effectivePower(float nominal, float shine) {
    if (!std::isfinite(nominal) || !std::isfinite(shine) || nominal <= 0.f) return 0.f;
    return nominal * std::clamp(shine, 0.f, 1.f);
}

inline bool canEmit(float weight, float radius) {
    return std::isfinite(weight) && std::isfinite(radius) && weight > 0.f && radius > 0.f;
}

// Inferred fixtures only. Sector peak is authored evidence, not a binary
// on/off test. Retained native ambient limits redundant light, while existing
// fixture output and live sector flicker still control powered output.
inline float adaptiveRadius(doom_adaptive_kind kind, bool ceiling = false) {
    switch (kind) {
    case DOOM_ADAPTIVE_DISPLAY: return 64.f;
    case DOOM_ADAPTIVE_DOOR: return 48.f;
    // Ceiling fixtures need to reach the floor of a normal-height room.
    // Keep the tighter floor-fixture cap and the standard 256-unit flat range.
    case DOOM_ADAPTIVE_FLAT: return ceiling ? 256.f : 128.f;
    case DOOM_ADAPTIVE_WINDOW: return 192.f;
    case DOOM_ADAPTIVE_FIXTURE: return 224.f;
    default: return 0.f;
    }
}
inline float adaptiveStrength(doom_adaptive_kind kind, float emissionCoverage,
                              int sectorPeak, int model, float crowd, float placementCoverage, bool ceiling = false) {
    if (!std::isfinite(emissionCoverage)||!std::isfinite(crowd)||!std::isfinite(placementCoverage)) return 0.f;
    const float cap=kind==DOOM_ADAPTIVE_DISPLAY?.12f:kind==DOOM_ADAPTIVE_WINDOW?.65f:
        kind==DOOM_ADAPTIVE_FIXTURE?.90f:kind==DOOM_ADAPTIVE_FLAT?(ceiling?.65f:.45f):
        kind==DOOM_ADAPTIVE_DOOR?.12f:0.f;
    const float ambient=std::clamp(sectorPeak/255.f,0.f,1.f)*doom_lighting_model::ambientRetention(model);
    // Architectural lights need enough energy to survive the existing bake
    // falloff and quantization. Keep small electronic displays unchanged.
    const float coverageGain=(kind==DOOM_ADAPTIVE_DISPLAY||kind==DOOM_ADAPTIVE_DOOR)?4.f:8.f;
    const float weight=std::clamp(emissionCoverage*coverageGain,0.f,1.f);
    return cap*weight*(1.f-.5f*ambient)*doom_lighting_model::fixtureOutput(sectorPeak,model)*
        std::clamp(crowd,0.f,1.f)*std::clamp(placementCoverage,0.f,1.f);
}
// Caps apply to short point emitters. Pool transport uses its own geometry.
inline float sourceRadius(float legacy, Kind kind, bool sourceDriven) {
    if (!std::isfinite(legacy) || legacy <= 0.f) return 0.f;
    const auto profile=artworkProfile(kind);
    if (profile.radius > 0.f) return std::min(legacy, profile.radius);
    if (!sourceDriven) return legacy;
    if (kind == Kind::None) return 0.f;
    if (kind == Kind::Indicator) return std::min(legacy, 88.f);
    if (kind == Kind::Display) return std::min(legacy * .65f, 128.f);
    return legacy;
}

inline size_t maskSize(int width, int height) {
    constexpr int limit = 8192;
    if (width <= 0 || height <= 0 || width > limit || height > limit) return 0;
    return static_cast<size_t>(width) * height;
}

// Indexed coverage is binary here. The PNG's own alpha is already in value.
inline uint8_t explicitTexel(float value, uint8_t coverage) {
    if (!coverage || !std::isfinite(value)) return 0;
    return static_cast<uint8_t>(std::clamp(value * 255.f, 0.f, 255.f));
}

// Zero denotes a missing mask. A valid all-zero replacement has an identity.
inline uint64_t explicitMaskIdentity(const uint8_t *mask, size_t size, int width, int height) {
    if (!mask || !size || size != maskSize(width, height)) return 0;
    uint64_t hash = 14695981039346656037ull;
    for (int dimension : {width, height}) {
        hash = (hash ^ (dimension & 255)) * 1099511628211ull;
        hash = (hash ^ (dimension >> 8)) * 1099511628211ull;
    }
    for (size_t i = 0; i < size; ++i) hash = (hash ^ mask[i]) * 1099511628211ull;
    return hash ? hash : 1;
}

} // namespace doom_material_light
#endif
