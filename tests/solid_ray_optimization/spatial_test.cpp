#include "map_world.h"
#include "solid_environment_ray_cache.h"
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <limits>
using namespace lab;
using Policy=MapWorld::RayPolicy;
static void check(bool pass,const char* message){if(!pass)throw std::runtime_error(message);}
static MapRegion room(int id,float x0,float x1,float floor=8,float ceiling=256){
 MapRegion r;r.sector=id;r.floor=floor;r.ceiling=ceiling;
 Vec p[]={{x0,-128,0},{x1,-128,0},{x1,128,0},{x0,128,0}};
 for(int i=0;i<4;++i)r.edges.push_back({p[i],p[(i+1)%4],i});return r;
}
static MapSource source(float floor=8,float ceiling=256){
 MapSource s;s.reset({room(0,-128,128,floor,ceiling),room(1,896,1152)});return s;
}
static bool same(Vec a,Vec b){return a.x==b.x&&a.y==b.y&&a.z==b.z;}
static void exact(MapWorld& a,MapWorld& b,Vec start,Vec direction,float range,Policy policy,MapWorld::RayWork* work=nullptr){
 Hit x{},y{};x.distance=y.distance=-1;
 const bool expected=b.ray(start,direction,range,y,Policy::Legacy);
 check(a.ray(start,direction,range,x,policy,work)==expected,"changed hit/miss");
 check(x.distance==y.distance&&same(x.point,y.point)&&same(x.normal,y.normal),"changed exact hit data");
}
static GeometryRegion box(float x,float y,float bx,float by){GeometryRegion b;b.include(x,y,bx,by);return b;}
static void journal(){
 SpatialRevision j;j.change(GeometryMutation::all());auto initial=j.revision();
 auto a=box(-16,-16,16,16),b=box(300,300,320,320);
 check(j.check(initial,a)==DependencyStatus::Current,"current token");
 j.change(b);check(j.check(initial,a)==DependencyStatus::LocalHit,"distant mutation invalidated");
 check(j.check(initial,b)==DependencyStatus::LocalInvalid,"local mutation retained");
 GeometryMutation multi;for(int i=0;i<20;++i)multi.add(box(float(1000+i*100),0,float(1001+i*100),1));
 auto gen=j.revision();j.change(multi);
 for(int i=0;i<20;++i)check(j.check(gen,box(float(1000+i*100),0,float(1001+i*100),1))==DependencyStatus::LocalInvalid,"dropped overflowed rectangle");
 check(j.check(gen,a)==DependencyStatus::LocalHit,"disjoint rectangles unexpectedly global");
 auto old=j.revision();for(int i=0;i<256;++i)j.change(b);
 check(j.check(old,a)==DependencyStatus::LocalHit,"journal exact capacity");j.change(b);
 check(j.check(old,a)==DependencyStatus::Overflow,"journal wrap accepted stale entry");
 j.change(GeometryMutation::all());check(j.check(old,a)==DependencyStatus::GlobalInvalid,"reset token survived");
 GeometryRegion invalid;invalid.ray(std::numeric_limits<float>::infinity(),0,0,0);
 check(invalid.global,"nonfinite bounds must be conservative");
}
static void environment(){
 MapWorld w;w.reset(source());doom_solid_ray::EnvironmentCache<8192> cache;
 const std::array<float,6> input={0,0,64,0,0,-64};
 bool hit=false;DependencyStatus status;unsigned evaluations=0;
 auto authoritative=[&]{Hit h{};return w.ray({0,0,64},{0,0,-1},64,h,Policy::Legacy)?h.distance/64:1.f;};
 auto query=[&]{return cache.querySpatial(w.geometryRevision(),input,[&]{++evaluations;return authoritative();},[&](uint64_t old){
  GeometryRegion r;r.ray(input[0],input[1],input[3],input[4]);return w.validateDependency(old,r);},hit,status);};
 const auto base=query();check(!hit&&evaluations==1&&base<1,"first cached ray");
 check(w.heights(1,24,256),"distant floor change");check(query()==base&&hit&&status==DependencyStatus::LocalHit&&evaluations==1,"distant door invalidated result");
 check(w.heights(0,24,256),"local floor change");check(query()==authoritative()&&!hit&&status==DependencyStatus::LocalInvalid,"local door retained old fraction");
 auto gen=w.geometryRevision();w.tile({55,55,55});check(w.geometryRevision()==gen&&query()==authoritative()&&hit,"cache residency invalidated result");
 check(w.blast({1024,0,24},12),"distant blast fixture");check(query()==authoritative()&&hit,"distant blast invalidated result");
 check(w.blast({0,0,24},12),"local blast fixture");check(query()==authoritative()&&!hit,"local blast retained result");
 auto generation=w.geometryRevision();
 std::ostringstream out(std::ios::binary);check(w.save(out),"save fixture");
 w.reset(source());check(query()==authoritative()&&!hit&&status==DependencyStatus::GlobalInvalid,"reset retained result");
 std::istringstream in(out.str(),std::ios::binary);check(w.load(in),"load fixture");
 check(query()==authoritative()&&!hit&&status==DependencyStatus::GlobalInvalid,"load retained result");
 check(w.geometryRevision()>generation,"reset/load generation recycled");
}
static void narrow(){
 MapWorld w;w.reset(source());
 // Warm a high wall tile and a floor tile in the same XY column.
 Hit h{};check(w.ray({0,0,176},{1,0,0},160,h,Policy::Cached),"high wall fixture");
 w.ray({0,0,40},{0,0,-1},64,h,Policy::Cached);
 check(w.heights(0,16,256),"floor move fixture");
 MapWorld::RayWork high{};MapWorld fresh;fresh.reset(source(16,256));
 exact(w,fresh,{0,0,176},{1,0,0},160,Policy::ReuseResident,&high);
 check(high.meshHits>0&&!high.meshBuilds&&!high.volumeMisses,"unaffected high slice lost resident mesh");
 // Exercise plane sweeps, closing/reopening and both heights moving.
 for(auto pair:std::array<std::array<float,2>,6>{{{64,256},{64,80},{80,80},{0,280},{128,320},{-32,96}}}){
  check(w.heights(0,pair[0],pair[1]),"height fixture");fresh.reset(source(pair[0],pair[1]));
  for(float z=-32;z<=320;z+=32){
   exact(w,fresh,{0,0,z},{1,0,0},160,Policy::Cached);
   exact(w,fresh,{0,0,z},{0,0,-1},120,Policy::Cached);
   exact(w,fresh,{0,0,z},{0,0,1},120,Policy::Cached);
  }
 }
}
static void bounded(){
 MapWorld w,fresh;w.reset(source());fresh.reset(source());
 w.beginRayBatch(~uint64_t(0));MapWorld::RayWork work{};
 // Many distinct cold tiles, no speed-dependent threshold in this assertion.
 for(int i=0;i<12;++i)exact(w,fresh,{0,0,float(i*64+16)},{1,0,0},32,Policy::BoundedSight,&work);
 check(work.meshBuilds==4&&work.budgetFallbacks>0,"hard sight build allowance violated");
 MapWorld::RayWork shared{};exact(w,fresh,{1024,0,32},{0,0,-1},40,Policy::Adaptive,&shared);
 check(shared.meshBuilds==0&&shared.budgetFallbacks>0,"sight/general budget not shared");
 w.beginRayBatch(0);MapWorld::RayWork zero{};exact(w,fresh,{1024,0,32},{0,0,-1},40,Policy::BoundedSight,&zero);
 check(zero.meshBuilds==0&&zero.budgetFallbacks>0,"zero time allowance constructed mesh");
 w.beginRayBatch(~uint64_t(0));MapWorld::RayWork next{};exact(w,fresh,{1024,0,32},{0,0,-1},40,Policy::BoundedSight,&next);
 check(next.meshBuilds>0&&next.meshBuilds<=4,"new batch failed to promote");
 MapWorld warmed;warmed.reset(source());auto gen=warmed.geometryRevision();
 auto built=warmed.prewarmRays({0,0,32},1);check(built==1&&warmed.geometryRevision()==gen,"loading prewarm changed geometry or exceeded count");
 MapWorld::RayWork warm{};exact(warmed,fresh,{0,0,32},{0,0,-1},32,Policy::ReuseResident,&warm);
 check(warm.meshHits>0&&!warm.meshBuilds,"near-player loading warmup not reused");
 check(warmed.rayMeshStats().bytes<=warmed.rayMeshBudget(),"prewarm memory bound");
}
int main(){try{journal();environment();narrow();bounded();std::cout<<"PASS SRQ2 spatial dependencies, mutation journal, exact cache reuse, vertical mesh invalidation, shared sight budget and loading prewarm\n";return 0;}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
