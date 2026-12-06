#pragma once
#include "volume.h"
#include <map>

namespace lab {
struct MapEdge { Vec a,b; int line=-1; };
struct MapRegion {
 int sector=-1;
 float floor=0,ceiling=0;
 bool breakFloor=true,breakCeiling=true;
 bool movingFloor=false,movingCeiling=false;
 bool shieldFloor=false; // Map-derived protection; not serialized.
 std::vector<MapEdge> edges;
};
// Immutable XY topology plus current sector heights. Tiles use absolute grid
// coordinates: neighbours sample exactly the same positions at shared edges.
// No full-map 3D allocation, and no artificial skin around individual tiles.
class MapSource {
public:
 static constexpr int tileCells=16;
 static constexpr float step=4;
 void reset(std::vector<MapRegion> regions);
 bool heights(int sector,float floor,float ceiling);
 float sample(Vec point)const;
 float depth(Vec point,bool reuseReplayXY=false)const;
 Volume tile(int x,int y,int z,bool mesh=true)const;
 // Pristine ray geometry only: a uniform tile has no isosurface, so it
 // returns an empty Volume rather than allocating density/chunk storage.
 Volume rayTile(int x,int y,int z,bool cellMask,bool mesh=true)const;
 size_t regionCount()const{return regions.size();}
 std::vector<MapRegion> topology()const;
 bool solidOwner(Vec point,int& sector,int& plane,float& anchor)const;
 bool damageAllowed(Vec point,int sector=-1,int plane=0,bool reuseReplayXY=false)const;
 struct ReplayXYStats {uint64_t hits=0,misses=0;size_t bytes=0;};
 ReplayXYStats replayXYStats()const{return {replayXYHits,replayXYMisses,replayColumns.capacity()*sizeof(ReplayColumn)+replayDistances.capacity()*sizeof(float)+replayKnown.capacity()*sizeof(unsigned char)};}
 bool floorShielded(int sector)const;
 bool bounds(int sector,Vec& lo,Vec& hi)const;
private:
 struct Region {
  MapRegion map;
  Vec lo,hi;
 };
 std::vector<Region> regions;
 struct ColumnRegion {size_t region;std::array<float,(tileCells+1)*(tileCells+1)> distances;float minimum,maximum;};
 // XY topology never moves with lifts. Cache distances independently of Z.
 struct HorizontalTile {std::vector<ColumnRegion> columns;uint64_t used=0;size_t bytes=0;};
 mutable std::map<std::array<int,2>,HorizontalTile> horizontalTiles;
 mutable std::map<uint64_t,std::array<int,2>> horizontalUse;
 mutable uint64_t horizontalClock=0;
 mutable size_t horizontalBytes=0;
 // Exact region/XY distance only; no current heights or permission result cached.
 // Used synchronously by cut replay, never by renderer workers.
 struct ReplayColumn {uint32_t x=0,y=0;bool used=false;};
 mutable std::vector<ReplayColumn> replayColumns;
 mutable std::vector<float> replayDistances;
 mutable std::vector<unsigned char> replayKnown;
 mutable uint64_t replayXYHits=0,replayXYMisses=0;
 size_t replayColumn(float x,float y,bool reuse)const;
 float replayHorizontal(const Region&,float x,float y,size_t column)const;
 static float horizontal(const Region&,float x,float y);
 static void horizontalGrid(const Region&,Vec origin,ColumnRegion&);
 Volume tileImpl(int x,int y,int z,bool mesh,bool rayOnly,bool cellMask)const;
};
}
