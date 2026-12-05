#ifndef HELLFORGE_LENS_FLARE_H
#define HELLFORGE_LENS_FLARE_H
// Optical source selection only; no changes to world irradiance or bake records.
#include "material_light_policy.h"
#include <array>
#include <algorithm>
#include <cmath>
#include <vector>
namespace doom_lens {
constexpr int slots=13; // one Sun, twelve candidates, at most five visible fixtures
using Key=std::array<int,6>;
struct Source { Key key{}; std::array<float,3> position{}; float weight=0, output=0; bool sprite=false; float probeRadius=2.5f; };
struct Projected { float x=0,y=0,depth=0,score=0,gain=0,stepX=0,stepY=0; Key key{}; bool sprite=false; };
inline float eligibility(doom_material_light::Kind k,float coverage) {
    using K=doom_material_light::Kind;
    switch(k) {
    case K::Fixture: return .85f;
    case K::Diffuser: return coverage<=.65f?.65f:.20f;
    case K::ArtworkDiffuser: case K::ArtworkLowerDiffuser: return .60f;
    case K::Signal: return .45f;
    case K::SecurityStrip: return .25f;
    case K::Custom: return coverage>0.f&&coverage<=.65f?.55f:0.f;
    default: return 0.f;
    }
}
// Prefer a real luminous texel, not a centroid in a dark gap between lights.
struct Anchor {float u=0,v=0,weight=0;};
inline Anchor luminousAnchor(const std::vector<uint8_t>& mask,int w,int h) {
    if(w<=0||h<=0||mask.size()!=size_t(w)*h)return {};
    double sum=0,sx=0,sy=0;unsigned peak=0;
    for(int y=0;y<h;++y)for(int x=0;x<w;++x){unsigned m=mask[size_t(y)*w+x];peak=std::max(peak,m);sum+=m;sx+=(x+.5)*m;sy+=(y+.5)*m;}
    if(!peak||sum<=0)return {};
    double best=1e100;Anchor a{};
    for(int y=0;y<h;++y)for(int x=0;x<w;++x){unsigned m=mask[size_t(y)*w+x];if(m*2<peak)continue;
        double dx=x+.5-sx/sum,dy=y+.5-sy/sum,d=dx*dx+dy*dy;
        if(d<best){best=d;a={x+.5f,y+.5f,m/255.f};}}
    return a;
}
inline float dot(const std::array<float,3>& a,const float* b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
inline bool project(const std::array<float,3>& d,const float* right,const float* forward,const float* up,const float* projection,Projected& p) {
    p.depth=dot(d,forward);
    if(!std::isfinite(p.depth)||p.depth<=.0001f)return false;
    p.x=.5f+.5f*dot(d,right)*projection[0]/p.depth;
    p.y=.5f-.5f*dot(d,up)*projection[1]/p.depth;
    return std::isfinite(p.x)&&std::isfinite(p.y)&&p.x>=0&&p.x<=1&&p.y>=0&&p.y<=1;
}
inline float edgeFade(float x,float y){return std::clamp(std::min({x,y,1-x,1-y})*12.f,0.f,1.f);}
// Small bounded sorted set. Hysteresis changes ranking only, not light output.
inline bool better(const Projected& a,const Projected& b){return a.score==b.score?a.key<b.key:a.score>b.score;}
inline void insert(std::vector<Projected>& best,const Projected& p,int cap) {
    if(cap<=0||!(p.score>0.f))return;
    for(auto& e:best)if(e.key==p.key){if(better(p,e))e=p;std::sort(best.begin(),best.end(),better);return;}
    if((int)best.size()==cap&&!better(p,best.back()))return;
    auto at=std::lower_bound(best.begin(),best.end(),p,better);best.insert(at,p);
    if((int)best.size()>cap)best.pop_back();
}
}
#endif
