#ifndef HF_GLASS_SIMULATION_H
#define HF_GLASS_SIMULATION_H
// Original HELLFORGE material state. No engine, renderer or gameplay RNG dependency.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>
namespace hfglass {
enum class Impact : uint8_t { Bullet, Rifle, Shotgun, Slug, Bolo, Hellfire, Plasma, Ion, Thermal, Arc, Blast };
enum class Profile : uint8_t { Window, Screen, Fixture, Reinforced, Visor, Decoration };
struct Mark { float x=0,y=0; uint8_t radius=0,thermal=0; uint32_t born=0; };
struct State {
    std::array<Mark,8> marks{};
    unsigned count=0, damage=0;
    uint64_t lastDischarge=0;
    bool broken=false,detached=false;
};
struct Result { bool changed=false,shatter=false,destroy=false,thermal=false; };
inline unsigned strength(uint32_t seed,Profile profile=Profile::Window) {
    switch(profile){case Profile::Screen:case Profile::Fixture:return 2;case Profile::Reinforced:return 8;case Profile::Visor:return 6;default:return 4+(seed&1u);}
}
inline unsigned radius(Impact k){switch(k){case Impact::Slug:return 5;case Impact::Bolo:return 3;case Impact::Plasma:return 4;case Impact::Ion:return 8;case Impact::Thermal:return 14;case Impact::Arc:return 5;default:return 2;}}
inline bool thermal(Impact k){return k==Impact::Plasma||k==Impact::Ion||k==Impact::Thermal||k==Impact::Arc;}
inline float reach(const Mark &m){return m.thermal?m.radius+3.f:13.f+std::max(0,int(m.radius)-2);}
inline unsigned heat(const Mark &m,uint32_t now){return !m.thermal||now<m.born||now-m.born>=105?0u:15u-(now-m.born)*15u/105u;}
inline Result hit(State &s,Impact k,uint64_t discharge,float x,float y,uint32_t now,uint32_t seed,bool progressive=true,Profile p=Profile::Window){
    if(!std::isfinite(x)||!std::isfinite(y)||s.detached)return {};
    if(k==Impact::Blast){s.broken=s.detached=true;return {true,true,true,false};}
    if(s.broken)return {};
    const bool hot=thermal(k);
    if(discharge&&s.lastDischarge==discharge&&k!=Impact::Bolo)return {};
    const bool fresh=!discharge||s.lastDischarge!=discharge;
    if(discharge)s.lastDischarge=discharge;
    if(!progressive||k==Impact::Shotgun||k==Impact::Hellfire){s.broken=true;return {true,true,false,false};}
    if(fresh)s.damage+=k==Impact::Slug?2:k==Impact::Thermal?2:1;
    if(s.damage>=strength(seed,p)){s.broken=true;return {true,true,false,hot};}
    Mark m{x,y,(uint8_t)radius(k),(uint8_t)(hot?1+int(k)-int(Impact::Plasma):0),now};
    // Repeated punctures at the same location enlarge an existing opening.
    unsigned hotCount=0;
    for(unsigned i=0;i<s.count;++i){auto &old=s.marks[i];hotCount+=old.thermal!=0;
        if(bool(old.thermal)==bool(m.thermal)&&std::hypot(old.x-x,old.y-y)<std::max(2.f,old.radius*.7f)){
            old.radius=(uint8_t)std::min(15,std::max(int(old.radius),int(m.radius))+1);old.born=now;old.thermal=m.thermal;return {true,false,false,hot};
        }
    }
    if(s.count>=s.marks.size()||(hot&&hotCount>=4)){s.broken=true;return {true,true,false,hot};}
    s.marks[s.count++]=m;return {true,false,false,hot};
}
inline int openness(const State &s){return s.broken||s.detached?100:std::min(70,int(s.damage)*9);}
// Four uvec4 words hold eight marks without changing the global Vertex ABI.
// Positions use normalized 16-bit coordinates; style has radius, type, heat.
inline std::array<uint32_t,2> pack(const Mark &m,float width,float height,uint32_t now){
    if(!(width>0&&height>0)||!m.radius)return {};
    auto coord=[](float v,float size){return (uint32_t)std::lround(std::clamp(v/size,0.f,1.f)*65535.f);};
    return {coord(m.x,width)|(coord(m.y,height)<<16),uint32_t(m.radius)|(uint32_t(m.thermal)<<4)|(heat(m,now)<<8)};
}
inline unsigned shardLimit(int quality){constexpr unsigned n[]={24,48,72,96};return n[std::clamp(quality,0,3)];}
inline unsigned globalLimit(int quality){constexpr unsigned n[]={128,256,400,600};return n[std::clamp(quality,0,3)];}
}
#endif
