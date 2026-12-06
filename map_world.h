#pragma once
#include "map_source.h"
#include "solid_spatial_revision.h"
#include "volume_eviction_index.h"
#include <map>
#include <array>
#include <iosfwd>
#include <unordered_map>
#include <set>
namespace lab {
using TileKey=std::array<int,3>;
struct MapCut {
 Vec center;float radius;int sector=-1,plane=0;float anchor=0;
 Vec capOrigin{},capNormal{};float capDepth=1e9f,maxDepth=4096,stretch=1;
};
struct WorldTile {Volume volume;bool edited=false;unsigned revision=0;uint64_t used=0;};
// One field in world coordinates; tile boundaries never own damage.
class MapWorld {
public:
 void reset(MapSource source);
 bool blast(Vec center,float radius,int sector=-1,int plane=0,float anchor=0,
  Vec capOrigin={},Vec capNormal={},float capDepth=1e9f,float maxDepth=4096,float stretch=1);
 bool heights(int sector,float floor,float ceiling);
 std::vector<Vec> crumble(int maximum=4,size_t anchorIndex=size_t(-1),int totalLimit=32);
 float sample(Vec p)const;
 const WorldTile& tile(TileKey key);
 // The bool overload retains the original public policy and source compatibility.
 enum class RayPolicy { Legacy, ReuseResident, Adaptive, Cached, BoundedSight };
 struct RayWork {
  uint64_t volumeMisses=0,volumeEvictions=0,meshHits=0,meshMisses=0,meshBuilds=0,meshEvictions=0;
  uint64_t volumeNs=0,buildNs=0,traversalNs=0;
  uint64_t budgetFallbacks=0;
 };
 bool ray(Vec start,Vec direction,float range,Hit& hit,bool reuseMesh=false);
 bool ray(Vec start,Vec direction,float range,Hit& hit,RayPolicy policy,RayWork* work=nullptr);
 // Call once per simulation tic; this bounds full compact-index builds, not
 // exact queries. Sight uses a retained exact field after exhaustion.
 void beginRayBatch(uint64_t budgetNs=2000000){adaptiveRemaining=4;buildTimeRemainingNs=budgetNs;}
 // Loading-only bounded warmup near the player and from resident geometry.
 unsigned prewarmRays(Vec origin,unsigned maxBuilds=16);
 void setNarrowRayInvalidation(bool enabled){narrowRayInvalidation=enabled;}
 uint64_t geometryRevision()const{return spatialRevision.revision();}
 DependencyStatus validateDependency(uint64_t previous,const GeometryRegion& region)const{return spatialRevision.check(previous,region);}
 // Byte accounting remains authoritative; the higher metadata cap keeps
 // sparse/empty tiles from displacing useful surfaces on enormous maps.
 static constexpr size_t rayTileLimit=131072;
 struct RayMeshStats {uint64_t hits=0,misses=0,evictions=0;size_t bytes=0,tiles=0;uint64_t invalidations=0;};
 RayMeshStats rayMeshStats()const;
 void setRayMeshBudget(size_t bytes);
 size_t rayMeshBudget()const{return rayByteLimit;}
 struct VolumeCacheStats {
  uint64_t requests=0,misses=0,attempts=0,evictions=0,scanVisits=0,indexedSelections=0,verified=0,mismatches=0;
 };
 void setVolumeEvictionIndex(bool enabled,bool verify=false,bool profile=false);
 VolumeCacheStats volumeCacheStats()const{return volumeStats;}
 bool volumeEvictionIndexed()const{return volumeIndexEnabled;}
 bool volumeEvictionFailed()const{return volumeIndexFailed;}
 size_t volumeEvictionEntries()const{return volumeIndex.size();}
 bool fits(Vec feet,float radius,float height);
 bool edited(Vec p)const;
 float removal(Vec p)const;
 bool affected(Vec feet,float radius,float height)const;
 // Conservative indexed version of affected(): false proves the same rejection.
 // True may mean an unsupported query/index; callers must use the old path.
 bool mayBeAffected(Vec feet,float radius,float height)const;
 struct CutIndexStats {bool complete;size_t cells,references,indexedCuts;};
 CutIndexStats cutIndexStats()const{return {cutIndexComplete,cutCells.size(),cutReferences,indexedCuts};}
 bool save(std::ostream&)const;
 bool load(std::istream&);
 const std::map<TileKey,WorldTile>& tiles()const{return cache;}
 bool floorShielded(int sector)const{return source.floorShielded(sector);}
 size_t cutCount()const{return cuts.size();}
 // Reconstruction fast path; the Stage 4 support index is independent.
 void setCutReconstruction(bool enabled,bool profile=false){cutReconstruction=enabled;profileReconstruction=profile;}
 bool cutReconstructionEnabled()const{return cutReconstruction;}
 void setReplayXYReuse(bool enabled){replayXYReuse=enabled;}
 bool replayXYReuseEnabled()const{return replayXYReuse;}
 void setSliceReuse(bool enabled){sliceReuse=enabled;}
 bool sliceReuseEnabled()const{return sliceReuse;}
 void setCellMask(bool enabled){cellMask=enabled;}
 bool cellMaskEnabled()const{return cellMask;}
 void setReplayShapeReuse(bool enabled,bool verify=false){replayShapeReuse=enabled;replayShapeVerify=verify;}
 struct ReplayShapeStats {uint64_t hits=0,misses=0,replacements=0,verified=0,mismatches=0;size_t bytes=0;bool enabled=false,verify=false,failed=false;};
 ReplayShapeStats replayShapeStats()const;
 MapSource::ReplayXYStats replayXYStats()const{return source.replayXYStats();}
 struct ReconstructionStats {uint64_t samples=0,sampleCandidates=0,sampleFull=0,updates=0,updateCandidates=0,updateFull=0,heightChanges=0,heightNs=0,updateNs=0,baseNs=0,replayNs=0,meshNs=0,sliceEligible=0,slicesReused=0;};
 ReconstructionStats reconstructionStats()const{return reconstruction;}
 bool staticCut(size_t i)const{return i<cuts.size()&&cuts[i].sector<0;}
 bool cutNear(size_t i,Vec p,float radius)const{return i<cuts.size()&&length(center(cuts[i])-p)<radius;}
 unsigned revision()const{return nextRevision;}
 uint64_t supportStamp(Vec point,float radius)const;
 uint64_t skinStamp(Vec lo,Vec hi,bool* mayRemove=nullptr)const;
 bool solidOwner(Vec p,int& sector,int& plane,float& anchor)const{return source.solidOwner(p,sector,plane,anchor);}
 float originalDepth(Vec p)const{return source.depth(p);}
private:
 MapSource source;
 std::vector<MapCut> cuts;
 std::map<int,std::array<float,2>> planes;
 std::map<TileKey,WorldTile> cache;
 VolumeEvictionIndex volumeIndex;
 VolumeCacheStats volumeStats;
 bool volumeIndexEnabled=false,volumeIndexVerify=false,volumeIndexProfile=false,volumeIndexFailed=false;
 std::map<TileKey,WorldTile>::iterator volumeVictim();
 void updateTile(TileKey,WorldTile&,bool incremental,size_t firstCut);
 std::map<std::array<int,2>,unsigned> columns;
 unsigned nextRevision=0;
 SpatialRevision spatialRevision;
 uint64_t clock=0;
 // Rays need triangles, not full density/base volumes. Keep their working set
 // independently of the smaller collision-volume cache. Never cache LOS answers.
 struct RayTile {RayMesh mesh;size_t bytes=0;uint64_t used=0;};
 struct RayKeyHash {size_t operator()(const TileKey& key)const{size_t h=2166136261u;for(auto v:key)h=(h^uint32_t(v))*16777619u;return h;}};
 // Cut anchors translate only in Z. Index immutable XY influence bounds;
 // exact candidate tests still use current plane heights and the original AABB.
 std::unordered_map<TileKey,std::vector<uint32_t>,RayKeyHash> cutCells;
 size_t cutReferences=0,indexedCuts=0;
 bool cutIndexComplete=true;
 bool cutReconstruction=false,profileReconstruction=false,replayXYReuse=false,sliceReuse=false,cellMask=false;
 mutable ReconstructionStats reconstruction;
 struct ReplayShapePlane {
  uint32_t cut=~0u,zBits=0;int x=0,y=0;
  std::array<uint32_t,17> known{};
  std::array<float,17*17> values{};
 };
 std::vector<ReplayShapePlane> replayShapePlanes;
 bool replayShapeReuse=false,replayShapeVerify=false,replayShapeFailed=false;
 ReplayShapeStats shapeStats;
 void clearReplayShapes();
 ReplayShapePlane* replayShapePlane(uint32_t cut,TileKey key,float dz);
 bool cutCandidates(float x0,float y0,float x1,float y1,size_t first,std::vector<uint32_t>&)const;
 void resetCutIndex();
 void appendCutIndex(size_t first);
 std::unordered_map<TileKey,RayTile,RayKeyHash> rayTiles;
 // Sorted keys accelerate local mover invalidation even with a large cache.
 std::set<TileKey> rayKeys;
 std::map<uint64_t,TileKey> rayUse;
 uint64_t rayClock=0,rayHits=0,rayMisses=0,rayEvictions=0,rayInvalidations=0;
 size_t rayBytes=0,rayByteLimit=64*1024*1024;
 struct Demand {TileKey key{};bool seen=false;};
 std::vector<Demand> rayDemand=std::vector<Demand>(8192);
 unsigned adaptiveRemaining=4;
 uint64_t buildTimeRemainingNs=2000000;
 bool narrowRayInvalidation=true;
 const WorldTile& rayVolume(TileKey,RayWork*);
 const RayMesh* rayMesh(TileKey,RayWork*,RayPolicy);
 bool promoteRay(TileKey);
 void geometryChanged(GeometryMutation mutation=GeometryMutation::all()){spatialRevision.change(mutation);}
 GeometryRegion cutMutationRegion(const MapCut&)const;
 void eraseRayMesh(TileKey);
 void clearRayMeshes();
 Vec center(const MapCut&)const;
 float cutValue(Vec p,const MapCut&)const;
 void update(TileKey,WorldTile&,bool incremental=false,size_t firstCut=size_t(-1));
 static TileKey key(Vec);
 static bool intersects(TileKey,Vec,float);
};
}
