#include "solar_shafts.h"
#ifndef HF_TEST_STAGE
#define HF_TEST_STAGE 3
#endif
#if HF_TEST_STAGE >= 2
#include "solar_bounce_sampling.h"
#endif
#include "celestial_bounce.h"
#include <cassert>
#include <chrono>
#include <iostream>
using namespace doom3d;
static BakeMap room() {
    BakeMap m;
    m.sectors={{0,128,false,{}},{32,96,true,{}}};
    auto line=[&](float ax,float ay,float bx,float by,int f,int b) {
        int n=int(m.lines.size());m.lines.push_back({ax,ay,bx,by,f,b,{}});
        if(f>=0)m.sectors[f].lines.push_back(n);
        if(b>=0)m.sectors[b].lines.push_back(n);
    };
    line(128,64,128,-64,0,1);
    line(128,-64,0,-64,0,-1);line(0,-64,0,64,0,-1);line(0,64,128,64,0,-1);
    line(128,64,256,64,1,-1);line(256,64,256,-64,1,-1);line(256,-64,128,-64,1,-1);
    buildBakeLineTrees(m);return m;
}
static float variance(const std::vector<float>&v,int nx,int ny) {
    float sum=0;int n=0;for(int y=0;y<ny;++y)for(int x=0;x<nx;++x) {
        int i=y*nx+x;if(x+1<nx){sum+=std::abs(v[i]-v[i+1]);++n;}if(y+1<ny){sum+=std::abs(v[i]-v[i+nx]);++n;}
    }return sum/n;
}
int main(){
    auto m=room();float sun[]={.8f,0,.6f};std::vector<SolarVolume> v;
    solarPortalVolumes(m,0,0,sun,1.f,32,v);assert(!v.empty()&&v.size()<=32);
    bool hasPlane=false;
    for(const auto &b:v){hasPlane|=std::abs(b.endU)+std::abs(b.endV)>.01f;assert(b.portal==0&&b.sector==0&&b.length>=4&&b.length<=solarVolumeReach);assert(b.width>0&&b.height>0);}
    assert(hasPlane);
    std::cout<<"Open window: "<<v.size()<<" valid volumes / 32-cell budget\n";
    auto repeat=v;v.clear();solarPortalVolumes(m,0,0,sun,1,32,v);assert(v.size()==repeat.size());for(size_t i=0;i<v.size();++i)assert(v[i].length==repeat[i].length);
    m.sectors[1].ceiling=32;v.clear();solarPortalVolumes(m,0,0,sun,1,32,v);assert(v.empty());
    m.sectors[1].ceiling=96;unsigned char opaque[]={0,255};m.lines[0].mask={opaque,1,1,0,1,96,32,96};solarPortalVolumes(m,0,0,sun,1,32,v);assert(v.empty());m.lines[0].mask={};
    std::vector<unsigned char> partial(128*64*2,0);
    for(int row=0;row<64;++row)for(int col=0;col<32;++col)partial[2*(row*128+col)+1]=255;
    m.lines[0].mask={partial.data(),128,64,0,1,96,32,96};
    solarPortalVolumes(m,0,0,sun,1,32,v);assert(!v.empty()&&v.size()<repeat.size());
    v.clear();m.lines[0].mask={};
    float reversed[]={-.8f,0,.6f};solarPortalVolumes(m,0,0,reversed,1,32,v);assert(v.empty());
    solarPortalVolumes(m,0,0,sun,1,1,v);assert(v.size()<=1);
    // Horizontal sky opening inside a sky sector: downward beam from ceiling.
    m.sectors[0].sky=true;SolarVolume hole={48,-8,128,1,0,16,16,0,1,0,-1,16};
    assert(solarVolumeLength(m,0,hole,sun)>4);m.sectors[0].sky=false;assert(solarVolumeLength(m,0,hole,sun)==0);
    // Adjacent aperture cells: no fade flags on internal edge.
    bool interior=false;for(const auto &b:repeat)if(!(b.flags&1u)&&!(b.flags&2u))interior=true;assert(interior);
    #if HF_TEST_STAGE >= 3
    // Moving sector job: closed -> open -> closed; stale completion ignored.
    SolarApertureState state={{0,0,0,0,0,1,32},{},1,true};
    SolarApertureJob j={0,1,state.aperture,{}};m.sectors[1].ceiling=32;rebuildSolarAperture(m,sun,j);assert(j.volumes.empty());assert(applySolarAperture(state,j));
    ++state.revision;state.dirty=true;m.sectors[1].ceiling=96;SolarApertureJob open={0,state.revision,state.aperture,{}};rebuildSolarAperture(m,sun,open);assert(!open.volumes.empty());
    ++state.revision;assert(!applySolarAperture(state,open)&&state.dirty);SolarApertureJob fresh={0,state.revision,state.aperture,{}};rebuildSolarAperture(m,sun,fresh);assert(applySolarAperture(state,fresh)&&!state.dirty);assert(state.volumes.size()==repeat.size());
    float az[]={1,0};assert(solarApertureAffected(m,state.aperture,az,10,-10,20,10));assert(solarApertureAffected(m,state.aperture,az,10000,-10,10010,10));assert(!solarApertureAffected(m,state.aperture,az,10,500,20,510));assert(!solarApertureAffected(m,state.aperture,az,-1000,-10,-900,10));
    std::cout<<"Dirty region and stale revision: PASS\n";
    #endif
    std::cout<<"Closed/opaque/partial/reversed portal, ceiling aperture, budget and deterministic generation: PASS\n";
    #if HF_TEST_STAGE >= 2
    // Ceiling looking at a finite sunlit floor patch, actual native ray tracer.
    const float normal[]={0,0,-1};auto dirs=solarBounceDirections(normal);auto dirs2=solarBounceDirections(normal);assert(dirs==dirs2);
    for(auto &d:dirs){assert(std::abs(d[0]*d[0]+d[1]*d[1]+d[2]*d[2]-1)<1e-5);assert(d[2]<0);}
    std::vector<float> old,newer;constexpr int nx=32,ny=30;
    auto sample=[&](int ix,int iy,bool coherent){float x=3.f+ix*3.8f,y=-58.f+iy*4.f;float total=0;uint32_t seed=(iy*nx+ix)*7919u;seed*=2654435761u;seed^=seed>>15;float rotation=(seed&1023)/1024.f;
        for(int n=0;n<16;++n){float d[3];if(coherent)std::copy(dirs[n].begin(),dirs[n].end(),d);else cosineDirection(normal,((n&3)+.5f)/4.f,std::fmod(((n>>2)+.5f)/4.f+rotation,1.f),d);
            BakeHit hit;if(!traceRay(m,0,x,y,127.f,d,512,SkyCeiling::escape,&hit)&&hit.kind==BakeHit::floor&&hit.sector==0&&hit.x>40&&hit.x<100&&std::abs(hit.y)<45)total+=1.f/16;}
        return total;};
    for(int y=0;y<ny;++y)for(int x=0;x<nx;++x){old.push_back(sample(x,y,false));newer.push_back(sample(x,y,true));}
    std::cout<<"Bounce neighbor difference original="<<variance(old,nx,ny)<<" coherent="<<variance(newer,nx,ny)<<"\n";
    assert(variance(newer,nx,ny)<=variance(old,nx,ny));
    float oldError=0,newError=0,oldMean=0,newMean=0,referenceMean=0;
    for(int iy=0;iy<ny;++iy)for(int ix=0;ix<nx;++ix) {
        float x=3.f+ix*3.8f,y=-58.f+iy*4.f,reference=0;
        for(int n=0;n<4096;++n){float d[3];cosineDirection(normal,((n&63)+.5f)/64.f,((n>>6)+.5f)/64.f,d);BakeHit hit;
            if(!traceRay(m,0,x,y,127.f,d,512,SkyCeiling::escape,&hit)&&hit.kind==BakeHit::floor&&hit.sector==0&&hit.x>40&&hit.x<100&&std::abs(hit.y)<45)reference+=1.f/4096;}
        int index=iy*nx+ix;oldError+=std::abs(old[index]-reference);newError+=std::abs(newer[index]-reference);oldMean+=old[index];newMean+=newer[index];referenceMean+=reference;
    }
    std::cout<<"Bounce dense reference (4096 rays/sample): mean absolute error original="<<oldError/(nx*ny)<<" coherent="<<newError/(nx*ny)<<"; mean original="<<oldMean/(nx*ny)<<" coherent="<<newMean/(nx*ny)<<" reference="<<referenceMean/(nx*ny)<<"\n";

    std::array<float,3> muted={.55f,.45f,.40f};auto color=solarBounceColor(muted);assert(color[0]>muted[0]&&color[2]<muted[2]);
    assert(solarBounceAnchor(1.5f,4,5,3,2)==2.f);
    for(int tint=0;tint<=8;++tint)for(int i=0;i<=100;++i){float p=packSolarBounceControls(tint*.5f,float(i),true,0);assert(std::fmod(p,8)==tint*.5f);assert(solarBounceControlGain(p)>=0);}
    assert(solarBounceControlGain(packSolarBounceControls(3,60,true,0))==1.25f);assert(solarBounceControlGain(packSolarBounceControls(3,0,false,0))==1.f);assert(solarBounceControlGain(packSolarBounceControls(3,0,true,1))==1.f);
    std::cout<<"Solar bounce deterministic directions, reduced fixture variation, color and control packing: PASS\n";
    #endif
}
