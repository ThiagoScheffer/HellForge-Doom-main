#ifndef HELLFORGE_ATMOSPHERIC_SKYLIGHT_H
#define HELLFORGE_ATMOSPHERIC_SKYLIGHT_H
#include "celestial_lighting.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
namespace doom3d {
// Diffuse atmospheric radiance is independent of the directional source's
// visibility, cloud projection and lamp flicker. All values are artistic
// exposure ratios, not lux. Use the geometry bake only as a sky-access mask.
enum class SkyFillKind { Neutral, E1Cloudy, Deimos, Inferno, Brown, City, Blood, E4Cloudy };
struct AtmosphericSkylight { float strength=0.f; std::array<float,3> tint{1.f,1.f,1.f}; };
inline constexpr float mixSky(float a,float b,float t) {return a+(b-a)*t;}
inline constexpr std::array<float,3> mixSkyTint(std::array<float,3> a,std::array<float,3> b,float t) {
    return {mixSky(a[0],b[0],t),mixSky(a[1],b[1],t),mixSky(a[2],b[2],t)};
}
inline constexpr SkyFillKind skyFillKind(int episodeAtmosphere,bool cloudyE1,bool brownArtwork,bool cloudyE4=false) {
    switch(episodeAtmosphere) {
        case 1:return SkyFillKind::Inferno;
        case 2:return SkyFillKind::Deimos;
        case 3:return SkyFillKind::Brown;
        case 4:return SkyFillKind::City;
        case 5:return SkyFillKind::Blood;
        default:return cloudyE1?SkyFillKind::E1Cloudy:cloudyE4?SkyFillKind::E4Cloudy:brownArtwork?SkyFillKind::Brown:SkyFillKind::Neutral;
    }
}
// Cloud-only stock skies have diffuse daylight but no coherent solar beam.
// Clear and dusk keep a directional source; moon and eclipse bypass this rule.
inline constexpr float daylightProfileScale(bool cloudArtwork,int variant) {
    return !cloudArtwork?1.f:variant==2?.42f:variant==1?1.f:0.f;
}
inline constexpr float duskElevationDegrees=12.f;
inline constexpr float celestialBeamTransmission(float weather,bool variantSolar,float storm) {
    const float t=std::clamp((storm-.25f)/.60f,0.f,1.f);
    return std::clamp(weather,.35f,1.f)*(variantSolar?1.f-t*t*(3.f-2.f*t):1.f);
}
inline constexpr bool atmosphericPresetEligible(bool commercial,bool mountains,bool orange,bool brown,bool city=false) {
    return commercial?(brown||city):(mountains||orange);
}
// An explicit stock Phobos preset overrides the authored sun-hidden flag.
// The original cloudy option and all other authored skies keep their rules.
// A validated shaped terrain profile is sufficient even if the independent
// painted scenery profile was rejected. Both paths use the same selection.
inline constexpr int selectCloudSkyPreset(int requested,bool eligible,bool deepSky,int skyMode,
    bool moonlight,bool authoredSun,bool phobos,bool paintedValid,bool terrainValid) {
    if(!eligible||!deepSky||skyMode<2||moonlight||(!authoredSun&&!phobos)||
       !(paintedValid||(phobos&&terrainValid)))return 0;
    return std::clamp(requested,0,2);
}
// Same rain/curtain input is used by the visible Clear-sky preset. A gradual
// return to the original cloud field avoids clear-blue skies in heavy rain.
inline constexpr float brownClearStorm(float rain,float curtain) {
    return std::clamp(std::max(rain,curtain),0.f,1.f);
}
inline constexpr int brownSkyWeatherBin(float storm) {
    return int(std::clamp(storm,0.f,1.f)*16.f+.5f);
}
inline AtmosphericSkylight atmosphericSkylight(SkyFillKind kind,CelestialSource source,
    std::array<float,3> art,int brownVariant,float weatherTransmission,float cold,
    float clearStorm,bool authoredDaylight,bool enabled,int eclipsePresentation=0,float eclipseWorldIntensity=1.f) {
    float strength=.32f;
    auto tint=art;
    switch(kind) {
        case SkyFillKind::E1Cloudy:strength=.43f;tint=mixSkyTint(art,{.74f,.85f,1.f},.62f);break;
        case SkyFillKind::E4Cloudy:strength=.36f;tint=mixSkyTint(art,{1.f,.78f,.53f},.60f);break;
        case SkyFillKind::Deimos:strength=.37f;tint=mixSkyTint({.55f,.75f,1.f},{.68f,.86f,1.f},std::clamp(cold,0.f,1.f));break;
        case SkyFillKind::Inferno:strength=.27f;tint={1.f,.46f,.27f};break;
        case SkyFillKind::Brown:strength=.35f;tint=mixSkyTint(art,{1.f,.82f,.63f},.65f);break;
        case SkyFillKind::City:strength=.25f;tint={1.f,.69f,.49f};break;
        case SkyFillKind::Blood:strength=.24f;tint={1.f,.39f,.47f};break;
        default:break;
    }
    if((kind==SkyFillKind::Brown||kind==SkyFillKind::E1Cloudy||kind==SkyFillKind::E4Cloudy)&&source==CelestialSource::Sun) {
        if(brownVariant==1) {
            const float storm=float(brownSkyWeatherBin(clearStorm))/16.f;
            strength=mixSky(.31f,strength,storm);
            tint=mixSkyTint({.78f,.88f,1.f},tint,storm);
        } else if(brownVariant==2) {
            strength=.26f;tint={1.f,.74f,.53f};
        }
    }
    const auto celestial=celestialProfile(source,eclipsePresentation,eclipseWorldIntensity);
    if(source==CelestialSource::Moon)tint=mixSkyTint(tint,celestial.tint,.78f);
    else if(isEclipse(source))tint=mixSkyTint(tint,celestial.tint,.70f);
    // Diffuse scattering survives clouds and rain better than the direct beam.
    // Use the existing smoothed weather envelope, not a second additive storm
    // signal. Moon/eclipses already have lower ambient exposure in 2.6.
    strength*=celestial.ambient*mixSky(.55f,1.f,std::clamp(weatherTransmission,.35f,1.f));
    if(source==CelestialSource::Sun&&!authoredDaylight)strength*=.12f;
    return {enabled?strength:0.f,tint};
}
// Camera outdoor.z formerly held skyCast only (negative = master OFF).
// Keep its negative sentinel; integral bits now store sky enable and the
// quantized window strength. Fractional part holds half the authored tint.
// The existing shared Camera and all descriptor bindings stay unchanged.
inline constexpr float brownCloudProjectionScale(int variant,float storm) {
    return variant==1?float(2+(14*brownSkyWeatherBin(storm)+8)/16)/16.f:1.f;
}
inline float packAtmosphericControls(bool master,bool sky,bool windows,float strength,float cast,float cloudScale=1.f) {
    if(!master)return -1.f;
    const int quarters=windows?int(std::lround(std::clamp(strength,.5f,2.f)*4.f)):0;
    const int reduction=int(std::lround((1.f-std::clamp(cloudScale,0.f,1.f))*16.f));
    return float((reduction<<5)|(sky?16:0)|quarters)+.5f*std::clamp(cast,0.f,1.f);
}
inline constexpr bool atmosphericOutdoorEnabled(float packed) {return packed>=0.f&&(int(packed)&16)!=0;}
inline constexpr float atmosphericWindowStrength(float packed) {return packed>=0.f?float(int(packed)&15)*.25f:0.f;}
inline constexpr float atmosphericSkyCast(float packed) {return packed>=0.f?(packed-float(int(packed)))*2.f:0.f;}
inline constexpr float atmosphericCloudScale(float packed) {return packed>=0.f?1.f-float((int(packed)>>5)&31)/16.f:0.f;}
inline constexpr float unpackSkyVisibility(uint8_t packed) {return float(packed>>4)/15.f;}
// GLSL twin in sector_light.glsl. Diffuse energy is additional RGB, outside
// the local lamp budget. A small sky-only indoor fill preserves the old Sky
// light option; Window light increases it without inventing point emitters.
inline constexpr float atmosphericFill(float level,float visible,bool outdoor,bool sky,float windows) {
    const float gain=outdoor?(sky?1.f:0.f):(.35f*(sky?1.f:0.f)+.75f*windows);
    return std::clamp(level*std::clamp(visible*1.2f,0.f,1.f)*gain,0.f,.60f);
}
}
#endif
