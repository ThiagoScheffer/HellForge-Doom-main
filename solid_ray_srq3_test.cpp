// Focused SRQ3 regression: exact lazy rays, residency, mutation and topology.
#include "map_world.h"
#include <cmath>
#include <cstring>
#include <iostream>
#include <initializer_list>
#include <random>
#include <sstream>
#include <stdexcept>
using namespace lab;
static void check(bool value,const char* msg){if(!value)throw std::runtime_error(msg);}
static bool same(float a,float b){return std::memcmp(&a,&b,sizeof(float))==0;}
static bool same(Vec a,Vec b){return same(a.x,b.x)&&same(a.y,b.y)&&same(a.z,b.z);}
static void loop(MapRegion& r,std::initializer_list<Vec> points){
 std::vector<Vec> p(points);for(size_t i=0;i<p.size();++i)r.edges.push_back({p[i],p[(i+1)%p.size()],int(i)});
}
static MapRegion room(int id,float lo,float hi){MapRegion r;r.sector=id;r.floor=0;r.ceiling=128;loop(r,{{lo,-128,0},{hi,-128,0},{hi,128,0},{lo,128,0}});return r;}
static MapSource source(){MapSource s;auto door=room(2,56,72);door.ceiling=0;door.movingCeiling=true;s.reset({room(0,-256,56),room(1,72,320),door});return s;}
static size_t tested=0;
static void equalHit(bool a,const Hit& ah,bool b,const Hit& bh){
 ++tested;check(a==b,"Ray hit/miss changed");if(a)check(same(ah.distance,bh.distance)&&same(ah.point,bh.point)&&same(ah.normal,bh.normal),"Ray hit bits changed");
}
static void compareField(const Volume& v,const RayMesh& f,Vec start,Vec dir,float range){Hit a{},b{};const bool x=v.ray(start,dir,range,a),y=f.ray(start,dir,range,b);equalHit(x,a,y,b);}
static bool compareWorld(MapWorld& legacy,MapWorld& lazy,Vec start,Vec dir,float range){
 Hit a{},b{};const bool x=legacy.ray(start,dir,range,a,MapWorld::RayPolicy::Legacy),y=lazy.ray(start,dir,range,b,MapWorld::RayPolicy::BoundedSight);equalHit(x,a,y,b);return x;
}
static void sweep(MapWorld& legacy,MapWorld& lazy){
 lazy.beginRayBatch(0);
 for(int i=0;i<250;++i){float y=float(i*73%320)-160,z=float(i*37%180)-20;
  compareWorld(legacy,lazy,{-200,y,z},{1,float(i%7-3)*.11f,float(i%5-2)*.09f},600);
  compareWorld(legacy,lazy,{280,y,z},{-1,float(i%5-2)*.13f,float(i%7-3)*.07f},600);
 }
 for(float z:{-.001f,0.f,.001f,64.f,127.999f,128.f,128.001f})compareWorld(legacy,lazy,{0,0,z},{1,0,0},300);
}
int main(){try{
 // Mixed cells, near-zero samples, arbitrary slopes, corners, boundaries,
 // large coordinates and long incoming rays; compare original triangle bits.
 std::mt19937 rng(413);std::uniform_real_distribution<float> coord(-20,84),dir(-1,1);
 for(Vec origin:{Vec{-64,-64,-64},Vec{14016,-12032,-2048},Vec{32000,-32000,0}})for(int kind=0;kind<2;++kind){
  Volume v;v.create(17,17,17,4,origin);
  for(int z=0;z<17;++z)for(int y=0;y<17;++y)for(int x=0;x<17;++x){size_t i=v.index(x,y,z);
   v.base[i]=v.density[i]=kind==0?std::sin(float(i)*1.73f)*7:float(x)+float(y)*.31f-float(z)*.73f-4.001f;
  }
  v.rebuild();RayMesh f;check(f.buildField(v),"Lazy field build failed");
  for(int i=0;i<500;++i){Vec start=origin+Vec{coord(rng),coord(rng),coord(rng)},d{dir(rng),dir(rng),dir(rng)};compareField(v,f,start,d,160);}
  for(float at:{0.f,.001f,4.f,31.999f,32.f,63.999f,64.f})for(Vec d:{Vec{1,0,0},Vec{1,1,0},Vec{1,1,1},Vec{0,0,1},Vec{1,1e-7f,0}}){
   compareField(v,f,origin+Vec{-10,at,at},d,160);compareField(v,f,origin+Vec{at,at,-10},d,160);
  }
  for(int i=0;i<60;++i){Vec d=normalized(Vec{dir(rng),dir(rng),dir(rng)}),p=origin+Vec{32,32,32};compareField(v,f,p-d*30000,d,30100);}
 }
 // Verify accelerated narrow-band XY samples against point sampling across
 // concavity, fractional edges, islands, holes and moving vertical intervals.
 MapRegion r;r.sector=3;r.floor=-12.5f;r.ceiling=80.25f;
 loop(r,{{-83.25f,-67,0},{96, -61,0},{88,16,0},{-7,11.5f,0},{-4,102,0},{-76,91,0}});
 loop(r,{{-55,-48,0},{-24,-44,0},{-21,-18,0},{-51,-19,0}});
 loop(r,{{180,12,0},{220,15,0},{209,56,0},{177,46,0}});
 MapSource s;s.reset({r});
 for(float h:{-12.5f,12.f,80.25f}){s.heights(3,h,80.25f);for(int tx=-2;tx<=4;++tx)for(int ty=-2;ty<=2;++ty)for(int tz=-1;tz<=1;++tz){
  auto v=s.tile(tx,ty,tz,false);for(int z=0;z<17;++z)for(int y=0;y<17;++y)for(int x=0;x<17;++x)
   check(same(v.density[v.index(x,y,z)],s.sample(v.point(x,y,z))),"XY grid changed density bits");
  auto ray=s.rayTile(tx,ty,tz,true,false);bool air=false,solid=false;for(float d:v.density){air|=d<0;solid|=d>=0;}
  if(ray.density.empty())check(!air||!solid,"Uniform proof discarded mixed geometry");else check(ray.density==v.density,"Ray-only density changed");
 }}
 // A full collision cache must remain untouched by ray-only cold/empty work.
 MapWorld empty;MapSource none;empty.reset(none);empty.setVolumeEvictionIndex(true,false,true);
 for(int i=0;i<2048;++i)empty.tile({i,1,0});
 const auto revision=empty.revision();const auto stats=empty.volumeCacheStats();empty.beginRayBatch(0);
 for(int i=0;i<6000;++i){Hit hit{};check(!empty.ray({float(i)*64+32,160,32},{1,0,0},1,hit,MapWorld::RayPolicy::BoundedSight),"Empty ray hit");}
 check(empty.tiles().size()==2048&&empty.revision()==revision&&empty.volumeCacheStats().evictions==stats.evictions&&empty.volumeCacheStats().requests==stats.requests,"Ray-only work polluted collision residency/revisions");
 auto rayStats=empty.rayMeshStats();check(rayStats.tiles==6000,"Empty ray tiles were not retained");
 for(int i=0;i<6000;++i){Hit h{};empty.ray({float(i)*64+32,160,32},{1,0,0},1,h,MapWorld::RayPolicy::BoundedSight);}
 check(empty.rayMeshStats().misses==rayStats.misses,"Warm fallback rebuilt geometry");
 // Force fallback every time; verify warm reuse and each mutation boundary.
 MapWorld legacy,lazy;legacy.reset(source());lazy.reset(source());lazy.setVolumeEvictionIndex(true,false,true);lazy.setCellMask(true);lazy.setCutReconstruction(true);
 sweep(legacy,lazy);auto warm=lazy.rayMeshStats();sweep(legacy,lazy);check(lazy.rayMeshStats().misses==warm.misses,"Repeated mixed rays rebuilt fields");
 check(lazy.tiles().empty(),"Pristine sight populated collision cache");
 check(legacy.heights(2,0,128)&&lazy.heights(2,0,128),"Door opening fixture");sweep(legacy,lazy);
 check(!compareWorld(legacy,lazy,{0,0,64},{1,0,0},200),"Opened door remained blocked");
 check(legacy.heights(2,0,0)&&lazy.heights(2,0,0),"Door closing fixture");sweep(legacy,lazy);
 check(compareWorld(legacy,lazy,{0,0,64},{1,0,0},200),"Closed door remained open");
 // A moving door is intentionally protected by the original cut rules.
 // Use a stationary wall for the breach fixture.
 MapSource walls;walls.reset({room(0,-256,56),room(1,72,320)});legacy.reset(walls);lazy.reset(walls);sweep(legacy,lazy);
 check(legacy.blast({64,0,64},32)&&lazy.blast({64,0,64},32),"Cut fixture");sweep(legacy,lazy);
 check(!compareWorld(legacy,lazy,{0,0,64},{1,0,0},200),"Breach remained blocked");
 legacy.crumble(4);lazy.crumble(4);sweep(legacy,lazy);
 std::ostringstream save(std::ios::binary);check(legacy.save(save),"Save failed");legacy.reset(walls);lazy.reset(walls);sweep(legacy,lazy);
 std::istringstream a(save.str(),std::ios::binary),b(save.str(),std::ios::binary);check(legacy.load(a)&&lazy.load(b),"Load failed");sweep(legacy,lazy);
 std::cout<<"PASS SRQ3: "<<tested<<" exact ray comparisons, XY density, uniform proof, independent residency, warm reuse, moving door, damage, crumble, reset and load\n";
 return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<" after "<<tested<<" comparisons\n";return 1;}}
