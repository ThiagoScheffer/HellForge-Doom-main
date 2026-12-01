#ifndef HELLFORGE_SKY_CYCLE_RULES_H
#define HELLFORGE_SKY_CYCLE_RULES_H
#include "atmospheric_cycle.h"
#include <vector>
namespace doom_cycle {
// Weather remains independent of the time-of-day curve. Cosmetic cloud banks
// change gradually even when water rain is disabled. No native RNG or bake key.
inline constexpr bool automaticClouds(Environment e) {
    return e==Environment::Phobos||e==Environment::Starport||e==Environment::E4||e==Environment::City;
}
inline float fairCloud(double seconds,uint32_t seed) {
    if(!std::isfinite(seconds)||seconds<0.)return 0.f;
    constexpr double interval=100.;
    const double whole=std::floor(seconds/interval);
    const uint32_t cell=uint32_t(std::fmod(whole,4294967296.));
    auto value=[seed](uint32_t i) {
        const float u=random01(seed+i*0x9e3779b9u);
        // Clear spells and overcast spells, with intermediate broken clouds.
        return smooth((u-.32f)/.48f);
    };
    return mix(value(cell),value(cell+1u),smooth(float(seconds/interval-whole)));
}
inline float twilight(const State &s) {return s.active?4.f*s.day*(1.f-s.day):0.f;}
inline constexpr int referencePreset(int requested,bool automatic) {return automatic?1:requested;}
// Choose the lowest unobstructed valley across the measured terrain panorama.
// Clearance includes the whole enlarged dusk disc plus a small parallax margin.
// Direction is computed once from stable terrain; never from the clock.
inline std::array<float,2> duskAnchor(const std::vector<int> &crest,int height,float fallbackYaw) {
    constexpr float pi=3.14159265358979323846f;
    if(crest.empty()||height<=0)return {fallbackYaw,24.f*pi/180.f};
    const int width=int(crest.size());
    const int half=std::max(1,int(std::ceil(width*5.f/360.f)));
    int best=0,bestRow=-1;
    float bestDistance=10.f;
    for(int x=0;x<width;++x) {
        int row=height;
        for(int d=-half;d<=half;++d)row=std::min(row,crest[(x+d+width)%width]);
        const float yaw=-(x+.5f)*2.f*pi/width;
        const float distance=std::abs(std::remainder(yaw-fallbackYaw,2.f*pi));
        if(row>bestRow||(row==bestRow&&distance<bestDistance)) {
            best=x;bestRow=row;bestDistance=distance;
        }
    }
    const float horizon=std::atan((.70f-float(bestRow)/height)/.68f);
    const float elevation=std::max(20.f*pi/180.f,horizon+6.f*pi/180.f);
    return {-(best+.5f)*2.f*pi/width,elevation};
}
// Coarse optical epochs only: never affect persistent lighting or shadow keys.
inline int probeEpoch(bool active,float day,float cloud,int previous=-1) {
    if(!active)return -1;
    const auto bin=[](float x,int n,int old,float hysteresis) {
        x=std::isfinite(x)?std::clamp(x,0.f,1.f):0.f;
        if(x<=.02f)return 0;
        if(x>=.98f)return n;
        // Prevent expensive six-face recapture oscillation near a boundary.
        if(old>=0&&old<=n&&std::abs(x-float(old)/n)<=.5f/n+hysteresis)return old;
        return int(x*n+.5f);
    };
    return bin(day,8,previous>=0?previous/5:-1,.025f)*5+
        bin(cloud,4,previous>=0?previous%5:-1,.04f);
}
inline float marsAngularRadius(Environment e) {
    // Mean Mars radius 3390 km; mean center distances 9378/23459 km.
    return e==Environment::Phobos?std::asin(3390.f/9378.f):
           e==Environment::Deimos?std::asin(3390.f/23459.f):0.f;
}
}
#endif
