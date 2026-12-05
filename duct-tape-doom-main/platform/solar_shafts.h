#ifndef HELLFORGE_SOLAR_SHAFTS_H
#define HELLFORGE_SOLAR_SHAFTS_H
#include "baked_lighting.h"
#include <cstdint>
#include <utility>
namespace doom3d {
// A rectangular aperture swept along the incoming sunlight direction.
// The cells tile an opening; their internal boundaries are not faded.
struct SolarVolume {
    float x,y,z,ux,uy,width,height,length,strength;
    int sector,portal; // portal=-1: sky ceiling
    unsigned flags; // 1/2/4/8: outer aperture edges; 16: horizontal opening
    float endBase=0,endU=0,endV=0; // axial termination plane, in aperture coordinates
    size_t source=0;
};
constexpr float solarVolumeReach=768.f;
constexpr size_t solarVolumeBudget=4096;
// Conservative nine-ray prism. In mixed cells the shortest unblocked length
// wins. The eye integration clips again against opaque scene depth.
inline float solarVolumeLength(const BakeMap &map,int sector,SolarVolume &v,const float sun[3]) {
    const float down[3]={-sun[0],-sun[1],-sun[2]};
    const bool horizontal=(v.flags&16u)!=0;
    float length=solarVolumeReach,distances[9]={};
    BakeHit firstHit;bool planar=true;
    v.endBase=v.endU=v.endV=0.f;
    for(int iy=0;iy<3;++iy)for(int ix=0;ix<3;++ix) {
        const float u=v.width*(ix==0?.015f:ix==1?.5f:.985f);
        const float w=v.height*(iy==0?.015f:iy==1?.5f:.985f);
        const float x=v.x+v.ux*u+(horizontal?-v.uy*w:0.f)+down[0]*.125f;
        const float y=v.y+v.uy*u+(horizontal?v.ux*w:0.f)+down[1]*.125f;
        const float z=v.z+(horizontal?0.f:w)+down[2]*.125f;
        const auto &s=map.sectors[sector];
        if(z<=s.floor||z>=s.ceiling)return 0.f;
        if(!traceRay(map,sector,x,y,z,sun,INFINITY,SkyCeiling::escape))return 0.f;
        BakeHit hit;
        if(!traceRay(map,sector,x,y,z,down,solarVolumeReach,SkyCeiling::open,&hit)) {
            if(hit.kind==BakeHit::none)return 0.f;
            const float t=(hit.x-x)*down[0]+(hit.y-y)*down[1]+(hit.z-z)*down[2];
            distances[iy*3+ix]=std::clamp(t+.125f,0.f,solarVolumeReach);
            length=std::min(length,distances[iy*3+ix]);
        } else distances[iy*3+ix]=solarVolumeReach;
        if(ix==0&&iy==0)firstHit=hit;
        else if(hit.kind!=firstHit.kind||hit.sector!=firstHit.sector||hit.line!=firstHit.line||hit.part!=firstHit.part)planar=false;
        if(hit.kind==BakeHit::thing)planar=false;
    }
    // A common planar hit (floor, wall, ceiling) has a linear axial cutoff.
    // Reconstruct it from the nine existing probes instead of stair-stepping
    // every tile at its shortest ray. Mixed blockers keep the conservative min.
    if(planar&&firstHit.kind!=BakeHit::none) {
        const float du=(distances[2]-distances[0])/(.97f*v.width);
        const float dv=(distances[6]-distances[0])/(.97f*v.height);
        const float end=distances[0]-.015f*(du*v.width+dv*v.height);
        for(int iy=0;iy<3;++iy)for(int ix=0;ix<3;++ix) {
            const float u=v.width*(ix==0?.015f:ix==1?.5f:.985f),w=v.height*(iy==0?.015f:iy==1?.5f:.985f);
            if(std::abs(end+du*u+dv*w-distances[iy*3+ix])>.08f)planar=false;
        }
        if(planar) {
            v.endBase=end-.05f;v.endU=du;v.endV=dv;
            length=std::min(solarVolumeReach,v.endBase+std::max(0.f,du*v.width)+std::max(0.f,dv*v.height));
            return length>=4.f?length:0.f;
        }
    }
    v.endBase=length;
    return length>=4.f?length:0.f;
}
// Reject any opaque texel covered by this aperture cell, rather than
// rejecting the entire window. Fine grates below the cell scale remain
// conservative. This uses the same coordinates as maskBlocks().
inline bool solarOpaqueMaskCell(const BakeMask &m,float along,float width,float low,float high) {
    if(!m.pixels||m.width<=0||m.height<=0)return false;
    low=std::max(low,m.bottom);high=std::min(high,m.top);
    if(high<=low)return false;
    const float ua=m.u+m.direction*along,ub=m.u+m.direction*(along+width);
    const int first=(int)std::floor(std::min(ua,ub)),last=(int)std::floor(std::max(ua,ub));
    const int count=std::min(m.width,last-first+1);
    const int row0=std::clamp((int)std::floor(m.anchor-high),0,m.height-1);
    const int row1=std::clamp((int)std::floor(m.anchor-low),0,m.height-1);
    for(int y=row0;y<=row1;++y)for(int c=0;c<count;++c) {
        int x=(first+c)%m.width;if(x<0)x+=m.width;
        if(m.pixels[2*((size_t)y*m.width+x)+1])return true;
    }
    return false;
}
inline void solarPortalVolumes(const BakeMap &map,int lineIndex,int inside,const float sun[3],
                               float contrast,size_t budget,std::vector<SolarVolume> &out) {
    const auto &line=map.lines[lineIndex];
    const int outside=line.front==inside?line.back:line.front;
    if(outside<0||!budget)return;
    const auto &a=map.sectors[inside],&b=map.sectors[outside];
    const float low=std::max(a.floor,b.floor),high=std::min(a.ceiling,b.ceiling);
    const float width=std::hypot(line.bx-line.ax,line.by-line.ay);
    if(width<2.f||high-low<4.f)return;
    const float ux=(line.bx-line.ax)/width,uy=(line.by-line.ay)/width;
    const float face=(uy*sun[0]-ux*sun[1])*(line.front==inside?-1.f:1.f);
    if(face<=.025f)return;
    // Equal subdivisions, capped by a per-aperture share of the level budget.
    int nx=std::max(1,(int)std::ceil(width/16.f)),ny=std::max(1,(int)std::ceil((high-low)/16.f));
    while((size_t)nx*ny>budget) {if(nx>=ny&&nx>1)--nx;else if(ny>1)--ny;else break;}
    const float w=width/nx,h=(high-low)/ny;
    for(int iy=0;iy<ny;++iy)for(int ix=0;ix<nx;++ix) {
        if(solarOpaqueMaskCell(line.mask,w*ix,w,low+h*iy,low+h*(iy+1)))continue;
        SolarVolume v={line.ax+ux*w*ix,line.ay+uy*w*ix,low+h*iy,ux,uy,w,h,0.f,contrast,inside,lineIndex,
            (ix==0?1u:0u)|(ix==nx-1?2u:0u)|(iy==0?4u:0u)|(iy==ny-1?8u:0u)};
        v.length=solarVolumeLength(map,inside,v,sun);
        if(v.length>0.f)out.push_back(v);
    }
}
// A topology source survives closed doors and unlit initial geometry. The
// worker sees only its copy and the immutable relight BakeMap snapshot.
struct SolarAperture {
    int sector,portal;
    float x=0,y=0,size=0,contrast=1;
    size_t budget=1;
};
struct SolarApertureState {
    SolarAperture aperture;
    std::vector<SolarVolume> volumes;
    uint64_t revision=1;
    bool dirty=false;
};
struct SolarApertureJob {
    size_t index;
    uint64_t revision;
    SolarAperture aperture;
    std::vector<SolarVolume> volumes;
};
inline void rebuildSolarAperture(const BakeMap &map,const float sun[3],SolarApertureJob &job) {
    job.volumes.clear();const auto &a=job.aperture;
    if(a.portal>=0)solarPortalVolumes(map,a.portal,a.sector,sun,a.contrast,a.budget,job.volumes);
    else {
        SolarVolume v={a.x,a.y,map.sectors[a.sector].ceiling,1,0,a.size,a.size,0,a.contrast,a.sector,-1,16u};
        v.length=solarVolumeLength(map,a.sector,v,sun);
        if(v.length>0)job.volumes.push_back(v);
    }
    for(auto &v:job.volumes)v.source=job.index;
}
inline bool solarApertureAffected(const BakeMap &map,const SolarAperture &a,const float azimuth[2],
                                  float x0,float y0,float x1,float y1) {
    // Project both AABBs into the horizontal solar frame. Upstream occluders
    // may be arbitrarily distant; downstream blockers cannot exceed reach.
    float amin=INFINITY,amax=-INFINITY,alongMin=INFINITY;
    auto include=[&](float x,float y) {
        const float cross=-azimuth[1]*x+azimuth[0]*y;
        amin=std::min(amin,cross);amax=std::max(amax,cross);
        alongMin=std::min(alongMin,azimuth[0]*x+azimuth[1]*y);
    };
    if(a.portal>=0){const auto &l=map.lines[a.portal];include(l.ax,l.ay);include(l.bx,l.by);}
    else for(float x:{a.x,a.x+a.size})for(float y:{a.y,a.y+a.size})include(x,y);
    float bmin=INFINITY,bmax=-INFINITY,alongMax=-INFINITY;
    for(float x:{x0,x1})for(float y:{y0,y1}) {
        const float cross=-azimuth[1]*x+azimuth[0]*y;
        bmin=std::min(bmin,cross);bmax=std::max(bmax,cross);
        alongMax=std::max(alongMax,azimuth[0]*x+azimuth[1]*y);
    }
    return bmax>=amin-1.f&&bmin<=amax+1.f&&alongMax>=alongMin-solarVolumeReach-1.f;
}
inline bool applySolarAperture(SolarApertureState &state,SolarApertureJob &job) {
    if(state.revision!=job.revision)return false;
    state.volumes=std::move(job.volumes);state.dirty=false;return true;
}
}
#endif
