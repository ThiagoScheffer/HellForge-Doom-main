#ifndef HELLFORGE_KINETIC_FEEDBACK_H
#define HELLFORGE_KINETIC_FEEDBACK_H
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

// Rendering/audio policy only. No simulation state, allocation or gameplay RNG.
namespace doom_kinetic {
enum class Weapon { None, Chaingun, Shotgun, SuperShotgun, Rocket, BFG };
struct Profile {float degrees,seconds;};
inline Profile profile(Weapon weapon) {
    switch(weapon) {
    case Weapon::Chaingun:return {.22f,.120f};
    case Weapon::Shotgun:return {.65f,.160f};
    case Weapon::SuperShotgun:return {1.20f,.240f};
    case Weapon::Rocket:return {.90f,.220f};
    case Weapon::BFG:return {1.50f,.320f};
    default:return {0,0};
    }
}
inline float bounded(float v,float lo,float hi,float fallback=0.f) {
    return std::isfinite(v)?std::clamp(v,lo,hi):std::clamp(fallback,lo,hi);
}
inline float envelope(float age,float duration) {
    if(!std::isfinite(age)||!std::isfinite(duration)||duration<=0||age<0||age>=duration)return 0;
    constexpr float halfPi=1.57079632679f;
    const float t=age/duration;
    if(t<.12f)return std::sin(t/.12f*halfPi);
    const float c=std::cos((t-.12f)/.88f*halfPi);
    return c*c;
}
struct Kick {
    struct Pulse {double start=0;Profile p{};};
    std::array<Pulse,4> pulses{};
    unsigned next=0;
    void clear(){*this={};}
    void fire(Weapon weapon,double now) {
        const auto p=profile(weapon);
        if(p.seconds>0&&std::isfinite(now))pulses[next++%pulses.size()]={now,p};
    }
    float degrees(double now,float gain) const {
        if(!std::isfinite(now))return 0;
        float sum=0;
        for(const auto &p:pulses)sum+=p.p.degrees*envelope(float(now-p.start),p.p.seconds);
        return std::clamp(sum*bounded(gain,0,2),0.f,3.f);
    }
};
inline void rotatePitch(float *forward,float *up,float radians) {
    const float c=std::cos(radians),s=std::sin(radians);
    for(int i=0;i<3;++i){const float f=forward[i],u=up[i];forward[i]=c*f+s*u;up[i]=c*u-s*f;}
}
inline float aimOffset(float radians,float projectionY){return -std::tan(radians)*projectionY;}
inline float bodyResponse(int lost,int spawnHealth,float strength) {
    if(lost<=0)return 0;
    const float share=std::min(1.f,float(lost)/std::max(1,spawnHealth));
    return bounded((.25f+.75f*std::sqrt(share))*bounded(strength,0,2),0,1);
}
// Samples are selected by a cosmetic round-robin, not by weapon lethality.
enum class Material { Native=0, Organic=1, Metal=2 };
struct Contact {
    std::uintptr_t actor=0;
    float x=0,y=0,z=0,distance=0;
    int lost=0;
    Material material=Material::Native;
    bool punch=false;
    int dominantLoss=0;
    float priority()const{return (1.f+.012f*std::min(lost,100))/(1.f+std::max(0.f,distance)/160.f);}
};
constexpr unsigned maxContacts=48,maxSoundsPerTic=3;
struct Batch {
    std::array<Contact,maxContacts> items{};
    unsigned count=0;
    void clear(){count=0;}
    bool contains(std::uintptr_t actor)const {
        for(unsigned i=0;i<count;++i)if(items[i].actor==actor)return true;
        return false;
    }
    bool add(Contact hit) {
        if(!hit.actor||hit.lost<=0||hit.material==Material::Native||!std::isfinite(hit.distance)||hit.distance>=1200.f)return false;
        for(unsigned i=0;i<count;++i)if(items[i].actor==hit.actor) {
            auto &old=items[i];
            // One contact cue per target per simulation tic; prefer the dominant material.
            if(hit.lost>old.dominantLoss){old.dominantLoss=hit.lost;old.material=hit.material;old.x=hit.x;old.y=hit.y;old.z=hit.z;}
            old.lost=std::min(10000,std::min(10000,old.lost)+std::min(10000,hit.lost));
            old.punch=old.punch||hit.punch;
            old.distance=std::min(old.distance,hit.distance);
            return true;
        }
        hit.lost=std::min(10000,hit.lost);hit.dominantLoss=hit.lost;
        if(count<items.size()){items[count++]=hit;return true;}
        auto weakest=std::min_element(items.begin(),items.end(),[](const Contact&a,const Contact&b){return a.priority()<b.priority();});
        if(hit.priority()<=weakest->priority())return false;
        *weakest=hit;return true;
    }
    void prioritize(){
        // Stable insertion sort over a bounded array; no heap allocation.
        for(unsigned i=1;i<count;++i){
            const Contact hit=items[i];unsigned j=i;
            while(j&&items[j-1].priority()<hit.priority()){items[j]=items[j-1];--j;}
            items[j]=hit;
        }
    }
};
inline float soundLevel(int lost,bool punch,float volume) {
    if(lost<=0)return 0;
    return bounded(volume,0,1)*(.42f+.28f*std::sqrt(std::min(1.f,lost/65.f)))*(punch?.85f:1.f);
}
}
#endif
