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
}
#endif
