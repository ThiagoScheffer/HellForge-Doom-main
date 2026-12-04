#ifndef DOOM_INFERNAL_FX_H
#define DOOM_INFERNAL_FX_H
// Render-only, deterministic, bounded particle simulation. Units are game-space.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>
namespace doom_infernal_fx {
constexpr float dt=1.f/35.f;
constexpr int atlasSize=512,tileSize=128,atlasKey=100000740;
enum class Layer : uint8_t { Ignition, Core, Flame, Ember, Surface, Smoke, Steam };
struct Vec {float x=0,y=0,z=0;};
inline Vec operator+(Vec a,Vec b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
inline Vec operator-(Vec a,Vec b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
inline Vec operator*(Vec a,float b){return {a.x*b,a.y*b,a.z*b};}
inline float dot(Vec a,Vec b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline float unit(float v){return std::clamp(v,0.f,1.f);}
inline float smooth(float v){v=unit(v);return v*v*(3-2*v);}
inline float mix(float a,float b,float f){return a+(b-a)*f;}
inline uint32_t hash(uint32_t v){v^=v>>16;v*=0x7feb352du;v^=v>>15;v*=0x846ca68bu;return v^(v>>16);}
inline float random(uint32_t &s){s=hash(s+0x9e3779b9u);return float(s>>8)*(1.f/16777216.f);}
struct Quality {int core,flame,ember,smoke,capacity;};
inline Quality quality(int q){static constexpr Quality levels[]={{8,20,12,6,128},{16,40,24,12,256},{24,64,40,20,384}};return levels[std::clamp(q,0,2)];}
struct Config {int quality=1;float density=.4f,turbulence=.45f,smoke=.2f,emission=.4f;bool surface=true,steam=true;};
struct Particle {Vec pos,previous,velocity,pending;float age=0,life=1,size=1,roll=0;uint32_t seed=0;Layer layer=Layer::Flame;bool contacted=false;};
struct FirePalette {
    std::array<float,3> birth,hot,cool;
};
inline constexpr FirePalette hellfirePalette{{1.f,.95f,.78f},{1.f,.57f,.13f},{.38f,.055f,.025f}};
struct Visual {float size,alpha,emission,rotation,frame;std::array<float,3> color;bool additive;};
inline bool vapor(Layer l){return l==Layer::Smoke||l==Layer::Steam;}
inline Visual sample(const Particle &p,float age,const FirePalette &palette=hellfirePalette){
    const float a=unit(age/std::max(.001f,p.life));
    const bool smoke=vapor(p.layer),core=p.layer==Layer::Core||p.layer==Layer::Ignition,ember=p.layer==Layer::Ember;
    const float heat=1-smooth(a);std::array<float,3> color;
    if(smoke)color=p.layer==Layer::Steam?std::array<float,3>{.60f,.64f,.67f}:std::array<float,3>{.10f+.08f*heat,.085f+.065f*heat,.08f+.06f*heat};
    else {const auto &lo=a<.28f?palette.birth:palette.hot;const auto &hi=a<.28f?palette.hot:palette.cool;
        float k=a<.28f?smooth(a/.28f):smooth((a-.28f)/.72f);for(int i=0;i<3;++i)color[i]=mix(lo[i],hi[i],k);}
    const float growth=core?mix(1.f,.55f,a):ember?mix(1.f,.35f,a):mix(.58f,smoke?2.3f:1.95f,smooth(a));
    const float fade=(1-smooth((a-.55f)/.45f))*(core||ember?1.f:smooth((a+.06f)/.22f));
    const float alpha=fade*(smoke?.44f:core?.74f:ember?.8f:.72f);
    const float e=smoke?0.f:fade*heat*(core?.84f:ember?.48f:.48f);
    return {p.size*growth,alpha,e,p.roll+(smoke?.65f:1.2f)*age, float(p.seed%8)+a*5.5f,color,core||ember};
}
struct Emitter {Vec pos,dir;uint32_t seed=0;int stage=0;Quality q{};Config config{};};
struct Contact {bool hit=false;Vec point{},normal{};bool wet=false;};
struct Pool {
    std::vector<Particle> particles;
    std::vector<Emitter> emitters;
    uint32_t serial=0,seed=0x5639d321u;size_t cursor=0;int lastContacts=0,lastTraces=0;
    void reset(uint32_t level){particles.clear();emitters.clear();serial=level;seed=hash(level^0x5639d321u);cursor=0;lastContacts=lastTraces=0;}
    bool add(Layer layer,Vec pos,Vec vel,float life,float size,uint32_t &rng,int cap){
        if(int(particles.size())>=cap)return false;
        Particle p;p.pos=p.previous=pos;p.velocity=vel;p.life=life;p.size=size;p.seed=hash(rng);p.roll=random(rng)*6.2831853f;p.layer=layer;
        particles.push_back(p);return true;
    }
    void trim(int cap){if(int(particles.size())>cap)particles.resize(cap);}
    void burst(Vec pos,Vec direction,const Config &c){
        if(emitters.size()>=4)return;
        const auto q=quality(c.quality);const int reserve=std::min(q.capacity,std::max(1,int((1+q.core)*c.density)));
        while(int(particles.size())>q.capacity-reserve){
            auto it=std::find_if(particles.begin(),particles.end(),[](const auto &p){return vapor(p.layer)||p.layer==Layer::Surface;});
            if(it==particles.end())it=particles.begin();particles.erase(it);
        }
        Emitter e;e.pos=pos;e.dir=direction;e.seed=hash(seed++);e.q=quality(c.quality);e.config=c;
        emitters.push_back(e);emitStage(emitters.back(),c); // immediate ignition, other layers over next two ticks
    }
    void emitStage(Emitter &e,const Config &c){
        const auto q=e.q;const int cap=quality(c.quality).capacity;
        auto emit=[&](Layer l,int n,float speed,float duration,float size){
            const float density=l==Layer::Smoke?c.smoke:c.density;
            n=std::clamp(int(std::round(n*density)),0,96);
            for(int i=0;i<n;++i){float side=(random(e.seed)-.5f),lift=(random(e.seed)-.5f),v=speed*mix(.7f,1.25f,random(e.seed));
                Vec d=e.dir+Vec{-e.dir.y,e.dir.x,0}*(side*(l==Layer::Core?.25f:.70f))+Vec{0,0,lift*.34f};
                Vec origin=e.pos+Vec{-e.dir.y,e.dir.x,0}*(side*3.f);
                add(l,origin,d*v,duration*mix(.75f,1.25f,random(e.seed)),size*mix(.72f,1.25f,random(e.seed)),e.seed,cap);
            }
        };
        if(e.stage==0){emit(Layer::Ignition,1,35,.11f,9);emit(Layer::Core,q.core,305,.29f,5);emit(Layer::Flame,q.flame/2,255,.63f,11);emit(Layer::Ember,q.ember/2,120,.46f,1.3f);}
        else if(e.stage==1){emit(Layer::Flame,q.flame/3,225,.65f,12);emit(Layer::Ember,q.ember-q.ember/2,105,.52f,1.4f);emit(Layer::Smoke,q.smoke/2,64,1.05f,12);}
        else if(e.stage==2){emit(Layer::Flame,q.flame-q.flame/2-q.flame/3,195,.62f,13);emit(Layer::Smoke,q.smoke-q.smoke/2,48,1.1f,13);}
        ++e.stage;
    }
    template<class Trace> void tick(const Config &c,Trace trace){
        const int cap=quality(c.quality).capacity;trim(cap);
        for(auto &e:emitters)if(e.stage<3)emitStage(e,c);
        emitters.erase(std::remove_if(emitters.begin(),emitters.end(),[](const auto &e){return e.stage>=3;}),emitters.end());
        // Age all records; only trace a bounded rotating subset. Untraced records
        // stay at their last valid position (never advance through a wall).
        const size_t count=particles.size();lastContacts=lastTraces=0;
        for(auto &p:particles){p.previous=p.pos;p.age+=dt;if(p.age>=p.life)continue;
            const bool smoke=vapor(p.layer);const float t=p.age,phase=float(p.seed%1000)*.0062831853f;
            float drag=std::exp(-(smoke?2.8f:p.layer==Layer::Core?3.1f:3.7f)*dt);
            p.velocity=p.velocity*drag+Vec{std::sin(phase+p.pos.y*.035f+t*5.f)*c.turbulence*16.f,std::cos(phase+p.pos.x*.035f+t*4.f)*c.turbulence*16.f,smoke?28.f:p.layer==Layer::Ember?-38.f:16.f}*dt;
            p.pending=p.pending+p.velocity*dt;
        }
        const size_t budget=std::min(count,size_t(quality(c.quality).capacity/2));
        for(size_t j=0;j<budget;++j){auto &p=particles[(cursor+j)%count];if(p.age>=p.life)continue;
            const auto result=trace(p.pos,p.pending);p.pending={};++lastTraces;
            p.pos=result.point;
            if(result.hit){const float v=dot(p.velocity,result.normal);if(v<0)p.velocity=p.velocity-result.normal*(v*1.15f);p.velocity=p.velocity*.48f;
                if(c.surface&&!p.contacted&&(p.layer==Layer::Flame||p.layer==Layer::Core)&&lastContacts<6){
                    p.contacted=true;++lastContacts;const Vec at=p.pos;uint32_t rng=p.seed;
                    // Do not retain references across insertion; reserve below.
                    const bool steam=result.wet&&c.steam;
                    add(steam?Layer::Steam:Layer::Surface,at,{0,0,12},steam?.8f:.53f,10,rng,cap);
                    if(c.smoke>0)add(steam?Layer::Steam:Layer::Smoke,at,{0,0,18},.9f,11,rng,cap);
                }
            }
        }
        if(count)cursor=(cursor+budget)%count;
        particles.erase(std::remove_if(particles.begin(),particles.end(),[](const auto &p){return p.age>=p.life;}),particles.end());
    }
    Pool(){particles.reserve(384);emitters.reserve(4);}
};
} // namespace
#endif
