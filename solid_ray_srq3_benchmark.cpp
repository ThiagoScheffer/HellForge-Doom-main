// Standalone MAP01 geometry replay. This is not a full engine/FPS benchmark.
// Compile with the same flags against the original and patched sources.
#include "map_world.h"
#include <algorithm>
#include <chrono>
#include <cstring>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>
using namespace lab;
using Bytes=std::vector<unsigned char>;
static uint16_t u16(const Bytes& b,size_t p){return uint16_t(b.at(p))|(uint16_t(b.at(p+1))<<8);}
static int16_t s16(const Bytes& b,size_t p){return int16_t(u16(b,p));}
static uint32_t u32(const Bytes& b,size_t p){return uint32_t(u16(b,p))|(uint32_t(u16(b,p+2))<<16);}
static void check(bool v,const char* m){if(!v)throw std::runtime_error(m);}
struct Wad {
 Bytes data;std::map<std::string,Bytes> lumps;
 explicit Wad(const char* path){
  std::ifstream in(path,std::ios::binary);check(bool(in),"WAD not found");data.assign(std::istreambuf_iterator<char>(in),{});
  check(data.size()>=12&&(!std::memcmp(data.data(),"PWAD",4)||!std::memcmp(data.data(),"IWAD",4)),"Bad WAD");
  const size_t n=u32(data,4),dir=u32(data,8);check(dir<=data.size()&&n<=(data.size()-dir)/16,"Bad WAD directory");
  bool map=false;
  for(size_t i=0;i<n;++i){const size_t p=dir+i*16,o=u32(data,p),size=u32(data,p+4);
   std::string name(reinterpret_cast<const char*>(data.data()+p+8),8);name.resize(std::strlen(name.c_str()));
   if(name=="MAP01"){map=true;continue;}if(!map)continue;
   if(name.size()==5&&name.substr(0,3)=="MAP")break;
   check(o<=data.size()&&size<=data.size()-o,"Bad lump range");lumps[name]=Bytes(data.begin()+o,data.begin()+o+size);
  }
 }
 const Bytes& get(const char* name)const{return lumps.at(name);}
};
static int sectorAt(const Wad& wad,int x,int y){
 const auto& nodes=wad.get("NODES");const auto& ss=wad.get("SSECTORS");const auto& segs=wad.get("SEGS");const auto& lines=wad.get("LINEDEFS");const auto& sides=wad.get("SIDEDEFS");
 check(nodes.size()%28==0&&nodes.size()/28<32768,"Expected classic BSP nodes");
 uint16_t child=nodes.empty()?0x8000:uint16_t(nodes.size()/28-1);
 for(size_t i=0;!(child&0x8000);++i){
  check(i<nodes.size()/28,"Cyclic BSP");size_t p=size_t(child)*28;
  int nx=s16(nodes,p),ny=s16(nodes,p+2),dx=s16(nodes,p+4),dy=s16(nodes,p+6),side;
  if(!dx)side=x<=nx?dy>0:dy<0;
  else if(!dy)side=y<=ny?dx<0:dx>0;
  else side=int64_t(y-ny)*dx>=int64_t(x-nx)*dy;
  child=u16(nodes,p+24+side*2);
 }
 size_t p=size_t(u16(ss,size_t(child&0x7fff)*4+2))*12;
 size_t l=size_t(u16(segs,p+6))*14;unsigned side=u16(segs,p+8);
 check(side<2,"Bad seg side");return u16(sides,size_t(u16(lines,l+10+side*2))*30+28);
}
static uint64_t digest=1469598103934665603ULL;
static void add(uint32_t v){digest=(digest^v)*1099511628211ULL;}
static void scalar(float f){uint32_t v;std::memcpy(&v,&f,4);add(v);}
static void vec(Vec p){scalar(p.x);scalar(p.y);scalar(p.z);}
int main(int argc,char** argv){try{
 if(argc<2){std::cerr<<"Usage: solid_ray_srq3_benchmark <WAD> [actor stride=8] [bounded|cached] [passes=2]\n";return 2;}
 const unsigned stride=argc>2?unsigned(std::stoul(argv[2])):8;check(stride>0,"Zero stride");
 const auto policy=argc>3&&std::string(argv[3])=="cached"?MapWorld::RayPolicy::Cached:MapWorld::RayPolicy::BoundedSight;
 const unsigned passes=argc>4?unsigned(std::stoul(argv[4])):2;
 Wad wad(argv[1]);const auto& sectors=wad.get("SECTORS");const auto& vertices=wad.get("VERTEXES");const auto& lines=wad.get("LINEDEFS");const auto& sides=wad.get("SIDEDEFS");const auto& things=wad.get("THINGS");
 std::vector<MapRegion> regions(sectors.size()/26);
 for(size_t i=0;i<regions.size();++i){regions[i].sector=int(i);regions[i].floor=s16(sectors,i*26);regions[i].ceiling=s16(sectors,i*26+2);}
 for(size_t p=0;p<lines.size();p+=14){
  auto vertex=[&](size_t p){size_t v=size_t(u16(lines,p))*4;return Vec{float(s16(vertices,v)),float(s16(vertices,v+2)),0};};
  int ids[2];for(int i=0;i<2;++i){const auto s=u16(lines,p+10+i*2);ids[i]=s==65535?-1:int(u16(sides,size_t(s)*30+28));}
  if(ids[0]==ids[1])continue;
  MapEdge edge{vertex(p),vertex(p+2),int(p/14)};for(int s:ids)if(s>=0)regions.at(size_t(s)).edges.push_back(edge);
 }
 MapSource source;source.reset(regions);MapWorld world;world.reset(std::move(source));
 world.setVolumeEvictionIndex(true,false,true);world.setCellMask(true);world.setCutReconstruction(true);world.setRayMeshBudget(256*1024*1024);
 Vec target{};bool player=false;std::vector<Vec> starts;size_t count=0;
 for(size_t p=0;p<things.size();p+=10){
  const int type=u16(things,p+6),flags=u16(things,p+8),x=s16(things,p),y=s16(things,p+2);
  if(type==1){target={float(x),float(y),regions.at(size_t(sectorAt(wad,x,y))).floor};player=true;continue;}
  switch(type){case 3001:case 3002:case 3003:case 3004:case 3005:case 3006:case 9:case 16:case 7:case 58:case 64:case 65:case 66:case 67:case 68:case 69:case 71:case 84:break;default:continue;}
  if(!(flags&2)||(flags&16))continue;
  if(count++%stride)continue;
  // Approximate actor eye height; the actual engine's actor simulation is not replayed.
  const float height=(type==16?110.f:type==3002||type==58?56.f:type==3003||type==69?64.f:56.f);
  starts.push_back({float(x),float(y),regions.at(size_t(sectorAt(wad,x,y))).floor+height*.75f});
 }
 check(player&&!starts.empty(),"Missing player or actors");
 std::cout<<"actors="<<starts.size()<<" target="<<target.x<<","<<target.y<<","<<target.z<<"\n";
 for(unsigned pass=0;pass<passes;++pass){
  MapWorld::RayWork work{};digest=1469598103934665603ULL;size_t rays=0,hits=0;
  const auto before=world.volumeCacheStats();auto begin=std::chrono::steady_clock::now();
  for(size_t i=0;i<starts.size();++i){
   if(i%512==0)world.beginRayBatch();
   for(float f:{.25f,.5f,.75f}){
    Vec delta=target+Vec{float(pass)*2,0,56*f}-starts[i];float range=length(delta);Hit hit{};
    if(range<.001f)continue;
    const bool ok=world.ray(starts[i],delta*(1/range),range,hit,policy,&work);++rays;hits+=ok;add(ok);
    if(ok){scalar(hit.distance);vec(hit.point);vec(hit.normal);}
   }
  }
  const auto after=world.volumeCacheStats();const auto mesh=world.rayMeshStats();
  std::cout<<"pass="<<pass<<" rays="<<rays<<" hits="<<hits<<" digest="<<std::hex<<digest<<std::dec
   <<" elapsed_ms="<<std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count()
   <<" volume_misses="<<after.misses-before.misses<<" volume_evictions="<<after.evictions-before.evictions
   <<" ray_reconstructions="<<work.volumeMisses<<" mesh_misses="<<work.meshMisses<<" full_builds="<<work.meshBuilds
   <<" fallback_events="<<work.budgetFallbacks<<" mesh_tiles="<<mesh.tiles<<" mesh_bytes="<<mesh.bytes<<" mesh_evictions="<<mesh.evictions<<"\n";
 }
 return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
