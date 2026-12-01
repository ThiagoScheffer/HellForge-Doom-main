#ifndef HELLFORGE_WIND_AMBIENCE_RULES_H
#define HELLFORGE_WIND_AMBIENCE_RULES_H
#include <stdint.h>
#include <math.h>
static inline uint32_t WindAmbience_Hash(uint32_t h) {
    h=(h^(h>>16))*0x7feb352du;h=(h^(h>>15))*0x846ca68bu;return h^(h>>16);
}
static inline float WindAmbience_Point(uint32_t seed,uint32_t cell) {
    float u=(WindAmbience_Hash(seed+cell*0x9e3779b9u)&0xffffffu)/16777216.f;
    // Long lulls and occasional clear-air gusts, not persistent full volume.
    return .08f+.52f*u*u;
}
static inline float WindAmbience_Gain(int enabled,uint32_t seed,int tics,int rate,float rain) {
    if(!enabled)return 1.f;
    double age=(tics>0?tics:0)/(double)(rate>0?rate:35);
    uint32_t cell=(uint32_t)(age/12.0);
    float t=(float)(age/12.0-cell);t=t*t*(3.f-2.f*t);
    float a=WindAmbience_Point(seed,cell),b=WindAmbience_Point(seed,cell+1u);
    float dry=a+(b-a)*t;
    rain=isfinite(rain)?fminf(1.f,fmaxf(0.f,rain)):0.f;
    return dry+(1.f-dry)*rain;
}
#endif
