#include "map_world.h"
#include <algorithm>
#include <istream>
#include <ostream>
#include <cstring>
#include <set>
#include <chrono>
#include <new>
#include <cstdio>

namespace lab {
// Clock reads only when explicitly profiling. Update time is nested in heights.
struct ReconstructionTimer {
 uint64_t* total;std::chrono::steady_clock::time_point start;
 explicit ReconstructionTimer(uint64_t* p):total(p){if(total)start=std::chrono::steady_clock::now();}
 ~ReconstructionTimer(){if(total)*total+=std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now()-start).count();}
};
static constexpr float extent=MapSource::tileCells*MapSource::step;
TileKey MapWorld::key(Vec p){return {int(std::floor(p.x/extent)),int(std::floor(p.y/extent)),int(std::floor(p.z/extent))};}
void MapWorld::reset(MapSource next){
 geometryChanged();std::fill(rayDemand.begin(),rayDemand.end(),Demand{});beginRayBatch();
 clearRayMeshes();rayHits=rayMisses=rayEvictions=0;reconstruction={};
 clearReplayShapes();source=std::move(next);cuts.clear();resetCutIndex();planes.clear();cache.clear();volumeIndex.clear();volumeStats={};columns.clear();
 for(const auto& r:source.topology())planes[r.sector]={r.floor,r.ceiling};
}
Vec MapWorld::center(const MapCut& cut)const{
 Vec p=cut.center;auto found=planes.find(cut.sector);
 if(cut.sector>=0&&found!=planes.end())p.z+=found->second[cut.plane]-cut.anchor;
 return p;
}
bool MapWorld::intersects(TileKey k,Vec c,float r){
 return c.x+r>=k[0]*extent&&c.x-r<=(k[0]+1)*extent&&
  c.y+r>=k[1]*extent&&c.y-r<=(k[1]+1)*extent&&
  c.z+r>=k[2]*extent&&c.z-r<=(k[2]+1)*extent;
}
static float cutValue(Vec p,Vec c,float radius,float phase){
 // Noise follows the cut's local coordinates, including when a door moves.
 Vec d=p-c;
 // Broad asymmetric lobes break the repeated bowl silhouette; fine fracture
 // stays inside the existing 1.06 conservative influence bounds. The phase
 // comes from the saved cut center, so movement and reload remain stable.
 float broad=std::sin((d.x*.8f+d.y*.57f+d.z*.43f)/std::max(4.f,radius)*3.f+phase);
 float fine=std::sin(d.x*.31f+d.z*.27f+phase)*std::cos(d.y*.29f-d.z*.17f-phase);
 // Tiny gun craters need a circular footprint; large blasts retain fracture.
 float rough=std::clamp((radius-4.f)/8.f,0.f,1.f);
 float fractured=radius*(1.f+rough*(-.05f+.06f*broad+.04f*fine));
 return length(d)-fractured;
}
static float localCutShape(Vec d,const MapCut& c){
 d=d-c.capNormal*(dot(d,c.capNormal)*(1-1/c.stretch));
 return lab::cutValue(d,{},c.radius,c.center.x*.037f+c.center.y*.053f+c.center.z*.071f);
}
static float shiftedCutValue(Vec p,const MapCut& c,Vec shifted,Vec origin){
 return std::max(localCutShape(p-shifted,c),dot(p-origin,c.capNormal)-c.capDepth);
}
void MapWorld::clearReplayShapes(){
 replayShapePlanes.clear();shapeStats={};
}
MapWorld::ReplayShapeStats MapWorld::replayShapeStats()const{
 auto s=shapeStats;s.bytes=replayShapePlanes.capacity()*sizeof(ReplayShapePlane);
 s.enabled=replayShapeReuse&&cutReconstruction&&!replayShapeFailed;
 s.verify=s.enabled&&replayShapeVerify;s.failed=replayShapeFailed;return s;
}
MapWorld::ReplayShapePlane* MapWorld::replayShapePlane(uint32_t cut,TileKey k,float dz){
 // Pending journal entries can be rolled back and their IDs reused. Never cache them.
 if(!replayShapeReuse||replayShapeFailed||!cutIndexComplete||cut>=indexedCuts||!std::isfinite(dz))return nullptr;
 constexpr size_t count=8192;
 if(replayShapePlanes.empty()){
  try{replayShapePlanes.resize(count);}catch(const std::bad_alloc&){replayShapeFailed=true;return nullptr;}
 }
 uint32_t zBits;std::memcpy(&zBits,&dz,4);
 uint64_t h=1469598103934665603ULL;
 for(uint32_t v:{cut,uint32_t(k[0]),uint32_t(k[1]),zBits})h=(h^v)*1099511628211ULL;
 h^=h>>33;h*=0xff51afd7ed558ccdULL;h^=h>>33;
 auto& e=replayShapePlanes[size_t(h)&(count-1)];
 if(e.cut!=cut||e.x!=k[0]||e.y!=k[1]||e.zBits!=zBits){
  if(e.cut!=~0u&&profileReconstruction)++shapeStats.replacements;
  e.cut=cut;e.x=k[0];e.y=k[1];e.zBits=zBits;e.known.fill(0);
 }
 return &e;
}
float MapWorld::cutValue(Vec p,const MapCut& c)const{
 Vec shifted=center(c),origin=c.capOrigin+(shifted-c.center);
 return shiftedCutValue(p,c,shifted,origin);
}
// Blend only existing excavations, never the original solid boundary.
// A compact two-unit join removes the ridges between overlapping bowls.
static float joinedCut(float previous,float next,float base){
 if(previous>=base-.01f)return std::min(previous,next);
 constexpr float width=2.f;
 float h=std::max(0.f,1.f-std::abs(previous-next)/width);
 return std::min(previous,next)-h*h*width*.25f;
}
float MapWorld::sample(Vec p)const{
 float value=source.sample(p);
 if(profileReconstruction){++reconstruction.samples;reconstruction.sampleFull+=cuts.size();}
 // The distance test uses rounded subtraction and sqrt, not an AABB.
 // Expand the query by a full unit for float rounding within normal map bounds.
 // Outside those bounds keep the original complete traversal.
 std::vector<uint32_t> candidates;
 bool indexed=cutReconstruction&&cuts.size()>=32&&std::abs(p.x)<=1000000.f&&std::abs(p.y)<=1000000.f&&
  cutCandidates(p.x-1,p.y-1,p.x+1,p.y+1,0,candidates);
 if(profileReconstruction)reconstruction.sampleCandidates+=indexed?candidates.size():cuts.size();
 const float base=value;
 auto apply=[&](const MapCut& c){
  if(length(p-center(c))<c.radius*std::max(1.f,c.stretch)*1.06f+MapSource::step*2&&source.damageAllowed(p,c.sector,c.plane)&&source.depth(p)<=c.maxDepth)
   value=joinedCut(value,cutValue(p,c),cutReconstruction?base:source.sample(p));
 };
 if(indexed){for(auto i:candidates)apply(cuts[i]);}
 else for(const auto& c:cuts)apply(c);
 return value;
}
bool MapWorld::edited(Vec p)const{
 for(const auto& c:cuts)if(cutValue(p,c)<=0)return true;
 return false;
}
float MapWorld::removal(Vec p)const{
 auto found=cache.find(key(p));
 if(found==cache.end()||!found->second.edited)return -1;
 const auto& v=found->second.volume;
 // Only actual excavation cuts the original skin. Unmodified air and
 // decorative geometry extending into a room are not damaged surfaces.
 float base=v.field(p,true),after=v.field(p);
 // Keep only a numerical lip. A .03 field tolerance expands into visible
 // strips on shallow gradients around unchanged grid nodes.
 return std::min(base-after-excavationEpsilon,-after-excavationEpsilon);
}
uint64_t MapWorld::supportStamp(Vec p,float radius)const{
 radius+=MapSource::step*2;
 auto lo=key(p-Vec{radius,radius,0}),hi=key(p+Vec{radius,radius,0});
 uint64_t stamp=1469598103934665603ULL;
 for(int y=lo[1];y<=hi[1];++y)for(int x=lo[0];x<=hi[0];++x){
  auto it=columns.find({x,y});stamp=(stamp^(it==columns.end()?0:it->second))*1099511628211ULL;
 }
 return stamp;
}
uint64_t MapWorld::skinStamp(Vec lo,Vec hi,bool* mayRemove)const{
 bool changed=false,air=false;
 uint64_t stamp=1469598103934665603ULL;
 int x0=int(std::floor(lo.x/4)),y0=int(std::floor(lo.y/4)),z0=int(std::floor(lo.z/4));
 int x1=int(std::floor(hi.x/4))+1,y1=int(std::floor(hi.y/4))+1,z1=int(std::floor(hi.z/4))+1;
 TileKey previous{INT32_MAX,0,0};const Volume* volume=nullptr;
 for(int z=z0;z<=z1;++z)for(int y=y0;y<=y1;++y)for(int x=x0;x<=x1;++x){
  Vec p{float(x)*4,float(y)*4,float(z)*4};auto k=key(p);
  if(k!=previous){auto it=cache.find(k);volume=it!=cache.end()&&it->second.edited?&it->second.volume:nullptr;previous=k;}
  uint32_t a=0,b=0;
  if(volume){auto i=volume->index(x-k[0]*16,y-k[1]*16,z-k[2]*16);std::memcpy(&a,&volume->base[i],4);std::memcpy(&b,&volume->density[i],4);changed|=volume->density[i]<volume->base[i]-excavationEpsilon;air|=volume->density[i]<-excavationEpsilon;}
  stamp=(stamp^a)*1099511628211ULL;stamp=(stamp^b)*1099511628211ULL;
 }
 if(mayRemove)*mayRemove=changed&&air;
 return stamp;
}
bool MapWorld::affected(Vec p,float radius,float height)const{
 for(const auto& c:cuts){
  Vec q=center(c);float r=c.radius*std::max(1.f,c.stretch)*1.06f+MapSource::step*2;
  if(q.x+r>=p.x-radius&&q.x-r<=p.x+radius&&q.y+r>=p.y-radius&&q.y-r<=p.y+radius&&
     q.z+r>=p.z&&q.z-r<=p.z+height)return true;
 }
 return false;
}
// 128-unit XY cells; independent of volume/ray tile residency and revisions.
// Use the same rounded float endpoints as affected(), including touching edges.
static constexpr float cutCellExtent=128.f;
static bool cutCellRange(float x0,float y0,float x1,float y1,TileKey& lo,TileKey& hi,size_t limit){
 if(!std::isfinite(x0)||!std::isfinite(y0)||!std::isfinite(x1)||!std::isfinite(y1)||
    x0>x1||y0>y1||std::abs(x0)>1e9f||std::abs(y0)>1e9f||std::abs(x1)>1e9f||std::abs(y1)>1e9f)return false;
 lo={int(std::floor(x0/cutCellExtent)),int(std::floor(y0/cutCellExtent)),0};
 hi={int(std::floor(x1/cutCellExtent)),int(std::floor(y1/cutCellExtent)),0};
 return uint64_t(hi[0]-lo[0]+1)*uint64_t(hi[1]-lo[1]+1)<=limit;
}
void MapWorld::resetCutIndex(){
 cutCells.clear();cutReferences=indexedCuts=0;cutIndexComplete=true;
}
void MapWorld::appendCutIndex(size_t first){
 if(!cutIndexComplete)return;
 constexpr size_t cellLimit=65536,referenceLimit=1048576;
 auto disable=[&](){resetCutIndex();cutIndexComplete=false;};
 if(first!=indexedCuts||first>cuts.size()){disable();return;}
 for(size_t i=first;i<cuts.size();++i){
  const auto& c=cuts[i];float r=c.radius*std::max(1.f,c.stretch)*1.06f+MapSource::step*2;
  TileKey lo,hi;
  if(!cutCellRange(c.center.x-r,c.center.y-r,c.center.x+r,c.center.y+r,lo,hi,256)){disable();return;}
  for(int y=lo[1];y<=hi[1];++y)for(int x=lo[0];x<=hi[0];++x){
   TileKey k{x,y,0};auto it=cutCells.find(k);
   if(cutReferences>=referenceLimit||(it==cutCells.end()&&cutCells.size()>=cellLimit)){disable();return;}
   if(it==cutCells.end())it=cutCells.try_emplace(k).first;
   it->second.push_back(uint32_t(i));++cutReferences;
  }
  ++indexedCuts;
 }
}
// Collect in journal order, including any uncommitted tail (blast/crumble).
// Tile and sample replay must never omit pending cuts or reorder overlapping joins.
bool MapWorld::cutCandidates(float x0,float y0,float x1,float y1,size_t first,std::vector<uint32_t>& result)const{
 if(!cutIndexComplete||indexedCuts>cuts.size()||first>cuts.size())return false;
 TileKey lo,hi;if(!cutCellRange(x0,y0,x1,y1,lo,hi,64))return false;
 for(int y=lo[1];y<=hi[1];++y)for(int x=lo[0];x<=hi[0];++x){
  auto it=cutCells.find({x,y,0});if(it==cutCells.end())continue;
  auto begin=std::lower_bound(it->second.begin(),it->second.end(),uint32_t(first));
  result.insert(result.end(),begin,it->second.end());
 }
 std::sort(result.begin(),result.end());result.erase(std::unique(result.begin(),result.end()),result.end());
 for(size_t i=std::max(first,indexedCuts);i<cuts.size();++i)result.push_back(uint32_t(i));
 return true;
}
bool MapWorld::mayBeAffected(Vec p,float radius,float height)const{
 if(cuts.empty())return false;
 if(!cutIndexComplete||indexedCuts!=cuts.size()||!std::isfinite(radius)||!std::isfinite(height)||
    !std::isfinite(p.z)||!std::isfinite(p.z+height)||radius<0||height<0)return true;
 TileKey lo,hi;
 if(!cutCellRange(p.x-radius,p.y-radius,p.x+radius,p.y+radius,lo,hi,64))return true;
 for(int y=lo[1];y<=hi[1];++y)for(int x=lo[0];x<=hi[0];++x){
  auto it=cutCells.find({x,y,0});if(it==cutCells.end())continue;
  for(uint32_t i:it->second){
   const auto& c=cuts[i];Vec q=center(c);float r=c.radius*std::max(1.f,c.stretch)*1.06f+MapSource::step*2;
   if(q.x+r>=p.x-radius&&q.x-r<=p.x+radius&&q.y+r>=p.y-radius&&q.y-r<=p.y+radius&&
      q.z+r>=p.z&&q.z-r<=p.z+height)return true;
  }
 }
 return false;
}
void MapWorld::update(TileKey k,WorldTile& tile,bool incremental,size_t firstCut){
 // Mutation may change edited status, including on early return from updateTile.
 if(volumeIndexEnabled&&!tile.edited)volumeIndex.forget(k,tile.used);
 updateTile(k,tile,incremental,firstCut);
 if(volumeIndexEnabled&&!tile.edited)volumeIndex.remember(k,tile.used);
}
void MapWorld::updateTile(TileKey k,WorldTile& tile,bool incremental,size_t firstCut){
 ReconstructionTimer timer(profileReconstruction?&reconstruction.updateNs:nullptr);
 // A resident incremental tile can prove its density is unchanged. A fresh
 // incremental tile still invalidates conservatively if a compact mesh exists.
 // An unchanged base does not need sampling or meshing again on each hit.
 bool fresh=!incremental||tile.volume.density.empty();
 std::vector<float> oldBase,oldDensity;
 std::vector<Chunk> oldChunks;
 if(fresh&&!tile.volume.density.empty()){
  oldBase=tile.volume.base;oldDensity=tile.volume.density;
  oldChunks=std::move(tile.volume.chunks);
 }
 if(fresh){ReconstructionTimer baseTimer(profileReconstruction?&reconstruction.baseNs:nullptr);tile.volume=source.tile(k[0],k[1],k[2],false);tile.edited=false;}
 Volume& next=tile.volume;bool changed=false;
 {ReconstructionTimer replayTimer(profileReconstruction?&reconstruction.replayNs:nullptr);
 std::map<std::pair<int,int>,std::vector<signed char>> permissions;
 size_t first=(!fresh&&!cuts.empty())?(firstCut==size_t(-1)?cuts.size()-1:std::min(firstCut,cuts.size())):0;
 std::vector<uint32_t> candidates;
 bool indexed=cutReconstruction&&cuts.size()-first>=32&&cutCandidates(k[0]*extent,k[1]*extent,(k[0]+1)*extent,(k[1]+1)*extent,first,candidates);
 size_t count=indexed?candidates.size():cuts.size()-first;
 if(profileReconstruction){++reconstruction.updates;reconstruction.updateFull+=cuts.size()-first;reconstruction.updateCandidates+=count;}
 // Source depth depends only on this node and current original sector heights.
 // It is independent of cut order, owner and previously applied density edits.
 std::vector<float> depths;
 std::vector<unsigned char> depthKnown;
 for(size_t n=0;n<count;++n){
  size_t cutId=indexed?candidates[n]:first+n;
  const auto& cut=cuts[cutId];
  Vec c=center(cut);if(!intersects(k,c,cut.radius*std::max(1.f,cut.stretch)*1.06f+MapSource::step*2))continue;
  Vec origin=cut.capOrigin+(c-cut.center);
  bool checkDepth=source.depth(c,replayXYReuse)+cut.radius*std::max(1.f,cut.stretch)*1.1f+MapSource::step*2>cut.maxDepth;
  auto& allowed=permissions[{cut.sector,cut.plane}];
  if(allowed.empty())allowed.assign(next.density.size(),-1);
  // Only nodes inside the ellipsoid's narrow band can lower this field.
  // Shallow chips should not evaluate every node of every nearby tile.
  float band=cut.radius*1.06f+MapSource::step*2;
  auto reach=[&](float n){return band*std::sqrt(std::max(0.f,1+(cut.stretch*cut.stretch-1)*n*n));};
  Vec r{reach(cut.capNormal.x),reach(cut.capNormal.y),reach(cut.capNormal.z)};
  auto low=[&](float p,float origin,float radius){return std::max(0,int(std::floor((p-radius-origin)/next.spacing)));};
  auto high=[&](float p,float origin,float radius,int size){return std::min(size-1,int(std::ceil((p+radius-origin)/next.spacing)));};
  int x0=low(c.x,next.origin.x,r.x),x1=high(c.x,next.origin.x,r.x,next.nx);
  int y0=low(c.y,next.origin.y,r.y),y1=high(c.y,next.origin.y,r.y,next.ny);
  int z0=low(c.z,next.origin.z,r.z),z1=high(c.z,next.origin.z,r.z,next.nz);
  const bool reuseShape=cutReconstruction&&replayShapeReuse&&!replayShapeFailed&&next.nx==17&&next.ny==17&&next.nz==17&&next.spacing==MapSource::step;
  for(int z=z0;z<=z1;++z){
   // Key on the actual rounded subtraction, including non-integral anchors.
   auto* shape=reuseShape?replayShapePlane(uint32_t(cutId),k,next.point(0,0,z).z-c.z):nullptr;
   for(int y=y0;y<=y1;++y)for(int x=x0;x<=x1;++x){
   size_t i=next.index(x,y,z);
   Vec p=next.point(x,y,z);float raw;
   if(shape&&!replayShapeFailed){
    const uint32_t bit=uint32_t(1)<<x;float& v=shape->values[y*17+x];
    bool hit=(shape->known[y]&bit)!=0;
    if(hit){if(profileReconstruction)++shapeStats.hits;}
    else{if(profileReconstruction)++shapeStats.misses;v=localCutShape(p-c,cut);shape->known[y]|=bit;}
    if(hit&&replayShapeVerify){
     ++shapeStats.verified;float expected=localCutShape(p-c,cut);
     if(std::memcmp(&v,&expected,sizeof(float))!=0){
      ++shapeStats.mismatches;replayShapeFailed=true;v=expected;
      std::fprintf(stderr,"SOLID replay shape mismatch: cut %zu tile %d %d %d node %d %d %d; reuse disabled\n",cutId,k[0],k[1],k[2],x,y,z);
     }
    }
    raw=std::max(v,dot(p-origin,cut.capNormal)-cut.capDepth);
   }else raw=cutReconstruction?shiftedCutValue(p,cut,c,origin):cutValue(p,cut);
   float value=joinedCut(next.density[i],raw,next.base[i]);
   if(value>=next.density[i])continue;
   if(allowed[i]<0)allowed[i]=source.damageAllowed(p,cut.sector,cut.plane,replayXYReuse)?1:0;
   if(!allowed[i])continue;
   if(checkDepth){
    float depth;
    if(cutReconstruction){
     if(depths.empty()){depths.resize(next.density.size());depthKnown.resize(next.density.size());}
     if(!depthKnown[i]){depths[i]=source.depth(p,replayXYReuse);depthKnown[i]=1;}
     depth=depths[i];
    }else depth=source.depth(p,replayXYReuse);
    if(depth>cut.maxDepth)continue;
   }
   if(value<next.density[i]){next.density[i]=value;changed=true;}
   }
  }
 }
 } // cut replay
 if(fresh||changed){
  if(incremental&&rayTiles.find(k)!=rayTiles.end()){++rayInvalidations;eraseRayMesh(k);}
  if(fresh&&oldBase==next.base&&oldDensity==next.density){
   next.chunks=std::move(oldChunks);tile.edited=changed;return;
  }
  for(auto& c:next.chunks)c.dirty=true;
  {ReconstructionTimer meshTimer(profileReconstruction?&reconstruction.meshNs:nullptr);if(sliceReuse&&fresh&&!oldChunks.empty()){
   unsigned reused=next.rebuildTileSlices(oldBase,oldDensity,oldChunks,cellMask);
   if(profileReconstruction){++reconstruction.sliceEligible;reconstruction.slicesReused+=reused;}
  }else next.rebuildMapTile(cellMask);}tile.revision=++nextRevision;columns[{k[0],k[1]}]=nextRevision;
 }
 tile.edited=tile.edited||changed;
}
void MapWorld::setVolumeEvictionIndex(bool enabled,bool verify,bool profile){
 volumeIndexEnabled=enabled&&!volumeIndexFailed;volumeIndexVerify=verify;volumeIndexProfile=profile;
 volumeIndex.clear();
 if(volumeIndexEnabled)for(const auto& entry:cache)
  if(!entry.second.edited)volumeIndex.remember(entry.first,entry.second.used);
}
std::map<TileKey,WorldTile>::iterator MapWorld::volumeVictim(){
 auto linear=[&](){
  auto oldest=cache.end();
  for(auto it=cache.begin();it!=cache.end();++it){
   if(volumeIndexProfile)++volumeStats.scanVisits;
   if(!it->second.edited&&(oldest==cache.end()||it->second.used<oldest->second.used))oldest=it;
  }
  return oldest;
 };
 if(!volumeIndexEnabled)return linear();
 TileKey key{};
 const bool found=volumeIndex.oldest(key);
 auto victim=found?cache.find(key):cache.end();
 // Structural inconsistency must never evict an edited tile.
 bool mismatch=found&&(victim==cache.end()||victim->second.edited);
 if(volumeIndexVerify){
  ++volumeStats.verified;
  auto expected=linear();
  if(mismatch||victim!=expected){
   ++volumeStats.mismatches;volumeIndexFailed=true;volumeIndexEnabled=false;volumeIndex.clear();
   std::fprintf(stderr,"SOLID volume eviction index mismatch; using original scan for this process\n");
   return expected;
  }
 }else if(mismatch){
  ++volumeStats.mismatches;volumeIndexFailed=true;volumeIndexEnabled=false;volumeIndex.clear();
  std::fprintf(stderr,"SOLID volume eviction index invalid entry; using original scan for this process\n");
  return linear();
 }
 if(volumeIndexProfile)++volumeStats.indexedSelections;
 return victim;
}
const WorldTile& MapWorld::tile(TileKey k){
 if(volumeIndexProfile)++volumeStats.requests;
 auto existing=cache.find(k);
 if(existing==cache.end()){
  if(volumeIndexProfile)++volumeStats.misses;
  // Keep the original threshold and single-victim policy (including edited tiles).
  if(cache.size()>=2048){
   if(volumeIndexProfile)++volumeStats.attempts;
   auto oldest=volumeVictim();
   if(oldest!=cache.end()){
    if(volumeIndexEnabled)volumeIndex.forget(oldest->first,oldest->second.used);
    cache.erase(oldest);
    if(volumeIndexProfile)++volumeStats.evictions;
   }
  }
  existing=cache.try_emplace(k).first;
  update(k,existing->second);
 }
 auto& value=existing->second;
 const uint64_t previous=value.used;
 value.used=++clock;
 if(volumeIndexEnabled&&!value.edited)volumeIndex.touch(k,previous,value.used);
 return value;
}
GeometryRegion MapWorld::cutMutationRegion(const MapCut& cut)const{
 // Both edited() and volume replay read cut geometry. The former has no
 // tile AABB test. For the expected normalized (or zero) normal, a double
 // collar safely covers the inverse stretch transform and blend band.
 // Unusual saved normals/coordinates must take the global fallback.
 const float n2=dot(cut.capNormal,cut.capNormal);
 if(!std::isfinite(n2)||n2>1.0001f||!std::isfinite(cut.radius)||!std::isfinite(cut.stretch)||cut.stretch<.01f||cut.stretch>5.f)
  return GeometryRegion::all();
 const Vec c=center(cut);
 const float radius=2.f*(cut.radius*std::max(1.f,cut.stretch)*1.06f+MapSource::step*2);
 GeometryRegion region;region.include(c.x,c.y,c.x,c.y,radius);return region;
}
bool MapWorld::blast(Vec c,float r,int sector,int plane,float anchor,Vec capOrigin,Vec capNormal,float capDepth,float maxDepth,float stretch){
 if(!std::isfinite(c.x)||!std::isfinite(c.y)||!std::isfinite(c.z)||!std::isfinite(r)||
    r<=0||r>128||cuts.size()>=65536||plane<0||plane>1||!std::isfinite(anchor))return false;
 // The brush centre may already be beyond a thin door. Ownership and
 // protected surfaces are checked per sample, not at the brush centre.
 if(!std::isfinite(capDepth)||!std::isfinite(maxDepth)||maxDepth<=0||maxDepth>4096||!std::isfinite(stretch)||stretch<.01f||stretch>5)return false;
 if(sector>=0&&plane==0&&source.floorShielded(sector))return false;
 // Reapplying an identical brush must not deepen a smoothed join.
 for(const auto& old:cuts)if(old.radius==r&&old.sector==sector&&old.plane==plane&&old.anchor==anchor&&
     old.capDepth==capDepth&&old.maxDepth==maxDepth&&old.stretch==stretch&&
     length(old.center-c)<.0001f&&length(old.capOrigin-capOrigin)<.0001f&&length(old.capNormal-capNormal)<.0001f)return false;
 cuts.push_back({c,r,sector,plane,anchor,capOrigin,capNormal,capDepth,maxDepth,stretch});
 unsigned beforeRevision=nextRevision;
 // Include a narrow-band collar: shared corner/edge nodes get identical
 // updates in every incident tile, even if the blast centre is on a border.
 float reach=r*std::max(1.f,stretch)*1.06f+MapSource::step*2;
 TileKey lo=key(c-Vec{reach,reach,reach}),hi=key(c+Vec{reach,reach,reach});
 for(int z=lo[2];z<=hi[2];++z)for(int y=lo[1];y<=hi[1];++y)for(int x=lo[0];x<=hi[0];++x){
  TileKey k{x,y,z};update(k,cache[k],true);
 }
 if(nextRevision==beforeRevision){cuts.pop_back();return false;}
 appendCutIndex(cuts.size()-1);
 GeometryMutation mutation;mutation.add(cutMutationRegion(cuts.back()));geometryChanged(mutation);return true;
}
bool MapWorld::heights(int sector,float floor,float ceiling){
 auto found=planes.find(sector);
 if(found!=planes.end()&&found->second[0]==floor&&found->second[1]==ceiling)return false;
 const auto previous=found!=planes.end()?found->second:std::array<float,2>{floor,ceiling};
 if(!source.heights(sector,floor,ceiling))return false;
 ReconstructionTimer timer(profileReconstruction?&reconstruction.heightNs:nullptr);
 if(profileReconstruction)++reconstruction.heightChanges;
 planes[sector]={floor,ceiling};
 Vec lo,hi;const bool knownBounds=source.bounds(sector,lo,hi);
 GeometryRegion sectorRegion;
 if(knownBounds)sectorRegion.include(lo.x,lo.y,hi.x,hi.y,8.f);else sectorRegion=GeometryRegion::all();
 GeometryMutation mutation;mutation.add(sectorRegion);
 // Replay depth and permission decisions may depend on distant regions.
 // Include every existing cut's replay footprint; the same XY bounds cover
 // both old/new positions of an anchored cut because it moves only in Z.
 for(const auto& cut:cuts)mutation.add(cutMutationRegion(cut));
 // Keep distant sight geometry warm while a door/lift moves. Include the full
 // XY footprint and narrow field band, plus any cuts anchored to this plane.
 // Cut-free geometry can retain slices outside the swept vertical bands.
 // With replayed damage retain the original conservative all-Z policy.
 // Precompute exactly the existing affected footprints once per mover,
 // rather than scanning the entire journal for every cached mesh tile.
 std::vector<std::array<float,4>> movingCutBounds;
 struct MovingCut {Vec now,old;float radius;};
 std::vector<MovingCut> movingCuts;
 for(const auto& cut:cuts)if(cut.sector==sector&&previous[cut.plane]!=planes[sector][cut.plane]){
  Vec c=center(cut);float r=cut.radius*std::max(1.f,cut.stretch)*1.06f+8;
  movingCutBounds.push_back({c.x-r,c.x+r,c.y-r,c.y+r});
  if(cutReconstruction){Vec old=c;old.z+=previous[cut.plane]-planes[sector][cut.plane];movingCuts.push_back({c,old,r});}
 }
 geometryChanged(mutation);
 // Query the ordered key index by XY footprint instead of scanning the
 // entire large ray cache for every moving sector. Exact inclusive overlap
 // and swept-Z tests are unchanged; conservative key bounds over-include.
 auto invalidate=[&](float x0,float x1,float y0,float y1,bool narrow){
  auto affected=[&](TileKey k){
   if((k[0]+1)*extent<x0||k[0]*extent>x1||(k[1]+1)*extent<y0||k[1]*extent>y1)return false;
   if(!narrow)return true;
   for(int plane=0;plane<2;++plane){
    const float old=previous[plane],now=planes[sector][plane];
    if(old!=now&&k[2]*extent<=std::max(now,old)+8&&(k[2]+1)*extent>=std::min(now,old)-8)return true;
   }
   return false;
  };
  // Ordinary map coordinates use the index; unusual coordinates retain a
  // complete scan, avoiding unsafe float-to-int conversion.
  if(!std::isfinite(x0)||!std::isfinite(x1)||!std::isfinite(y0)||!std::isfinite(y1)||
     std::max({std::abs(x0),std::abs(x1),std::abs(y0),std::abs(y1)})>1000000.f){
   for(auto it=rayKeys.begin();it!=rayKeys.end();){auto k=*it++;if(affected(k)){++rayInvalidations;eraseRayMesh(k);}}
   return;
  }
  const int xmin=int(std::floor(x0/extent))-1,xmax=int(std::floor(x1/extent))+1;
  const int ymin=int(std::floor(y0/extent))-1,ymax=int(std::floor(y1/extent))+1;
  auto it=rayKeys.lower_bound({xmin,ymin,INT32_MIN});
  while(it!=rayKeys.end()&&(*it)[0]<=xmax){
   auto k=*it;
   if(k[1]<ymin){it=rayKeys.lower_bound({k[0],ymin,INT32_MIN});continue;}
   if(k[1]>ymax){it=rayKeys.lower_bound({k[0]+1,ymin,INT32_MIN});continue;}
   ++it;if(affected(k)){++rayInvalidations;eraseRayMesh(k);}
  }
 };
 invalidate(lo.x-8,hi.x+8,lo.y-8,hi.y+8,narrowRayInvalidation&&knownBounds&&cuts.empty());
 for(const auto& bounds:movingCutBounds)invalidate(bounds[0],bounds[1],bounds[2],bounds[3],false);
 auto firstColumn=key(lo-Vec{8,8,0}),lastColumn=key(hi+Vec{8,8,0});
 unsigned planeRevision=++nextRevision;
 for(int y=firstColumn[1];y<=lastColumn[1];++y)for(int x=firstColumn[0];x<=lastColumn[0];++x)columns[{x,y}]=planeRevision;
 // A changed sector only affects tiles overlapping its XY footprint. Keep
 // tiles elsewhere (and their render caches) untouched while a door moves.
 for(auto it=cache.begin();it!=cache.end();){
  auto current=it++;auto& entry=*current;auto k=entry.first;
  if((k[0]+1)*extent<lo.x-MapSource::step*2||k[0]*extent>hi.x+MapSource::step*2||
     (k[1]+1)*extent<lo.y-MapSource::step*2||k[1]*extent>hi.y+MapSource::step*2)continue;
  bool affected=false;
  for(int plane=0;plane<2;++plane){
   float now=plane?ceiling:floor,old=previous[plane];
   if(now!=old&&k[2]*extent<=std::max(now,old)+8&&(k[2]+1)*extent>=std::min(now,old)-8)affected=true;
  }
  if(cutReconstruction){
   if(!affected)for(const auto& cut:movingCuts)if(intersects(k,cut.now,cut.radius)||intersects(k,cut.old,cut.radius)){affected=true;break;}
  }else for(const auto& cut:cuts)if(!affected&&cut.sector==sector&&previous[cut.plane]!=planes[sector][cut.plane]){
   Vec now=center(cut),old=now;old.z+=previous[cut.plane]-planes[sector][cut.plane];
   float radius=cut.radius*std::max(1.f,cut.stretch)*1.06f+8;
   if(intersects(k,now,radius)||intersects(k,old,radius))affected=true;
  }
  if(!affected)continue;
  // Undamaged collision tiles have no rendered crater to keep up to date.
  // Invalidate them lazily instead of remeshing the whole lift footprint.
  // A later support/ray query samples the new sector heights on demand.
  if(!entry.second.edited){
   if(volumeIndexEnabled)volumeIndex.forget(k,entry.second.used);
   cache.erase(current);continue;
  }
  update(k,entry.second);
 }
 for(const auto& cut:cuts)if(cut.sector==sector&&previous[cut.plane]!=planes[sector][cut.plane]){
  Vec c=center(cut);float reach=cut.radius*std::max(1.f,cut.stretch)*1.06f+MapSource::step*2;
  auto first=key(c-Vec{reach,reach,reach}),last=key(c+Vec{reach,reach,reach});
  for(int z=first[2];z<=last[2];++z)for(int y=first[1];y<=last[1];++y)for(int x=first[0];x<=last[0];++x)tile({x,y,z});
 }
 return true;
}
std::vector<Vec> MapWorld::crumble(int maximum,size_t anchorIndex,int totalLimit){
 std::vector<Vec> removed;
 if(cuts.empty()||maximum<1)return removed;
 if(anchorIndex==size_t(-1))anchorIndex=cuts.size()-1;
 if(anchorIndex>=cuts.size())return removed;
 MapCut anchor=cuts[anchorIndex];Vec centre=center(anchor);
 float reach=std::min(48.f,anchor.radius*std::max(1.f,anchor.stretch)*1.06f+MapSource::step*2);
 size_t firstRemoval=cuts.size();
 std::set<TileKey> seen,dirty;
 const int edges[7][3]={{1,0,0},{0,1,0},{0,0,1},{1,1,0},{1,0,1},{0,1,1},{1,1,1}};
 auto point=[](TileKey n){return Vec{n[0]*MapSource::step,n[1]*MapSource::step,n[2]*MapSource::step};};
 auto value=[&](TileKey n){
  Vec p=point(n);auto it=cache.find(key(p));
  // Resolve uncached neighbours from the saved field, not camera-loaded
  // mesh tiles. Looking away must not change whether a piece is supported.
  return it==cache.end()?sample(p):it->second.volume.field(p);
 };
 std::vector<TileKey> seeds;
 for(const auto& entry:cache)if(entry.second.edited&&intersects(entry.first,centre,reach)){
  const auto& v=entry.second.volume;
  int lo[3],hi[3];float c[3]={centre.x,centre.y,centre.z};
  for(int a=0;a<3;++a){lo[a]=std::clamp(int(std::floor((c[a]-reach)/MapSource::step))-entry.first[a]*16,0,16);hi[a]=std::clamp(int(std::ceil((c[a]+reach)/MapSource::step))-entry.first[a]*16,0,16);}
  for(int z=lo[2];z<hi[2];++z)for(int y=lo[1];y<hi[1];++y)for(int x=lo[0];x<hi[0];++x)
   if(v.density[v.index(x,y,z)]>=0){
    // An interior node with more neighbours than the fragment limit cannot
    // belong to a removable component. Avoid expensive map/BFS work for it.
    int neighbours=0;
    if(x>0&&v.density[v.index(x-1,y,z)]>=0)++neighbours;
    if(v.density[v.index(x+1,y,z)]>=0)++neighbours;
    if(y>0&&v.density[v.index(x,y-1,z)]>=0)++neighbours;
    if(v.density[v.index(x,y+1,z)]>=0)++neighbours;
    if(z>0&&v.density[v.index(x,y,z-1)]>=0)++neighbours;
    if(v.density[v.index(x,y,z+1)]>=0)++neighbours;
    if(neighbours==6||neighbours+1>maximum)continue;
    seeds.push_back({entry.first[0]*16+x,entry.first[1]*16+y,entry.first[2]*16+z});
   }
 }
 for(auto seed:seeds){
  if(removed.size()>=size_t(totalLimit))break;
  if(seen.count(seed)||value(seed)<0)continue;
  std::vector<TileKey> component{seed};seen.insert(seed);
  bool attached=false;
  for(size_t i=0;i<component.size()&&!attached;++i){
   for(const auto& edge:edges)for(int sign:{-1,1}){
    TileKey n{component[i][0]+sign*edge[0],component[i][1]+sign*edge[1],component[i][2]+sign*edge[2]};
    if(value(n)<0)continue;
    if(std::find(component.begin(),component.end(),n)!=component.end())continue;
    if(seen.count(n)||component.size()>=size_t(maximum)){attached=true;break;}
    component.push_back(n);seen.insert(n);
   }
  }
  if(attached)continue;
  for(auto n:component)if(!source.damageAllowed(point(n),anchor.sector,anchor.plane))attached=true;
  if(attached||cuts.size()+component.size()>65536||removed.size()+component.size()>size_t(totalLimit))continue;
  for(auto n:component){
   Vec p=point(n);
   cuts.push_back({p,1,anchor.sector,anchor.plane,anchor.sector>=0?planes[anchor.sector][anchor.plane]:0});
   removed.push_back(p);
   auto lo=key(p-Vec{10,10,10}),hi=key(p+Vec{10,10,10});
   for(int z=lo[2];z<=hi[2];++z)for(int y=lo[1];y<=hi[1];++y)for(int x=lo[0];x<=hi[0];++x)dirty.insert({x,y,z});
  }
 }
 for(auto k:dirty)update(k,cache[k],true,firstRemoval);
 appendCutIndex(firstRemoval);
 if(!removed.empty()){
  GeometryMutation mutation;
  for(size_t i=firstRemoval;i<cuts.size();++i)mutation.add(cutMutationRegion(cuts[i]));
  geometryChanged(mutation);
 }
 return removed;
}
void MapWorld::clearRayMeshes(){rayInvalidations+=rayTiles.size();rayTiles.clear();rayKeys.clear();rayUse.clear();rayBytes=0;rayClock=0;}
void MapWorld::eraseRayMesh(TileKey k){
 auto it=rayTiles.find(k);if(it==rayTiles.end())return;
 rayBytes-=it->second.bytes;rayUse.erase(it->second.used);rayKeys.erase(k);rayTiles.erase(it);
}
MapWorld::RayMeshStats MapWorld::rayMeshStats()const{
 return {rayHits,rayMisses,rayEvictions,rayBytes,rayTiles.size(),rayInvalidations};
}
void MapWorld::setRayMeshBudget(size_t bytes){
 rayByteLimit=std::clamp(bytes,size_t(64)*1024*1024,size_t(256)*1024*1024);
 while(!rayUse.empty()&&rayBytes>rayByteLimit){eraseRayMesh(rayUse.begin()->second);++rayEvictions;}
}
const WorldTile& MapWorld::rayVolume(TileKey k,RayWork* work){
 if(!work||cache.find(k)!=cache.end())return tile(k);
 ++work->volumeMisses;
 const size_t before=cache.size();
 ReconstructionTimer timer(&work->volumeNs);
 const auto& result=tile(k);
 if(cache.size()<=before)++work->volumeEvictions;
 return result;
}
bool MapWorld::promoteRay(TileKey k){
 auto& entry=rayDemand[RayKeyHash{}(k)%rayDemand.size()];
 if(!entry.seen||entry.key!=k){entry={k,true};return false;}
 if(!adaptiveRemaining||!buildTimeRemainingNs)return false;
 --adaptiveRemaining;entry.seen=false;return true;
}
const RayMesh* MapWorld::rayMesh(TileKey k,RayWork* work,RayPolicy policy){
 auto it=rayTiles.find(k);
 if(it!=rayTiles.end()){
  ++rayHits;if(work)++work->meshHits;
  // Amortize recency bookkeeping for tiles shared by nearby rays. Ordering is
  // approximate LRU only; geometry/results never depend on eviction order.
  uint64_t now=++rayClock;
  if(now-it->second.used>=256){
   auto node=rayUse.extract(it->second.used);node.key()=now;
   it->second.used=now;rayUse.insert(std::move(node));
  }
  return &it->second.mesh;
 }
 if(policy==RayPolicy::ReuseResident)return nullptr;
 const bool bounded=policy==RayPolicy::Adaptive||policy==RayPolicy::BoundedSight;
 // The expensive compact/BVH build is optional; exact geometry is not.
 // Sight must not re-enter the small collision cache on every budget miss.
 // Retain a compact exact field instead, under the same ray byte budget.
 const bool fast=policy==RayPolicy::BoundedSight&&(!adaptiveRemaining||!buildTimeRemainingNs);
 if(policy==RayPolicy::Adaptive&&(!adaptiveRemaining||!buildTimeRemainingNs)){
  if(work)++work->budgetFallbacks;return nullptr;
 }
 if(policy==RayPolicy::Adaptive&&!promoteRay(k))return nullptr;
 if(policy==RayPolicy::BoundedSight&&!fast)--adaptiveRemaining;
 if(fast&&work)++work->budgetFallbacks;
 const auto begin=bounded&&!fast?std::chrono::steady_clock::now():std::chrono::steady_clock::time_point{};
 struct Charge {bool active;uint64_t& left;std::chrono::steady_clock::time_point start;
  ~Charge(){if(active){auto elapsed=uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now()-start).count());left-=std::min(left,elapsed);}}
 } charge{bounded&&!fast&&buildTimeRemainingNs!=~uint64_t(0),buildTimeRemainingNs,begin};
 ++rayMisses;if(work)++work->meshMisses;
 Volume detached;
 const Volume* original=nullptr;
 auto resident=cache.find(k);
 if(resident!=cache.end())original=&resident->second.volume;
 else{
  // A ray-only read must not evict a collision tile or publish a spurious
  // support revision. Use the same source field and tetrahedral mesher.
  // Possible cut overlap retains the established replay/protection path.
  Vec feet{k[0]*extent+extent*.5f,k[1]*extent+extent*.5f,k[2]*extent};
  if(cuts.empty()||!mayBeAffected(feet,extent*.5f,extent)){
   if(work)++work->volumeMisses;
   ReconstructionTimer timer(work?&work->volumeNs:nullptr);
   detached=source.rayTile(k[0],k[1],k[2],cellMask,!fast);original=&detached;
  }else original=&rayVolume(k,work).volume;
 }
 RayTile next;
 {ReconstructionTimer timer(work?&work->buildNs:nullptr);
  if(!fast&&work)++work->meshBuilds;
  if(!(fast?next.mesh.buildField(*original):next.mesh.build(*original)))return nullptr;
 }
 next.bytes=sizeof(RayTile)+sizeof(TileKey)+sizeof(uint64_t)+192+
  next.mesh.storageBytes();
 const size_t byteLimit=rayByteLimit;
 // An unusually complex tile retains the original exact volume path.
 // Both compact mesh and lazy field entries count against the same byte budget.
 if(next.bytes>byteLimit)return nullptr;
 while(!rayUse.empty()&&(rayTiles.size()>=rayTileLimit||rayBytes+next.bytes>byteLimit)){
  auto key=rayUse.begin()->second;eraseRayMesh(key);++rayEvictions;if(work)++work->meshEvictions;
 }
 next.used=++rayClock;rayBytes+=next.bytes;rayUse.emplace(next.used,k);rayKeys.insert(k);
 return &rayTiles.emplace(k,std::move(next)).first->second.mesh;
}
unsigned MapWorld::prewarmRays(Vec origin,unsigned maxBuilds){
 // Explicit level-loading boundary only. Warm the nearby player tiles first,
 // then opportunistically use already resident, nonempty volumes. Count and
 // soft elapsed limits include reconstruction; one build is not preemptible.
 const auto start=std::chrono::steady_clock::now();unsigned built=0;
 maxBuilds=std::min(maxBuilds,16u);
 auto allowed=[&]{return built<maxBuilds&&std::chrono::steady_clock::now()-start<std::chrono::milliseconds(12);};
 auto warm=[&](TileKey k){
  if(!allowed()||rayTiles.find(k)!=rayTiles.end())return;
  RayWork work{};rayMesh(k,&work,RayPolicy::Cached);built+=unsigned(work.meshBuilds);
 };
 if(std::isfinite(origin.x)&&std::isfinite(origin.y)&&std::isfinite(origin.z)&&
    std::abs(origin.x)<32768&&std::abs(origin.y)<32768&&std::abs(origin.z)<32768){
  const auto center=key(origin);
  for(auto offset:std::array<TileKey,11>{{{0,0,0},{0,0,-1},{0,0,1},{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{1,1,0},{1,-1,0},{-1,1,0},{-1,-1,0}}}){
   if(!allowed())break;
   warm({center[0]+offset[0],center[1]+offset[1],center[2]+offset[2]});
  }
 }
 for(const auto& e:cache){
  if(!allowed())break;
  if(!e.second.volume.chunks.empty())warm(e.first);
 }
 return built;
}
bool MapWorld::ray(Vec start,Vec direction,float range,Hit& hit,bool reuseMesh){
 return ray(start,direction,range,hit,reuseMesh?RayPolicy::Cached:RayPolicy::Legacy);
}
bool MapWorld::ray(Vec start,Vec direction,float range,Hit& hit,RayPolicy policy,RayWork* work){
 if(!std::isfinite(range)||range<=0||range>65536)return false;
 Vec d=normalized(direction);if(length(d)<.5f)return false;
 TileKey k=key(start);float next[3],delta[3];int step[3];
 float p[3]={start.x,start.y,start.z},v[3]={d.x,d.y,d.z};
 for(int i=0;i<3;++i){
  step[i]=v[i]>=0?1:-1;delta[i]=std::abs(v[i])>1e-8f?extent/std::abs(v[i]):INFINITY;
  next[i]=std::abs(v[i])>1e-8f?(((k[i]+(step[i]>0?1:0))*extent)-p[i])/v[i]:INFINITY;
 }
 float travelled=0;
 for(int n=0;n<4096&&travelled<=range;++n){
  Hit candidate;
  const RayMesh* mesh=policy==RayPolicy::Legacy?nullptr:rayMesh(k,work,policy);
  const Volume* volume=mesh?nullptr:&rayVolume(k,work).volume;
  bool found;
  {ReconstructionTimer timer(work?&work->traversalNs:nullptr);
   found=mesh?mesh->ray(start,d,range,candidate):volume->ray(start,d,range,candidate);}
  if(found){
   float end=std::min({next[0],next[1],next[2],range});
   if(candidate.distance<=end+.001f){hit=candidate;return true;}
  }
  int axis=next[0]<next[1]?0:1;if(next[2]<next[axis])axis=2;
  travelled=next[axis];next[axis]+=delta[axis];k[axis]+=step[axis];
 }
 return false;
}
bool MapWorld::fits(Vec p,float radius,float height){
 if(radius<=0||height<=0||!std::isfinite(radius)||!std::isfinite(height))return false;
 if(sample(p+Vec{0,0,height*.5f})>0)return false;
 TileKey lo=key(p-Vec{radius,radius,0}),hi=key(p+Vec{radius,radius,height});
 for(int z=lo[2];z<=hi[2];++z)for(int y=lo[1];y<=hi[1];++y)for(int x=lo[0];x<=hi[0];++x)
  if(!tile({x,y,z}).volume.fits(p,radius,height,false))return false;
 return true;
}
bool MapWorld::save(std::ostream& out)const{
 out.write("SMW3",4);uint32_t count=uint32_t(cuts.size());out.write((const char*)&count,4);
 for(const auto& c:cuts){
  out.write((const char*)&c.center,sizeof(Vec));out.write((const char*)&c.radius,4);
  out.write((const char*)&c.sector,4);out.write((const char*)&c.plane,4);out.write((const char*)&c.anchor,4);
  out.write((const char*)&c.capOrigin,sizeof(Vec));out.write((const char*)&c.capNormal,sizeof(Vec));
  out.write((const char*)&c.capDepth,4);out.write((const char*)&c.maxDepth,4);
  out.write((const char*)&c.stretch,4);
 }
 return bool(out);
}
bool MapWorld::load(std::istream& in){
 char magic[4];uint32_t count;
 in.read(magic,4);in.read((char*)&count,4);
 bool legacy=std::memcmp(magic,"SMW1",4)==0;
 bool version3=std::memcmp(magic,"SMW3",4)==0;
 if(!in||(!legacy&&!version3&&std::memcmp(magic,"SMW2",4))||count>65536)return false;
 std::vector<MapCut> next(count);
 for(auto& c:next){
  in.read((char*)&c.center,sizeof(Vec));in.read((char*)&c.radius,4);
  in.read((char*)&c.sector,4);in.read((char*)&c.plane,4);in.read((char*)&c.anchor,4);
  if(!legacy){
   in.read((char*)&c.capOrigin,sizeof(Vec));in.read((char*)&c.capNormal,sizeof(Vec));
   in.read((char*)&c.capDepth,4);in.read((char*)&c.maxDepth,4);
   if(version3)in.read((char*)&c.stretch,4);
  }
  if(!in||!std::isfinite(c.center.x)||!std::isfinite(c.center.y)||!std::isfinite(c.center.z)||
    std::abs(c.center.x)>1000000||std::abs(c.center.y)>1000000||std::abs(c.center.z)>1000000||
    !std::isfinite(c.radius)||c.radius<=0||c.radius>128||c.sector< -1||
    c.plane<0||c.plane>1||!std::isfinite(c.anchor)||!std::isfinite(c.capDepth)||
    !std::isfinite(c.maxDepth)||c.maxDepth<=0||c.maxDepth>4096||
    !std::isfinite(c.capOrigin.x)||!std::isfinite(c.capOrigin.y)||!std::isfinite(c.capOrigin.z)||
    !std::isfinite(c.capNormal.x)||!std::isfinite(c.capNormal.y)||!std::isfinite(c.capNormal.z)||
    !std::isfinite(c.stretch)||c.stretch<.01f||c.stretch>5)return false;
 }
 // Old saves retain their format; discard only cuts now owned by shielded floors.
 next.erase(std::remove_if(next.begin(),next.end(),[&](const MapCut& c){return c.sector>=0&&c.plane==0&&source.floorShielded(c.sector);}),next.end());
 geometryChanged();std::fill(rayDemand.begin(),rayDemand.end(),Demand{});beginRayBatch();
 clearReplayShapes();cuts=std::move(next);resetCutIndex();appendCutIndex(0);cache.clear();volumeIndex.clear();clearRayMeshes();
 for(const auto& cut:cuts){
  Vec c=center(cut);float reach=cut.radius*std::max(1.f,cut.stretch)*1.06f+MapSource::step*2;
  auto lo=key(c-Vec{reach,reach,reach}),hi=key(c+Vec{reach,reach,reach});
  for(int z=lo[2];z<=hi[2];++z)for(int y=lo[1];y<=hi[1];++y)for(int x=lo[0];x<=hi[0];++x)tile({x,y,z});
 }
 return true;
}
}
