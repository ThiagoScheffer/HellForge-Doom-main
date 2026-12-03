#ifndef HELLFORGE_CELESTIAL_LIGHTING_H
#define HELLFORGE_CELESTIAL_LIGHTING_H
#include <array>
#include <algorithm>
namespace doom3d {
// One directional source per level; never add solar and lunar energy twice.
enum class CelestialSource { Sun, Moon, Eclipse, BloodEclipse };
inline constexpr int resolvedSkyMode(int mode,bool commercial,int episode,int map) {
    mode=std::clamp(mode,0,5);
    return mode!=1?mode:commercial?(map<=11?2:map<=20?5:4):(episode==2?3:episode>=3?4:2);
}
inline constexpr CelestialSource selectCelestial(bool moon,bool eclipse,int mode,bool inferno,bool bloodHell) {
    if(eclipse&&mode==4&&(inferno||bloodHell))return bloodHell?CelestialSource::BloodEclipse:CelestialSource::Eclipse;
    return moon?CelestialSource::Moon:CelestialSource::Sun;
}
inline constexpr bool isEclipse(CelestialSource source) {
    return source==CelestialSource::Eclipse||source==CelestialSource::BloodEclipse;
}
struct CelestialProfile {
    float energy,ambient,sky,shade,gain;
    std::array<float,3> tint;
};
// Presentation 0=Classic, 1=Enhanced, 2=Horror. Only eclipses use the controls.
inline constexpr CelestialProfile celestialProfile(CelestialSource source,int presentation=0,float worldGain=1.f) {
    if(isEclipse(source)&&presentation>0) {
        const float gain=std::clamp(worldGain,.5f,1.5f);
        if(presentation>=2)return {.78f*gain,.23f,.34f,.90f,.95f,{1.f,.30f,.19f}};
        return {.72f*gain,.26f,.40f,.85f,.90f,{1.f,.43f,.26f}};
    }
    // Artistic exposure ratios relative to the existing authored daylight.
    switch(source) {
        case CelestialSource::Moon: return {.28f,.20f,.32f,.55f,.45f,{.58f,.76f,1.f}};
        case CelestialSource::Eclipse:
        case CelestialSource::BloodEclipse: return {.48f,.30f,.48f,.75f,.65f,{1.f,.32f,.22f}};
        default: return {1.f,1.f,1.f,1.f,1.f,{1.f,1.f,1.f}};
    }
}
// Matches bloodEclipseCenter in shaders/sky_eclipse.glsl. Degrees.
inline constexpr std::array<float,2> eclipseAngles(CelestialSource source) {
    return source==CelestialSource::BloodEclipse?std::array<float,2>{-52.f,23.f}:std::array<float,2>{0.f,29.f};
}
}
#endif
