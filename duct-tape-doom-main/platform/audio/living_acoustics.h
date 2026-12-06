/* HELLFORGE Living Acoustics: original material policy, bounded source index
 * and procedural sound design. No scripts or recordings from external mods. */
#ifndef HF_LIVING_ACOUSTICS_H
#define HF_LIVING_ACOUSTICS_H
#include <math.h>
#include <stdint.h>
#include <string.h>
#include "ambient_synth.h"
#define HF_LIVING_FIRST AMBIENT_CAVERN
#define HF_LIVING_COUNT 5
#define HF_LIVING_MAX_SPOTS 8192
#define HF_LIVING_HASH_SIZE 16384
#define HF_LIVING_AUDIBLE_SPOTS 48
static inline int HF_LivingKind(int k) { return k>=HF_LIVING_FIRST && k<HF_LIVING_FIRST+HF_LIVING_COUNT; }
static inline int HF_LivingPrefix(const char *s,const char *prefix) {
    while(*prefix) { unsigned char c=(unsigned char)*s++; if(c>='a'&&c<='z') c-=32; if(c!=(unsigned char)*prefix++)return 0; } return 1;
}
/* Explicit stock-style families, not arbitrary substring matching. Legacy
 * classified sources keep their sound; two targeted layers supplement them. */
static inline int HF_LivingMaterial(const char *name,int flat,int ceiling,int sky,int legacy) {
    if(!name || !*name) return -1;
    if(legacy==AMBIENT_NUKAGE && flat && !ceiling &&
       (HF_LivingPrefix(name,"NUKAGE") || (HF_LivingPrefix(name,"SLIME") &&
        strlen(name)==7 && name[5]=='0' && name[6]>='1' && name[6]<='8'))) return AMBIENT_RADIOACTIVE;
    if(legacy==AMBIENT_COMPUTER || legacy==AMBIENT_CRT) return AMBIENT_ELECTRICAL;
    if(legacy>=0) return -1;
    if(HF_LivingPrefix(name,"SKIN") || HF_LivingPrefix(name,"FLESH") || HF_LivingPrefix(name,"SFLR6") || HF_LivingPrefix(name,"SFLR7")) return AMBIENT_ORGANIC;
    if(HF_LivingPrefix(name,"MARBLE") || HF_LivingPrefix(name,"GSTONE") || HF_LivingPrefix(name,"DEM1_") || HF_LivingPrefix(name,"DEM2_") || HF_LivingPrefix(name,"FLOOR7_2")) return AMBIENT_INFERNAL;
    if(!sky && (HF_LivingPrefix(name,"ROCK") || HF_LivingPrefix(name,"ASHWALL") || HF_LivingPrefix(name,"RROCK") || HF_LivingPrefix(name,"GRNROCK"))) return AMBIENT_CAVERN;
    return -1;
}
static inline uint32_t HF_LivingCellHash(int x,int y,int z) {
    uint32_t h=(uint32_t)x*0x9e3779b1u ^ (uint32_t)y*0x85ebca77u ^ (uint32_t)z*0xc2b2ae3du;
    h^=h>>16;h*=0x7feb352du;h^=h>>15;return h;
}
static inline uint32_t HF_LivingRandom(uint32_t *s) { uint32_t v=*s;v^=v<<13;v^=v>>17;v^=v<<5;return *s=v; }
static inline float HF_LivingNoise(uint32_t *s) {return (HF_LivingRandom(s)>>8)*(2.0f/16777216.0f)-1.0f;}
/* Original layered sound design. Generated once, loop seam handled by bank.
 * Low bed + sparse resonant events; all state is local and deterministic. */
static inline void HF_LivingRender(int kind,unsigned seed,int rate,float *out,int frames) {
    if(!HF_LivingKind(kind)||!out||rate<4000||frames<=0)return;
    uint32_t rng=seed?seed:1;float low=0,slow=0,env=0,phase=0,frequency=600,decay=.999f;
    float bed=0,drift=0;int next=rate/3;
    const float tau=6.28318530718f;
    for(int i=0;i<frames;++i) {
        float n=HF_LivingNoise(&rng);low+=.085f*(n-low);slow+=.0025f*(n-slow);
        drift+=.0006f*(n-drift);float t=(float)i/rate;
        if(i==next) {
            float r=.5f+.5f*HF_LivingNoise(&rng);phase=0;
            switch(kind) {
                case AMBIENT_CAVERN: frequency=1100+1400*r;env=.28f;decay=expf(-1.f/(rate*.085f));next+=rate*(.55f+2.4f*r);break;
                case AMBIENT_ORGANIC: frequency=95+130*r;env=.22f;decay=expf(-1.f/(rate*.23f));next+=rate*(.55f+1.5f*r);break;
                case AMBIENT_INFERNAL: frequency=180+90*r;env=.05f;decay=expf(-1.f/(rate*.65f));next+=rate*(2+3*r);break;
                case AMBIENT_RADIOACTIVE: frequency=1900+1100*r;env=.42f;decay=expf(-1.f/(rate*.009f));next+=rate*(.10f+.85f*r);break;
                default: frequency=650+900*r;env=.12f;decay=expf(-1.f/(rate*.035f));next+=rate*(.3f+1.8f*r);break;
            }
        }
        phase+=tau*frequency/rate;if(phase>tau)phase-=tau;
        float pulse=sinf(phase)*env;env*=decay;
        switch(kind) {
            case AMBIENT_CAVERN: bed=.065f*low+.09f*slow; pulse+=.35f*env*sinf(phase*2.f);break;
            case AMBIENT_ORGANIC: bed=(.10f*low+.12f*slow)*(.65f+.35f*sinf(t*3.1f));pulse+=env*.22f*low;break;
            case AMBIENT_INFERNAL: bed=.035f*sinf(tau*48*t+drift*8)+.025f*sinf(tau*73*t)+.09f*slow;break;
            case AMBIENT_RADIOACTIVE: bed=.055f*low; pulse=.5f*pulse+.5f*env*n;break;
            default: bed=.025f*sinf(tau*100*t)+.013f*sinf(tau*201*t)+.04f*low;break;
        }
        out[i]+=bed+pulse;
    }
}
#endif
