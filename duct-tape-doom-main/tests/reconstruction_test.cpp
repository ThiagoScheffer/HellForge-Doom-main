#include "map_world.h"
#include <chrono>
#include <iostream>
#include <random>
#include <sstream>
#include <cstring>
#include <stdexcept>
using namespace lab;
static void check(bool ok,const char* msg){if(!ok)throw std::runtime_error(msg);}
static MapRegion room(int id,float x0,float x1,float y0,float y1,float floor,bool moving){MapRegion r;r.sector=id;r.floor=floor;r.ceiling=192;r.movingFloor=moving;Vec p[]={{x0,y0,0},{x1,y0,0},{x1,y1,0},{x0,y1,0}};for(int i=0;i<4;++i)r.edges.push_back({p[i],p[(i+1)%4],i});return r;}
static MapSource source(){MapSource s;s.reset({room(0,-128,128,-128,128,64,true),room(1,128,768,-128,768,0,false)});return s;}
static uint64_t hash=1469598103934665603ULL;
static void bits(uint32_t x){hash=(hash^x)*1099511628211ULL;}
static void f(float x){uint32_t u;std::memcpy(&u,&x,4);bits(u);}
static void vec(Vec v){f(v.x);f(v.y);f(v.z);}
static uint64_t digest(const MapWorld& w){hash=1469598103934665603ULL;bits(w.cutCount());bits(w.revision());for(auto& e:w.tiles()){for(int i:e.first)bits(i);bits(e.second.edited);bits(e.second.revision);bits(e.second.used);for(auto v:e.second.volume.base)f(v);for(auto v:e.second.volume.density)f(v);for(auto& c:e.second.volume.chunks){bits(c.triangles.size());for(auto& t:c.triangles){vec(t.a);vec(t.b);vec(t.c);vec(t.normal);bits(t.damaged);}}}return hash;}
static double ms(std::chrono::steady_clock::time_point t){return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t).count();}
int main(){try{
 MapWorld a,b;a.reset(source());b.reset(source());a.setCutReconstruction(false,true);b.setCutReconstruction(true,true);
 auto blast=[&](Vec p,float r,int s,int plane,float anchor,float stretch=1){bool x=a.blast(p,r,s,plane,anchor,{}, {0,0,1},1e9f,18,stretch),y=b.blast(p,r,s,plane,anchor,{}, {0,0,1},1e9f,18,stretch);check(x==y,"blast decision");};
 for(int y=0;y<18;++y)for(int x=0;x<12;++x)blast({144.f+x*48, -112.f+y*48,-2},8,1,0,0);
 for(int y=0;y<6;++y)for(int x=0;x<6;++x)blast({-100.f+x*40,-100.f+y*40,62},12,0,0,64,(x%2)?1.f:.6f);
 check(a.cutCount()>=240,"insufficient cuts");check(digest(a)==digest(b),"initial geometry mismatch");
 std::mt19937 rng(3241);std::uniform_real_distribution<float> xy(-160,800),z(-40,220);
 double oldHeight=0,newHeight=0,oldSample=0,newSample=0;uint64_t oldBase=0,newBase=0,oldReplay=0,newReplay=0,oldMesh=0,newMesh=0;size_t checks=0;
 for(int i=0;i<32;++i){float h=64.f-2*(i+1);auto as=a.reconstructionStats(),bs=b.reconstructionStats();auto t=std::chrono::steady_clock::now();check(a.heights(0,h,192),"height a");oldHeight+=ms(t);t=std::chrono::steady_clock::now();check(b.heights(0,h,192),"height b");newHeight+=ms(t);auto at=a.reconstructionStats(),bt=b.reconstructionStats();oldBase+=at.baseNs-as.baseNs;newBase+=bt.baseNs-bs.baseNs;oldReplay+=at.replayNs-as.replayNs;newReplay+=bt.replayNs-bs.replayNs;oldMesh+=at.meshNs-as.meshNs;newMesh+=bt.meshNs-bs.meshNs;
  check(digest(a)==digest(b),"moving volume mismatch");
  std::vector<Vec> pts;for(int j=0;j<2000;++j)pts.push_back({xy(rng),xy(rng),z(rng)});
  for(float x:{-128.f,-64.f,0.f,64.f,128.f,256.f,512.f})for(float y:{-128.f,0.f,128.f,256.f})for(float zz:{h-12,h-4,h,h+4})pts.push_back({x,y,zz});
  std::vector<float> va,vb;va.reserve(pts.size());vb.reserve(pts.size());t=std::chrono::steady_clock::now();for(auto p:pts)va.push_back(a.sample(p));oldSample+=ms(t);t=std::chrono::steady_clock::now();for(auto p:pts)vb.push_back(b.sample(p));newSample+=ms(t);check(std::memcmp(va.data(),vb.data(),va.size()*4)==0,"sample bits mismatch");checks+=pts.size();
  for(int j=0;j<8;++j){Vec p{xy(rng),xy(rng),z(rng)};check(a.fits(p,12,56)==b.fits(p,12,56),"fits mismatch");Hit ha,hb;bool ra=a.ray(p,{0,0,-1},192,ha,true),rb=b.ray(p,{0,0,-1},192,hb,true);check(ra==rb,"ray mismatch");if(ra)check(ha.distance==hb.distance&&ha.point.x==hb.point.x&&ha.point.y==hb.point.y&&ha.point.z==hb.point.z&&ha.normal.x==hb.normal.x&&ha.normal.y==hb.normal.y&&ha.normal.z==hb.normal.z,"hit mismatch");}
  check(digest(a)==digest(b),"queried geometry mismatch");
 }
 std::ostringstream sa(std::ios::binary),sb(std::ios::binary);a.save(sa);b.save(sb);check(sa.str()==sb.str(),"journal bytes mismatch");std::istringstream ia(sa.str(),std::ios::binary),ib(sb.str(),std::ios::binary);check(a.load(ia)&&b.load(ib),"load");check(digest(a)==digest(b),"loaded geometry mismatch");
 auto aa=a.reconstructionStats(),bb=b.reconstructionStats();std::cout<<"PASS cuts="<<a.cutCount()<<" height_changes=32 sample_comparisons="<<checks<<" digest="<<std::hex<<digest(a)<<std::dec<<"\nheight_ms old="<<oldHeight<<" new="<<newHeight<<"\nsample_ms old="<<oldSample<<" new="<<newSample<<"\nupdate_candidates old="<<aa.updateCandidates<<" new="<<bb.updateCandidates<<" full="<<bb.updateFull<<"\nsample_candidates old="<<aa.sampleCandidates<<" new="<<bb.sampleCandidates<<" full="<<bb.sampleFull<<"\n";std::cout<<"height_breakdown_ms base "<<oldBase/1e6<<" "<<newBase/1e6<<" replay "<<oldReplay/1e6<<" "<<newReplay/1e6<<" mesh "<<oldMesh/1e6<<" "<<newMesh/1e6<<"\n";return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
