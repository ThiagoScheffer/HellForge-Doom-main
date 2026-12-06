#include "map_world.h"
#include "solid_environment_ray_cache.h"
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <chrono>
#include <limits>
using namespace lab;
using Policy=MapWorld::RayPolicy;
static void check(bool pass,const char* message){if(!pass)throw std::runtime_error(message);}
static MapRegion room(int id,float x0,float x1){
 MapRegion r;r.sector=id;r.floor=8;r.ceiling=128;
 Vec p[]={{x0,-256,0},{x1,-256,0},{x1,256,0},{x0,256,0}};
 for(int i=0;i<4;++i)r.edges.push_back({p[i],p[(i+1)%4],i});return r;
}
static MapSource source(){MapSource s;s.reset({room(0,-256,56),room(1,72,640)});return s;}
static bool same(Vec a,Vec b){return a.x==b.x&&a.y==b.y&&a.z==b.z;}
static bool compare(MapWorld& a,MapWorld& b,Vec start,Vec direction,float range,Policy policy,MapWorld::RayWork* work=nullptr){
 Hit x{},y{};x.distance=y.distance=-1;
 const bool original=a.ray(start,direction,range,x);
 check(original==b.ray(start,direction,range,y,policy,work),"adaptive changed hit/miss");
 check(x.distance==y.distance&&same(x.point,y.point)&&same(x.normal,y.normal),"adaptive changed hit data");
 return original;
}
static void sweep(MapWorld& a,MapWorld& b){
 for(int i=0;i<128;++i){
  if(i%8==0)b.beginRayBatch();
  const float y=float((i*73)%600)-300,z=float((i*37)%180)-20;
  compare(a,b,{-200,y,z},{1,float(i%7-3)*.11f,float(i%5-2)*.09f},600,Policy::Adaptive);
  compare(a,b,{280,y,z},{-1,float(i%5-2)*.13f,float(i%7-3)*.07f},600,Policy::Adaptive);
 }
}
static void generations(){
 MapWorld w;w.reset(source());auto gen=w.geometryRevision();auto revision=w.revision();
 check(gen>0,"reset must establish semantic generation");
 Hit h{};w.ray({0,0,32},{0,0,-1},40,h,Policy::Cached);
 check(w.geometryRevision()==gen&&w.revision()!=revision,"cache residency changed semantic revision or lost legacy stamps");
 w.setVolumeEvictionIndex(true,false,true);
 for(int i=0;i<2050;++i)w.tile({i+100,100,100});
 check(w.volumeCacheStats().evictions>0,"fixture did not evict volumes");
 check(w.geometryRevision()==gen,"volume eviction changed semantic revision");
 const auto before=w.rayMeshStats();
 w.ray({0,0,32},{0,0,-1},40,h,Policy::ReuseResident);
 check(w.rayMeshStats().hits>before.hits,"resident reuse lost mesh after volume eviction");
 check(!w.heights(0,8,128)&&w.geometryRevision()==gen,"height no-op invalidated generation");
 check(w.heights(0,12,128)&&w.geometryRevision()==++gen,"floor mutation missing generation");
 check(w.rayMeshStats().invalidations>before.invalidations,"moving sector did not count invalidated mesh");
 check(w.blast({64,0,64},24)&&w.geometryRevision()==++gen,"destruction missing generation");
 check(!w.blast({64,0,64},24)&&w.geometryRevision()==gen,"duplicate cut changed generation");
 const auto removed=w.crumble(4);if(!removed.empty())++gen;
 check(w.geometryRevision()==gen,"crumble generation did not match result");
 std::ostringstream save(std::ios::binary);check(w.save(save),"save failed");
 std::istringstream bad("bad");check(!w.load(bad)&&w.geometryRevision()==gen,"failed load invalidated generation");
 std::istringstream input(save.str(),std::ios::binary);check(w.load(input)&&w.geometryRevision()==++gen,"successful load missing generation");
 w.reset(source());check(w.geometryRevision()==++gen,"reset reused stale generation");
}
static void adaptive(){
 MapWorld a,b;a.reset(source());b.reset(source());
 a.setCellMask(true);b.setCellMask(true);
 auto cast=[&](int i,Policy p,MapWorld::RayWork& work){return compare(a,b,{96.f+64*i,32,40},{0,0,-1},40,p,&work);};
 b.beginRayBatch(~uint64_t(0));
 MapWorld::RayWork first{};for(int i=0;i<8;++i)check(cast(i,Policy::Adaptive,first),"fixture floor missing");
 check(first.meshBuilds==0&&first.volumeMisses==8,"first-use adaptive must stay legacy");
 MapWorld::RayWork second{};for(int i=0;i<8;++i)cast(i,Policy::Adaptive,second);
 check(second.meshBuilds==4&&second.meshMisses==4,"adaptive batch limit or promotion failed");
 MapWorld::RayWork resident{};for(int i=0;i<8;++i)cast(i,Policy::ReuseResident,resident);
 check(resident.meshHits==4&&resident.meshBuilds==0,"resident-only policy built new meshes");
 b.beginRayBatch(~uint64_t(0));MapWorld::RayWork third{};for(int i=0;i<8;++i)cast(i,Policy::Adaptive,third);
 check(third.meshBuilds==4&&third.meshHits==4,"subsequent batch did not promote remaining tiles");
 MapWorld::RayWork warm{};for(int i=0;i<8;++i)cast(i,Policy::Adaptive,warm);
 check(warm.meshHits==8&&!warm.meshBuilds&&!warm.volumeMisses,"warm general rays failed to reuse mesh");
 check(b.rayMeshStats().bytes<=b.rayMeshBudget(),"mesh budget exceeded");
 sweep(a,b);
 check(a.blast({64,0,64},24)&&b.blast({64,0,64},24),"blast fixture");sweep(a,b);
 check(a.heights(1,8,24)&&b.heights(1,8,24),"door fixture");sweep(a,b);
 check(a.heights(1,8,128)&&b.heights(1,8,128),"reopening fixture");sweep(a,b);
 std::ostringstream save(std::ios::binary);check(a.save(save),"save fixture");
 a.reset(source());b.reset(source());sweep(a,b);
 std::istringstream ia(save.str(),std::ios::binary),ib(save.str(),std::ios::binary);
 check(a.load(ia)&&b.load(ib),"load fixture");sweep(a,b);
 a.crumble(4);b.crumble(4);sweep(a,b);
}
static void environmental(){
 doom_solid_ray::EnvironmentCache<8192> cache;
 MapWorld w;w.reset(source());int calls=0;bool hit=false;
 const std::array<float,6> input={0,0,64,200,0,0};
 auto query=[&](const std::array<float,6>& key){return cache.query(w.geometryRevision(),key,[&]{
  ++calls;Vec d{key[3],key[4],key[5]};float range=length(d);Hit h{};
  return w.ray({key[0],key[1],key[2]},d,range,h,Policy::Legacy)?h.distance/range:1.f;
 },hit);};
 float blocked=query(input);check(!hit&&blocked<1&&calls==1,"first obstruction fixture");
 check(query(input)==blocked&&hit&&calls==1,"identical result not reused");
 w.tile({100,100,100});check(query(input)==blocked&&hit&&calls==1,"cache residency invalidated obstruction");
 auto shifted=input;shifted[1]=.125f;query(shifted);check(!hit&&calls==2,"different inputs reused old result");
 check(w.blast({64,0,64},24),"breach fixture");
 check(query(input)==1&&!hit,"destruction returned stale obstruction");
 check(query(input)==1&&hit,"clear result not reused");
 check(w.heights(1,8,24),"closing door fixture");check(query(input)<1&&!hit,"closing door retained stale clear result");
 check(w.heights(1,8,128),"opening door fixture");check(query(input)==1&&!hit,"opening door retained stale blocked result");
 std::ostringstream save(std::ios::binary);check(w.save(save),"save fixture");
 w.reset(source());check(query(input)<1&&!hit,"reset retained clear result");
 std::istringstream restore(save.str(),std::ios::binary);check(w.load(restore),"restore fixture");check(query(input)==1&&!hit,"restore retained blocked result");
 // Grid-aligned float keys must not alias into one slot (raw FNV low bits do).
 doom_solid_ray::EnvironmentCache<8192> grid;int hits=0;
 for(int pass=0;pass<2;++pass)for(int y=0;y<8;++y)for(int x=0;x<8;++x){
  grid.query(1,{float(x*64+32),float(y*64+32),40,0,0,-40},[]{return .8f;},hit);
  if(pass&&hit)++hits;
 }
 check(hits>=61,"aligned float keys cause excessive cache collisions");
 // Force collisions, including exact signed-zero bit identity and nonfinite rejection.
 doom_solid_ray::EnvironmentCache<1> tiny;auto negzero=input;negzero[1]=-0.f;
 auto fake=[&]{return .375f;};tiny.query(1,input,fake,hit);check(!hit,"unexpected hit");
 tiny.query(1,negzero,fake,hit);check(!hit,"signed zero key was not bit-exact");
 tiny.query(1,input,fake,hit);check(!hit,"collision caused false hit");
 auto bad=input;bad[0]=std::numeric_limits<float>::infinity();tiny.query(1,bad,fake,hit);check(!hit,"nonfinite key reused");
 tiny.query(1,input,fake,hit);check(hit,"invalid key displaced valid entry");
}
int main(){try{generations();adaptive();environmental();std::cout<<"PASS semantic revisions, bounded adaptive promotion, exact ray parity, environmental result invalidation\n";return 0;}
 catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
