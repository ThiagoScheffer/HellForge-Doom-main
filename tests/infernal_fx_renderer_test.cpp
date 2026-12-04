// Execute the actual renderer adapter against real scene3d/native data layouts
// with isolated geometry, upload and lighting services (no SDL or IWAD required).
#include "../platform/scene3d.h"
#include "../platform/infernal_fx_atlas.h"
#include "../platform/infernal_microfire.h"
#include <cassert>
#include <cstdio>
extern "C" {
#include "p_local.h"
#include "p_ammunition.h"
#include "r_main.h"
#include "r_state.h"
#include "doomdata.h"
#include "p_solid.h"
}
static sector_t rooms[2];static subsector_t leaves[2];static line_t edge;static vertex_t verts[2];static line_t *roomlines[]={&edge};
static bool solid=false,wet=false,enabled=true,manf=true;
extern "C" {
sector_t *sectors=rooms;int numsectors=2;int leveltime=0;unsigned r_levelserial=1;int p_hellfire_visuals=1;
subsector_t *R_PointInSubsector(fixed_t x,fixed_t){return &leaves[x>=32*FRACUNIT];}
int SV_Active(){return solid;}
float SV_Trace(float x,float y,float z,float dx,float dy,float dz,float *p,int *owner){if(dx>0&&x<32&&x+dx>32){float t=(32-x)/dx;p[0]=32;p[1]=y+dy*t;p[2]=z+dz*t;p[3]=-1;p[4]=p[5]=0;*owner=0;return t;}return 1;}
int P_HellfireEnabled(){return enabled;}
fixed_t P_HellfireShotSlope(){return 0;}
int P_HellfireVisualTraces(const mobj_t*,hf_visual_trace_t *out,int cap){
    for(int i=0;i<std::min(cap,5);++i)out[i]={0,0,24*FRACUNIT,28*FRACUNIT,(i-2)*2*FRACUNIT,24*FRACUNIT,1};
    return std::min(cap,5);
}
int W_CheckNumForName(char*){return manf?123:-1;}
fixed_t P_HellfireShotZ(const mobj_t*){return 24*FRACUNIT;}
}
namespace doom3d {
Settings settings;float renderFraction=.5f;
std::unordered_map<int,Image> images;
std::map<int,std::vector<Vertex>> effectBatches,effectAddBatches;
std::vector<Vertex> heatVertices;
struct SectorMist { bool liquid=false; };
std::vector<SectorMist> sectorMist(2);
float outdoorRainExposureAt(int,float,float){return wet?1.f:0.f;}
int uploads=0,lights=0;
Image &lumpImage(int,bool){static Image im;im.width=16;im.height=16;return im;}
Image upload(int w,int h,const byte *pixels,int=0,int=0,const byte * =nullptr,const byte * =nullptr,const byte * =nullptr,bool=false,bool=true);
// Match the real upload signature; use a CPU-only Image for this fixture.
Image upload(int w,int h,const byte *pixels,int,int,const byte*,const byte*,const byte*,bool,bool){Image im;im.width=w;im.height=h;im.pixels.assign(pixels,pixels+w*h*2);++uploads;return im;}
void quad(std::vector<Vertex> &out,Vertex a,Vertex b,Vertex c,Vertex d){out.insert(out.end(),{a,b,c,a,c,d});}
void appendLight(float,float,float,float,float,const std::array<float,3>&,const mobj_t*,float,bool,float=0,const std::array<float,4>& ={}){++lights;}
#include "../platform/scene3d/infernal_fx.inc"
}
int main(){using namespace doom3d;using namespace doom_infernal_fx;
    assert(settings.infernalStyle==2&&settings.infernalDensity==40&&settings.infernalTurbulence==45&&settings.infernalSmoke==20&&settings.infernalEmission==40);
    for(int i=0;i<2;++i){rooms[i].floorheight=0;rooms[i].ceilingheight=64*FRACUNIT;rooms[i].linecount=1;rooms[i].lines=roomlines;leaves[i].sector=&rooms[i];}
    verts[0].x=verts[1].x=32*FRACUNIT;verts[0].y=-64*FRACUNIT;verts[1].y=64*FRACUNIT;edge.v1=&verts[0];edge.v2=&verts[1];edge.dy=128*FRACUNIT;edge.frontsector=&rooms[0];edge.backsector=&rooms[1];
    auto r=traceInfernal({20,0,24},{20,0,0});assert(!r.hit&&r.point.x==40);
    edge.flags=ML_BLOCKING;r=traceInfernal({20,0,24},{20,0,0});assert(r.hit&&r.point.x<32&&r.normal.x<0);
    edge.flags=0;rooms[1].floorheight=40*FRACUNIT;r=traceInfernal({20,0,24},{20,0,0});assert(r.hit&&r.point.x<32);rooms[1].floorheight=0;
    r=traceInfernal({5,0,2},{0,0,-8});assert(r.hit&&r.normal.z==1&&r.point.z>0);
    r=traceInfernal({5,0,60},{0,0,8});assert(r.hit&&r.normal.z==-1&&r.point.z<64);
    wet=true;solid=true;r=traceInfernal({20,0,24},{20,0,0});assert(r.hit&&r.wet&&r.point.x<32);wet=false;solid=false;
    edge.flags=ML_BLOCKING;settings.infernalQuality=1;settings.infernalSmoke=100;settings.infernalFX=1;settings.infernalStyle=3;settings.emissive=1;
    mobj_t source{};player_t player{};source.player=&player;source.height=56*FRACUNIT;source.x=0;source.y=0;source.angle=0;
    dischargeInfernalFX(&source);assert(!infernalPool.particles.empty()&&microfirePool.items.size()==5);
    for(int i=0;i<6;++i){++leveltime;tickInfernalFX();size_t n=infernalPool.particles.size();tickInfernalFX();assert(n==infernalPool.particles.size());}
    Uniforms cam{};cam.eye[2]=24;cam.forward[0]=1;cam.right[1]=1;cam.up[2]=1;
    drawInfernalFX(cam);assert(uploads==1&&images.count(-1-atlasKey));
    assert(!effectBatches[atlasKey].empty()&&!effectAddBatches[atlasKey].empty()&&!infernalEmissionVertices.empty());
    for(auto &v:infernalEmissionVertices){assert(v.mode==MODE_INFERNAL_FX&&v.statics<=65535&&v.u>=2&&v.u<=510&&v.v>=2&&v.v<=510&&std::isfinite(v.x));}
    collectInfernalFXLights(cam);assert(lights<=2);buildInfernalFXHeat(cam);assert(heatVertices.size()<=4*8*3);
    settings.infernalEmission=0;drawInfernalFX(cam);assert(infernalEmissionVertices.empty()&&uploads==1);
    ++r_levelserial;tickInfernalFX();assert(infernalPool.particles.empty()&&microfirePool.items.empty());
    settings.infernalStyle=2;settings.infernalEmission=75;dischargeInfernalFX(&source);
    assert(infernalPool.particles.empty()&&microfirePool.items.size()==5);
    effectAddBatches.clear();drawInfernalFX(cam);assert(!effectAddBatches[123].empty()&&!infernalEmissionVertices.empty());
    manf=false;effectAddBatches.clear();drawInfernalFX(cam);assert(effectAddBatches.count(123)==0&&!effectAddBatches[atlasKey].empty());
    settings.infernalStyle=1;++leveltime;tickInfernalFX();assert(microfirePool.items.empty());
    dischargeInfernalFX(&source);settings.infernalFX=0;++leveltime;tickInfernalFX();assert(infernalPool.particles.empty()&&infernalPool.emitters.empty());
    puts("PASS: real renderer adapter, sector portals and blocking, floor/ceiling and SOLID contacts, staged tick idempotence, atlas cache, alpha/additive/emission batches, bounded lights/heat, map reset and Classic fallback");
}
