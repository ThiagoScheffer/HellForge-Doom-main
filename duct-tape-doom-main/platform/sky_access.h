#ifndef HELLFORGE_SKY_ACCESS_H
#define HELLFORGE_SKY_ACCESS_H
#include "baked_lighting.h"
#include <cstdint>

namespace doom3d {
// Local moving-sector refresh is deliberately bounded. The ordinary sky
// rays retain their unbounded reach (important for tall outdoor sectors).
inline constexpr float skyRelightRadius=512.f;
inline constexpr float skyOcclusionRadius=64.f;
inline constexpr uint8_t ambientRelightBit=4;
inline uint8_t packSkyAccess(float sky,float open) {
    return uint8_t((std::lround(std::clamp(sky,0.f,1.f)*15.f)<<4)|
                   std::lround(std::clamp(open,0.f,1.f)*15.f));
}
// Supplement sparse cosine rays with a small aperture estimate. Rank at
// most four adjacent portals by projected solid angle; trace four points
// on each through the actual map. This estimates diffuse irradiance, not
// an invented lamp or a directed sunbeam. Do not add it to the hemisphere
// estimate (the two estimators overlap).
inline float apertureSkyAccess(const BakeMap &map,int sector,float x,float y,float z,const float normal[3]) {
    if(normal[2]<-.5f)return 0.f; // A ceiling cannot receive these upward rays.
    struct Portal {int line=-1;float low=0,high=0,width=0,score=0;};
    std::array<Portal,4> best{};
    const auto &own=map.sectors[sector];
    auto consider=[&](int index) {
        const auto &l=map.lines[index];
        int other=l.front==sector?l.back:l.front;
        if(other<0||other==sector)return;
        const auto &next=map.sectors[other];
        float low=std::max(own.floor,next.floor),high=std::min(own.ceiling,next.ceiling);
        float width=std::hypot(l.bx-l.ax,l.by-l.ay);
        if(high-low<=.5f||width<=.5f)return;
        float dx=(l.ax+l.bx)*.5f-x,dy=(l.ay+l.by)*.5f-y,dz=(low+high)*.5f-z;
        float distance2=dx*dx+dy*dy+dz*dz;
        if(distance2>skyRelightRadius*skyRelightRadius)return;
        float score=width*(high-low)/std::max(16.f,distance2);
        Portal candidate{index,low,high,width,score};
        for(auto &slot:best)if(candidate.line>=0&&(candidate.score>slot.score||
            (candidate.score==slot.score&&(slot.line<0||candidate.line<slot.line))))std::swap(candidate,slot);
    };
    // Reuse the existing immutable line BVH to avoid examining distant
    // portals in large sectors. Equal-score ranking is traversal-independent.
    if(map.trees.size()==map.sectors.size()&&!map.trees[sector].nodes.empty()) {
        const auto &tree=map.trees[sector];int stack[64],pending=1;stack[0]=0;
        while(pending) {
            const auto &node=tree.nodes[stack[--pending]];
            float dx=std::max({node.low[0]-x,0.f,x-node.high[0]});
            float dy=std::max({node.low[1]-y,0.f,y-node.high[1]});
            if(dx*dx+dy*dy>skyRelightRadius*skyRelightRadius)continue;
            if(node.left<0)for(int n=node.begin;n<node.end;++n)consider(own.lines[tree.order[n]]);
            else {stack[pending++]=node.right;stack[pending++]=node.left;}
        }
    } else for(int index:own.lines)consider(index);
    float access=0.f;
    constexpr float pi=3.14159265358979323846f;
    for(const auto &p:best) {
        if(p.line<0)continue;
        const auto &l=map.lines[p.line];
        float nx=(l.by-l.ay)/p.width,ny=-(l.bx-l.ax)/p.width;
        float area=p.width*(p.high-p.low);
        for(float u:{.25f,.75f})for(float v:{.25f,.75f}) {
            float d[3]={l.ax+(l.bx-l.ax)*u-x,l.ay+(l.by-l.ay)*u-y,p.low+(p.high-p.low)*v-z};
            float d2=d[0]*d[0]+d[1]*d[1]+d[2]*d[2];
            if(d2<.25f||d2>skyRelightRadius*skyRelightRadius)continue;
            float inv=1.f/std::sqrt(d2);for(float &c:d)c*=inv;
            float receive=normal[0]*d[0]+normal[1]*d[1]+normal[2]*d[2];
            float portal=std::abs(nx*d[0]+ny*d[1]);
            if(receive<=0.f||d[2]<=0.f||portal<=0.f)continue;
            // A sample on a masked aperture must not pass through its opaque texel.
            if(maskBlocks(l,u,p.low+(p.high-p.low)*v))continue;
            if(traceRay(map,sector,x,y,z,d,INFINITY,SkyCeiling::escape))
                access+=area*.25f*receive*portal/(pi*std::max(16.f,d2));
        }
    }
    // Conservative correction for the approximate solid angle of close portals.
    return std::clamp(access,0.f,.25f);
}
inline std::array<float,2> gatherSkyAccess(const BakeMap &map,bool hasSky,int sector,
    float x,float y,float z,const float normal[3],uint32_t seed) {
    const auto &s=map.sectors[sector];
    if(s.ceiling-s.floor<=2.f)return {0.f,0.f};
    // Atlas strips cover the full moving-height range; never start a ray
    // outside the snapshot's current floor/ceiling interval.
    z=std::clamp(z,s.floor+1.f,s.ceiling-1.f);
    seed=seed*2654435761u;seed^=seed>>15;
    float rotation=(seed&1023)/1024.f,sky=0.f,open=0.f;
    float reach=hasSky?INFINITY:skyOcclusionRadius;
    for(int n=0;n<12;++n) {
        float direction[3];BakeHit hit;
        cosineDirection(normal,((n&3)+.5f)/4.f,std::fmod(((n>>2)+.5f)/3.f+rotation,1.f),direction);
        if(traceRay(map,sector,x,y,z,direction,reach,SkyCeiling::escape,&hit)) {sky+=hasSky;open+=1.f;continue;}
        if(hit.kind==BakeHit::none) {open+=1.f;continue;}
        float dx=hit.x-x,dy=hit.y-y,dz=hit.z-z;
        open+=std::min(1.f,std::sqrt(dx*dx+dy*dy+dz*dz)/skyOcclusionRadius);
    }
    sky/=12.f;
    if(hasSky&&!s.sky&&sky<.25f)
        sky=std::max(sky,apertureSkyAccess(map,sector,x,y,z,normal));
    if(std::abs(normal[2])<=.5f)sky*=2.f;
    return {std::clamp(sky,0.f,1.f),open/12.f};
}

// Wall-only sky quadrature. A vertical receiver has a symmetric cosine
// hemisphere; only its upper half is needed for diffuse sky. Sampling that
// half directly includes the previous 2x vertical compensation. A fixed
// stratified pattern in the wall's tangent frame is independent of atlas
// packing, strip index, sample position and worker order. Coplanar walls
// with matching normals therefore use matching directions.
using WallSkyDirections=std::array<std::array<float,3>,12>;
inline WallSkyDirections wallSkyDirections(const float normal[3]) {
    WallSkyDirections directions{};
    constexpr int rays=12;
    for(int n=0;n<rays;++n) {
        // Coprime permutation stratifies both dimensions without a
        // sample-local rotation or a direction exactly on the horizon.
        cosineDirection(normal,(n+.5f)/rays,((n*5%rays)+.5f)/(2.f*rays),directions[n].data());
    }
    return directions;
}
inline std::array<float,2> gatherWallSkyAccess(const BakeMap &map,bool hasSky,int sector,
    float x,float y,float z,const float normal[3],uint32_t legacySeed,const WallSkyDirections &directions) {
    const auto &s=map.sectors[sector];
    if(s.ceiling-s.floor<=2.f)return {0.f,0.f};
    z=std::clamp(z,s.floor+1.f,s.ceiling-1.f);
    // Keep the original per-cell AO distribution. Openness saturates at
    // 64 units, so tracing farther cannot affect its value. This also
    // avoids repeating the old aperture search for a discarded sky value.
    const float open=gatherSkyAccess(map,false,sector,x,y,z,normal,legacySeed)[1];
    if(!hasSky)return {0.f,open};
    float sky=0.f;
    for(const auto &direction:directions)
        sky+=traceRay(map,sector,x,y,z,direction.data(),INFINITY,SkyCeiling::escape);
    sky/=directions.size();
    // Same bounded narrow-aperture fallback and overlap policy, in the
    // compensated vertical domain. Do not add overlapping estimates.
    if(!s.sky&&sky<.5f)
        sky=std::max(sky,2.f*apertureSkyAccess(map,sector,x,y,z,normal));
    return {std::clamp(sky,0.f,1.f),open};
}

}
#endif
