#ifndef HELLFORGE_ABYSSAL_ENVIRONMENT_H
#define HELLFORGE_ABYSSAL_ENVIRONMENT_H
#include "atmospheric_cycle.h"
namespace doom_abyssal {
// Simulation policy: strict night interval, not darkness in a room or an eclipse.
inline bool night(bool compatible,bool sun,int clock,bool moon,bool eclipse,int skyMode,
                  doom_cycle::Environment env,double seconds,bool valid=true) {
    if(!compatible||!sun||env==doom_cycle::Environment::Unknown)return false;
    const bool hell=doom_cycle::hell(env);
    if(clock==1||clock==2) {
        if(!valid||!std::isfinite(seconds)||(hell&&skyMode!=4))return false;
        const double t=doom_cycle::wrap(seconds);
        return t<5.*3600.||t>=20.*3600.;
    }
    return clock==0&&moon&&!(hell&&eclipse&&skyMode==4);
}
// A deterministic absolute-tic view of the same atmospheric Front. It skips
// whole weather events, not individual simulation ticks, on save restoration.
// Cache lifetime is presentation-only; reconstruction depends only on seed/tic.
struct RainTimeline {
    doom_cycle::Front front{};
    uint32_t seed=0;
    int64_t start=0,span=1,last=-1;
    double entryAge=0.;
    void setSpan(int rate) {
        span=std::max<int64_t>(1,int64_t(std::ceil((front.wait+front.duration()-entryAge)*rate)));
    }
    doom_cycle::Front at(uint32_t value,int tic,int rate=35) {
        const int64_t target=std::max(0,tic);
        if(last<0||seed!=value||target<last){seed=value;front.reset(seed,true);start=0;entryAge=front.age;setSpan(rate);}
        while(target-start>=span){start+=span;front.next();entryAge=0.;setSpan(rate);}
        front.age=entryAge+double(target-start)/rate;last=target;return front;
    }
};
inline int waterRainPercent(bool compatible,bool accelerated,bool configured,bool blood,float intensity) {
    return compatible&&accelerated&&configured&&!blood&&std::isfinite(intensity)?
        int(std::lround(100.f*std::clamp(intensity,0.f,1.f))):0;
}
}
#endif
