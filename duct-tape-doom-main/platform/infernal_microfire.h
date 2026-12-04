#ifndef DOOM_INFERNAL_MICROFIRE_H
#define DOOM_INFERNAL_MICROFIRE_H
#include "infernal_fx.h"
namespace doom_infernal_fx {
// Pure cosmetic playback of confirmed native trace segments. No actor ownership.
struct MicroFire {
    Vec start,end,pos,previous;
    float age=0,travel=dt,life=dt;
    uint32_t seed=0;
    bool contact=false,arrived=false;
};
struct MicroFirePool {
    static constexpr size_t capacity=20;
    std::vector<MicroFire> items;
    MicroFirePool(){items.reserve(capacity);}
    void clear(){items.clear();}
    void add(Vec start,Vec end,bool contact,uint32_t seed){
        Vec delta=end-start;float length=std::sqrt(dot(delta,delta));
        if(!std::isfinite(length)||length<.01f)return;
        // A tiny forward offset keeps the core outside the first-person near plane.
        start=start+delta*(std::min(6.f,length*.2f)/length);
        if(items.size()==capacity)items.erase(items.begin());
        MicroFire p;p.start=p.pos=p.previous=start;p.end=end;p.seed=seed;p.contact=contact;
        p.travel=std::clamp(length/820.f,2*dt,.48f);p.life=p.travel+2*dt;
        items.push_back(p);
    }
    template<class Trace,class Emit> void tick(Trace trace,Emit emit){
        for(auto &p:items){
            p.previous=p.pos;p.age+=dt;
            if(p.arrived)continue;
            Vec target=p.start+(p.end-p.start)*unit(p.age/p.travel);
            auto hit=trace(p.pos,target-p.pos);p.pos=hit.point;
            bool reached=p.age>=p.travel;
            if(hit.hit||reached){p.arrived=true;p.life=p.age+2*dt;emit(p,true,hit.hit||p.contact,hit.wet);}
            else emit(p,false,false,false);
        }
        items.erase(std::remove_if(items.begin(),items.end(),[](const auto &p){return p.age>=p.life;}),items.end());
    }
};
}
#endif
