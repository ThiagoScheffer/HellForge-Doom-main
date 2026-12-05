#include "sky_access.h"
#include <cassert>
#include <iostream>
#include <iomanip>
#include <chrono>
#include <functional>
#include <vector>
#include <array>
#include <numeric>
#include <algorithm>
using namespace doom3d;
namespace doom3d {
constexpr uint16_t noSector=65535;
struct SeamCell {uint16_t own=noSector,neighbor=noSector,weight=0,flow=noSector;};
struct BakeStrip {int x=-1,y=0,width=0,height=0,sector=0;float low=0,high=0,scale=0,ax=0,ay=0,dx=0,dy=0,length=0;};
std::vector<SeamCell> seamCells;
std::vector<BakeStrip> bakeStrips;
std::vector<int> bakeOrder;
int mapWidth=32,mapHeight=64;float mapOrigin[2]={0,0},mapCell=4;
using AmbientDispatch=std::function<void(int,const std::function<void(int)> &)>;
using AmbientFlatWrite=std::function<void(size_t,bool,uint8_t)>;
using AmbientWallWrite=std::function<void(int,int,int,uint8_t)>;
#include "scene3d/ambient_sampling.inc"
#define sampleAmbientRegion sampleAmbientRegionOld
#include "original_ambient.inc"
#undef sampleAmbientRegion
}
BakeMap fixture(bool closed=false,bool outside=false) {
  BakeMap m; m.sectors={{0,128,outside,{}},{closed?192.f:48.f,192,true,{}}};
  auto line=[&](float ax,float ay,float bx,float by,int a,int b=-1){int i=m.lines.size();m.lines.push_back({ax,ay,bx,by,a,b});m.sectors[a].lines.push_back(i);if(b>=0)m.sectors[b].lines.push_back(i);};
  line(0,0,128,0,0);line(128,0,128,96,0);line(128,96,128,160,0,1);line(128,160,128,256,0);line(128,256,0,256,0);line(0,256,0,0,0);
  line(128,96,512,96,1);line(512,96,512,160,1);line(512,160,128,160,1);
  buildBakeLineTrees(m); return m;
}
float reference(const BakeMap& m,float y,float z){const float n[]={1,0,0};int hits=0;for(int i=0;i<32;i++)for(int j=0;j<128;j++){float d[3];cosineDirection(n,(i+.5f)/32,(j+.5f)/128,d);hits+=traceRay(m,0,.5f,y,z,d,INFINITY,SkyCeiling::escape);}return std::min(1.f,2.f*hits/4096);}
void metrics(bool outside){auto m=fixture(false,outside);auto closed=fixture(true,false);const float n[]={1,0,0};const auto dirs=wallSkyDirections(n);double avg[2]={},err[2]={},neighbor[2]={},ao=0,aoMax=0,maxjump[2]={};int count=0,edges=0;constexpr int W=30,H=15;float prev[2][H][W]={};
 for(int r=0;r<H;r++)for(int c=0;c<W;c++){float y=12+8*c,z=8+8*r;uint32_t seed=7919u+r*131u+c;auto a=gatherSkyAccess(m,true,0,.5f,y,z,n,seed);auto b=gatherWallSkyAccess(m,true,0,.5f,y,z,n,seed,dirs);assert(b==gatherWallSkyAccess(m,true,0,.5f,y,z,n,seed,dirs));assert(b[0]==gatherWallSkyAccess(m,true,0,.5f,y,z,n,seed+12345,dirs)[0]);auto shut=gatherWallSkyAccess(closed,true,0,.5f,y,z,n,seed,dirs);assert(shut[0]==0.f);assert(gatherWallSkyAccess(m,false,0,.5f,y,z,n,seed,dirs)==gatherSkyAccess(m,false,0,.5f,y,z,n,seed));float ref=reference(m,y,z);float v[]={a[0],b[0]};for(int j=0;j<2;j++){avg[j]+=v[j];err[j]+=std::abs(v[j]-ref);prev[j][r][c]=v[j];if(c){float d=std::abs(v[j]-prev[j][r][c-1]);neighbor[j]+=d;maxjump[j]=std::max<double>(maxjump[j],d);}if(r){float d=std::abs(v[j]-prev[j][r-1][c]);neighbor[j]+=d;maxjump[j]=std::max<double>(maxjump[j],d);}}edges+=(c>0)+(r>0);ao+=std::abs(a[1]-b[1]);aoMax=std::max<double>(aoMax,std::abs(a[1]-b[1]));assert(packSkyAccess(a[0],a[1])%16==packSkyAccess(b[0],b[1])%16);count++;}
 std::cout<<std::fixed<<std::setprecision(6)<<(outside?"OUTDOOR":"NARROW WINDOW")<<" samples="<<count<<" edges="<<edges<<" reference rays per sample=4096\n";for(int j=0;j<2;j++)std::cout<<(j?"coherent":"original")<<" mean="<<avg[j]/count<<" MAE="<<err[j]/count<<" neighbor="<<neighbor[j]/edges<<" maxjump="<<maxjump[j]<<'\n';std::cout<<"AO mean absolute delta="<<ao/count<<" max="<<aoMax<<"; packed AO equal\n";assert(neighbor[1]<neighbor[0]);assert(err[1]<err[0]);}
