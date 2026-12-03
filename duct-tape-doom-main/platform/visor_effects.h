#ifndef DOOM_VISOR_EFFECTS_H
#define DOOM_VISOR_EFFECTS_H
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace doom_visor {
inline float unit(float n){return std::isfinite(n)?std::clamp(n,0.f,1.f):0.f;}
struct Film {
    float water=0,blood=0,bloodAge=0,seed=0,crimson=0;
    uint64_t lastDischarge=0;int lastTic=-1;
    void impact(uint64_t discharge,int tic,float distance){
        if(!std::isfinite(distance)||distance<0||distance>128.f||
           (discharge?discharge==lastDischarge:lastTic==tic))return;
        lastDischarge=discharge;lastTic=tic;
        blood=unit(blood+(.45f+.35f*(1.f-distance/128.f)));bloodAge=0;
        seed=float((uint32_t(discharge?discharge:tic)*2654435761u)>>8)/16777216.f;
    }
    void tick(float rain,float drySeconds,float dt,float redRain=0.f){
        rain=unit(rain);dt=std::clamp(dt,0.f,.25f);drySeconds=std::clamp(drySeconds,1.f,10.f);
        redRain=unit(redRain);float moisture=std::max(rain,redRain);
        water=unit(water+dt*(moisture*.8f-(1.f-moisture)/drySeconds));
        crimson=std::min(water,unit(crimson+dt*(redRain*.8f-(1.f-redRain)/drySeconds-rain*.5f)));
        blood=unit(blood-dt*(1.f/9.f+rain*.3f));bloodAge=std::min(12.f,bloodAge+dt);
    }
};
inline float curvature(float strength){return .04f*unit(strength);}
// Center stays fixed; radial displacement ramps outside central 40%.
inline float radialScale(float r2,float amount){float t=unit((r2-.16f)/.84f);return 1.f-amount*t*t;}
}
#endif
