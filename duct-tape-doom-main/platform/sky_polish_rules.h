#ifndef HELLFORGE_SKY_POLISH_RULES_H
#define HELLFORGE_SKY_POLISH_RULES_H
#include "atmospheric_cycle.h"
#include "celestial_lighting.h"
namespace doom_cycle {
// The sun and optional moon share a stable solar visibility reference.
// Moon rises optically during late twilight, never rotates the bake.
inline float lunarWeight(const State &s,Environment e,bool enabled) {
    return enabled&&s.active&&!hell(e)&&e!=Environment::Unknown ?
        1.f-smooth(s.day/.22f):0.f;
}
inline void applyMoon(State &s,Environment e,bool enabled) {
    const float w=lunarWeight(s,e,enabled);
    if(w<=0.f)return;
    const auto moon=doom3d::celestialProfile(doom3d::CelestialSource::Moon);
    s.energy+=moon.energy*w;
    s.diffuse=mix(s.diffuse,moon.ambient,w);
    // Preserve the outdoor dark-scene baseline; the moon adds directional
    // light and diffuse fill, not artificial ambient or exposure lift.
    for(int c=0;c<3;++c)s.tint[c]=mix(s.tint[c],moon.tint[c],w);
}
inline float duskStyle(const State &s) {
    return s.active?smooth((1.f-s.day)/.65f)*smooth(s.day/.08f):0.f;
}
// Legacy sky ABI: zero=solar, one=manual moon, >=2=cycle moon.
// Reserving a gap avoids rounding a tiny lunar share into the manual marker.
inline float encodeCycleMoon(float share) {return share>0.f?2.f+std::clamp(share,0.f,1.f):0.f;}
struct DiscMix {float gain,moonShare;};
inline DiscMix discMix(float day,float solarGlow,float moonWeight) {
    const float solar=std::clamp(day,0.f,1.f)*std::max(0.f,solarGlow);
    const float lunar=.95f*std::clamp(moonWeight,0.f,1.f);
    const float total=solar+lunar;
    return {total,total>0.f?lunar/total:0.f};
}
}
#endif
