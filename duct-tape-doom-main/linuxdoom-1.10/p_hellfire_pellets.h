#ifndef P_HELLFIRE_PELLETS_H
#define P_HELLFIRE_PELLETS_H
#include "p_ammunition.h"
// DOOM game-space hit scan. Reuses the native SSG angular/slope variation,
// while retaining the separate fantasy thermal effect and its hit policy.
static inline void P_HellfirePellets(mobj_t *actor,fixed_t slope,
    int (*randomByte)(void),void (*trace)(mobj_t *,angle_t,fixed_t,fixed_t,int))
{
    for(int n=0;n<FA_HELLFIRE_PELLETS;++n){
        int spreadX=randomByte();spreadX-=randomByte();
        int spreadY=randomByte();spreadY-=randomByte();
        // Multiplication avoids undefined signed left-shift for negative spread.
        angle_t angle=actor->angle+(angle_t)(spreadX*524288);
        trace(actor,angle,FA_HELLFIRE_RANGE*FRACUNIT,slope+spreadY*32,FA_HELLFIRE_DAMAGE);
    }
}
#endif
