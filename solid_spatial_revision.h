#pragma once
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstddef>
namespace lab {
// Conservative XY dependencies: ignore Z, deliberately covering every slice.
// A ray reads full DDA tiles, not only the mathematical line segment. The
// collar includes a tile, narrow-band sampling, and numerical boundary slack.
struct GeometryRegion {
 float x0=0,y0=0,x1=0,y1=0;
 bool empty=true,global=false;
 void include(float ax,float ay,float bx,float by,float collar=0){
  if(global)return;
  for(float v:{ax,ay,bx,by,collar})if(!std::isfinite(v)||std::abs(v)>1048576.f){global=true;empty=false;return;}
  float l=std::min(ax,bx)-collar,r=std::max(ax,bx)+collar;
  float b=std::min(ay,by)-collar,t=std::max(ay,by)+collar;
  if(empty){x0=l;x1=r;y0=b;y1=t;empty=false;}
  else{x0=std::min(x0,l);x1=std::max(x1,r);y0=std::min(y0,b);y1=std::max(y1,t);}
 }
 void ray(float x,float y,float dx,float dy){include(x,y,x+dx,y+dy,80.f);}
 void merge(const GeometryRegion& r){if(r.global){*this=all();return;}if(!r.empty)include(r.x0,r.y0,r.x1,r.y1);}
 bool intersects(const GeometryRegion& b)const{
  if(global||b.global)return true;
  return !empty&&!b.empty&&x0<=b.x1&&x1>=b.x0&&y0<=b.y1&&y1>=b.y0;
 }
 static GeometryRegion all(){GeometryRegion r;r.empty=false;r.global=true;return r;}
};
// A moving sector and damage-replay regions may be disjoint. Keep up to
// eight rectangles; additional regions merge into the last one. All paths
// are conservative and bounded, even on large damage journals.
struct GeometryMutation {
 std::array<GeometryRegion,8> regions{};
 size_t count=0;
 bool global=false;
 void add(GeometryRegion region){
  if(global||region.empty)return;
  if(region.global){global=true;return;}
  for(size_t i=0;i<count;++i)if(regions[i].intersects(region)){regions[i].merge(region);if(regions[i].global)global=true;return;}
  if(count<regions.size())regions[count++]=region;
  else {regions.back().merge(region);if(regions.back().global)global=true;}
 }
 bool intersects(const GeometryRegion& region)const{
  if(global||region.global)return true;
  for(size_t i=0;i<count;++i)if(regions[i].intersects(region))return true;
  return false;
 }
 static GeometryMutation all(){GeometryMutation m;m.global=true;return m;}
};
enum class DependencyStatus { Current, LocalHit, LocalInvalid, GlobalInvalid, Overflow };
class SpatialRevision {
 static constexpr size_t capacity=256;
 std::array<GeometryMutation,capacity> journal{};
 uint64_t serial=0,lastGlobal=0;
public:
 uint64_t revision()const{return serial;}
 void change(GeometryMutation mutation){
  ++serial;journal[serial%capacity]=mutation;
  if(mutation.global)lastGlobal=serial;
 }
 void change(GeometryRegion region){GeometryMutation mutation;mutation.add(region);change(mutation);}
 DependencyStatus check(uint64_t previous,const GeometryRegion& region)const{
  if(previous==serial)return DependencyStatus::Current;
  if(previous>serial||previous<lastGlobal)return DependencyStatus::GlobalInvalid;
  if(serial-previous>capacity)return DependencyStatus::Overflow;
  for(uint64_t i=previous+1;i<=serial;++i)
   if(journal[i%capacity].intersects(region))return DependencyStatus::LocalInvalid;
  return DependencyStatus::LocalHit;
 }
};
inline bool dependencyValid(DependencyStatus s){return s==DependencyStatus::Current||s==DependencyStatus::LocalHit;}
}