struct Result{std::vector<uint8_t> flat;std::vector<std::vector<uint8_t>> wall;};
Result bake(const BakeMap&m,bool old,bool partial,bool reverse,bool sky){Result r;r.flat.resize(mapWidth*mapHeight*2);r.wall.resize(bakeStrips.size());for(size_t i=0;i<bakeStrips.size();i++)r.wall[i].resize(bakeStrips[i].width*bakeStrips[i].height);
 std::vector<uint8_t> cells(mapWidth*mapHeight,ambientRelightBit),strips(bakeStrips.size(),ambientRelightBit),skyFlats={uint8_t(m.sectors[0].sky?2:0),2};if(partial){std::fill(cells.begin(),cells.end(),0);for(int y=4;y<=15;y++)for(int x=3;x<=12;x++)cells[y*mapWidth+x]=ambientRelightBit;strips[1]=0;}
 auto fn=old?sampleAmbientRegionOld:sampleAmbientRegion;fn(m,sky,skyFlats,partial?std::array<int,4>{3,4,12,15}:std::array<int,4>{0,0,mapWidth-1,mapHeight-1},partial?&cells:nullptr,partial?&strips:nullptr,[&](int n,const std::function<void(int)>&work){for(int i=0;i<n;i++)work(reverse?n-1-i:i);},[&](size_t i,bool ceil,uint8_t v){r.flat[2*i+ceil]=v;},[&](int i,int col,int row,uint8_t v){r.wall[i][row*bakeStrips[i].width+col]=v;});return r;}
int main(){metrics(false);metrics(true);
 {auto masked=fixture();const unsigned char opaque[]={0,255};masked.lines[2].mask={opaque,1,1,0,1,128,0,128};const float n[]={1,0,0};auto dirs=wallSkyDirections(n);for(int r=0;r<15;r++)for(int c=0;c<30;c++)assert(gatherWallSkyAccess(masked,true,0,.5f,12+8*c,8+8*r,n,7919u+r*131u+c,dirs)[0]==0.f);std::cout<<"PASS: opaque masked aperture blocks all 450 tested wall positions\n";}
seamCells.resize(mapWidth*mapHeight);for(auto&c:seamCells)c.own=0;for(float scale:{.25f,.125f,.0625f}){bakeStrips.clear();bakeOrder.clear();for(int i=0;i<4;i++){float length=i==3?1.f:256.f;float height=128;BakeStrip s;s.sector=0;s.low=0;s.high=height;s.scale=scale;s.ax=0;s.ay=0;s.dx=0;s.dy=1;s.length=length;s.width=int(std::ceil(length*scale))+1;s.height=int(std::ceil(height*scale))+1;bakeStrips.push_back(s);bakeOrder.push_back(i);}for(auto m:{fixture(),fixture(true),fixture(false,true)}){auto a=bake(m,true,false,false,true),b=bake(m,false,false,false,true),c=bake(m,false,true,true,true),d=bake(m,false,false,true,true);assert(b.flat==a.flat&&b.flat==d.flat&&b.wall==d.wall);for(size_t i=0;i<b.wall.size();i++)for(size_t j=0;j<b.wall[i].size();j++){assert((b.wall[i][j]&15)==(a.wall[i][j]&15));if(i!=1)assert(b.wall[i][j]==c.wall[i][j]);if(i<3)assert((b.wall[i][j]&240)==(b.wall[0][j]&240));if(!m.sectors[0].sky&&m.sectors[1].floor>=m.sectors[0].ceiling)assert((b.wall[i][j]&240)==0);}
 for(size_t i=0;i<bakeStrips.size();i++){const auto &st=bakeStrips[i];float along=std::clamp((st.width-.5f)/st.scale,.5f,st.length-.5f),z=std::min(st.low+(st.height-.5f)/st.scale,st.high);const float n[]={1,0,0};auto v=gatherWallSkyAccess(m,true,0,.5f,along,z,n,0,wallSkyDirections(n));assert((b.wall[i].back()&240)==(packSkyAccess(v[0],v[1])&240));}
 for(int y=4;y<=15;y++)for(int x=3;x<=12;x++)for(int j=0;j<2;j++)assert(b.flat[(y*mapWidth+x)*2+j]==c.flat[(y*mapWidth+x)*2+j]);auto e=bake(m,true,false,false,false),f=bake(m,false,false,false,false);assert(e.flat==f.flat&&e.wall==f.wall);}}
 std::cout<<"PASS: full/partial/reversed dispatch, 3 scales, 3 geometry states, AO packed byte equality, flat equality, coplanar identical sky, final anchor correctness and no-sky equality\n";
 auto m=fixture();const float n[]={1,0,0};const auto dirs=wallSkyDirections(n);volatile float sink=0;for(bool old:{true,false}){auto begin=std::chrono::steady_clock::now();for(int i=0;i<100;i++)for(int r=0;r<15;r++)for(int c=0;c<30;c++){auto a=old?gatherSkyAccess(m,true,0,.5,12+8*c,8+8*r,n,7919u+r*131+c):gatherWallSkyAccess(m,true,0,.5,12+8*c,8+8*r,n,7919u+r*131+c,dirs);sink+=a[0];}std::cout<<(old?"original":"coherent")<<" 45000 wall samples ms="<<std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count()<<'\n';}return 0;
}
