#ifndef DOOM_VISOR_EFFECTS_H
#define DOOM_VISOR_EFFECTS_H
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include "liquid_runoff.h"
namespace doom_visor {
inline float unit(float n){return std::isfinite(n)?std::clamp(n,0.f,1.f):0.f;}
inline float finiteClamp(float n,float lo,float hi,float fallback){return std::isfinite(n)?std::clamp(n,lo,hi):fallback;}
inline uint32_t hash(uint32_t h){h^=h>>16;h*=0x7feb352du;h^=h>>15;h*=0x846ca68bu;return h^(h>>16);}
inline float random(uint32_t seed){return float(hash(seed)>>8)/16777216.f;}
constexpr int maxStains=4;
struct Stain {
    float x=0,y=0,halfHeight=0,amount=0,age=0;
    int variant=0,tint=0;
    bool flip=false;
};
struct Film {
    // Legacy controls remain functional for Classic artwork/fallback.
    float water=0,blood=0,bloodAge=0,seed=0,crimson=0;
    float liquidTime=0,lastSupply=0;
    uint64_t lastDischarge=0;int lastTic=-1;
    std::array<Stain,maxStains> stains{};
    // Small recent ID ring handles interleaved contacts without unbounded state.
    std::array<uint64_t,8> recent{};unsigned next=0;
    void clearBlood(){blood=bloodAge=seed=0;stains={};}
    bool impact(uint64_t discharge,int tic,float distance,float lateral=0.f,int tint=0){
        if(!std::isfinite(distance)||distance<0||distance>128.f||
           (discharge?std::find(recent.begin(),recent.end(),discharge)!=recent.end():lastTic==tic))return false;
        if(discharge)recent[next++%recent.size()]=discharge;
        lastDischarge=discharge;lastTic=tic;
        float proximity=1.f-distance/128.f;
        blood=unit(blood+(.45f+.35f*proximity));bloodAge=0;
        uint32_t s=hash(uint32_t(discharge?discharge:uint64_t(tic))^uint32_t(discharge>>32));
        seed=random(s);
        Stain st;st.variant=int(s%4);st.tint=tint==5?5:tint==4?4:std::clamp(tint,0,2);st.flip=(s&4u)!=0;
        lateral=finiteClamp(lateral,-1.f,1.f,0.f);
        float side=std::abs(lateral)>.12f?(lateral<0?-1.f:1.f):(s&8u?1.f:-1.f);
        st.x=side*(.56f+.20f*std::abs(lateral)+.10f*random(s+1));
        st.y=-.46f+.48f*random(s+2);st.halfHeight=.25f+.13f*proximity+.05f*random(s+3);
        st.amount=.72f+.28f*proximity;
        auto replace=std::min_element(stains.begin(),stains.end(),[](const Stain&a,const Stain&b){
            if(a.amount!=b.amount)return a.amount<b.amount;
            return a.age>b.age;
        });
        *replace=st;return true;
    }
    void tick(float rain,float drySeconds,float dt,float redRain=0.f,float lifetime=12.f){
        rain=unit(rain);redRain=unit(redRain);dt=finiteClamp(dt,0.f,.25f,0.f);
        drySeconds=finiteClamp(drySeconds,1.f,10.f,4.f);lifetime=finiteClamp(lifetime,3.f,25.f,12.f);
        float moisture=std::max(rain,redRain);
        if(water>0.f||moisture>0.f)liquidTime+=dt;
        if(moisture>0.f)lastSupply=liquidTime;
        // Supply and evaporation independent: no light-rain dead zone.
        // Exact first-order integration for stable equilibrium across tick sizes.
        auto evolve=[&](float value,float supply,float loss){
            float rate=supply+loss;if(rate<=0)return value;
            float eq=supply/rate;return unit(eq+(value-eq)*std::exp(-rate*dt));
        };
        // At zero exposure the film clears to 1% in the selected drying time.
        float dryRate=4.605171f/drySeconds;
        water=evolve(water,.9f*moisture,dryRate*(1.f-moisture));
        crimson=std::min(water,evolve(crimson,.9f*redRain,dryRate*(1.f-redRain)+rain*.7f));
        if(moisture==0.f&&water<=.01001f)water=crimson=liquidTime=lastSupply=0.f;
        if(redRain==0.f&&crimson<=.01001f)crimson=0.f;
        blood=unit(blood-dt*(1.f/9.f+rain*.3f));bloodAge=std::min(12.f,bloodAge+dt);
        for(auto &st:stains)if(st.amount>0.f){
            st.age+=dt;
            // Independent opacity; clean water washes faster, blood rain does not.
            float loss=dt*(1.f/lifetime+rain*.18f);
            st.amount=std::max(0.f,st.amount-loss);
            if(st.age>=lifetime||st.amount<=.001f)st={};
        }
    }
};
inline float curvature(float strength){return .04f*unit(strength);}
// Center stays fixed; radial displacement ramps outside central 40%.
inline float radialScale(float r2,float amount){float t=unit((r2-.16f)/.84f);return 1.f-amount*t*t;}
}
#endif
