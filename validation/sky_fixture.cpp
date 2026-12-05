#include "sky_access.h"
#include <cassert>
#include <iostream>
#include <iomanip>
#include <numeric>
using namespace doom3d;
BakeMap fixture(bool closed=false) {
  BakeMap m; m.sectors={{0,128,false,{}},{closed?192.f:48.f,192,true,{}}};
  auto line=[&](float ax,float ay,float bx,float by,int a,int b=-1){int i=m.lines.size();m.lines.push_back({ax,ay,bx,by,a,b});m.sectors[a].lines.push_back(i);if(b>=0)m.sectors[b].lines.push_back(i);};
  line(0,0,128,0,0);line(128,0,128,96,0);line(128,96,128,160,0,1);line(128,160,128,256,0);line(128,256,0,256,0);line(0,256,0,0,0);
  line(128,96,512,96,1);line(512,96,512,160,1);line(512,160,128,160,1);
  buildBakeLineTrees(m); return m;
}
float reference(const BakeMap& m,float y,float z){const float n[]={1,0,0};int hits=0;for(int i=0;i<32;i++)for(int j=0;j<128;j++){float d[3];cosineDirection(n,(i+.5f)/32,(j+.5f)/128,d);hits+=traceRay(m,0,.5f,y,z,d,INFINITY,SkyCeiling::escape);}return 2.f*hits/4096;}
int main(){auto m=fixture();auto closed=fixture(true);const float n[]={1,0,0};double avg[2]={},err[2]={},neighbor[2]={},ao=0,aoMax=0,maxjump[2]={};int count=0,edges=0;constexpr int W=30,H=15;float prev[2][H][W]={};
 for(int r=0;r<H;r++)for(int c=0;c<W;c++){float y=12+8*c,z=8+8*r;auto a=gatherSkyAccess(m,true,0,.5f,y,z,n,7919u+r*131u+c);auto b=gatherSkyAccess(m,true,0,.5f,y,z,n,7919u);assert(a==gatherSkyAccess(m,true,0,.5f,y,z,n,7919u+r*131u+c));auto shut=gatherSkyAccess(closed,true,0,.5f,y,z,n,7919u+r*131u+c);assert(shut[0]==0.f);float ref=reference(m,y,z);float v[]={a[0],b[0]};for(int j=0;j<2;j++){avg[j]+=v[j];err[j]+=std::abs(v[j]-ref);prev[j][r][c]=v[j];if(c){float d=std::abs(v[j]-prev[j][r][c-1]);neighbor[j]+=d;maxjump[j]=std::max<double>(maxjump[j],d);}if(r){float d=std::abs(v[j]-prev[j][r-1][c]);neighbor[j]+=d;maxjump[j]=std::max<double>(maxjump[j],d);}}edges+=(c>0)+(r>0);ao+=std::abs(a[1]-b[1]);aoMax=std::max<double>(aoMax,std::abs(a[1]-b[1]));count++;}
 std::cout<<std::fixed<<std::setprecision(6)<<"samples="<<count<<" edges="<<edges<<" diagnostic_reference_rays_per_sample=4096\n";for(int j=0;j<2;j++)std::cout<<(j?"stable_seed":"original_seed")<<" mean="<<avg[j]/count<<" mean_abs_error_vs_dense="<<err[j]/count<<" mean_neighbor_delta="<<neighbor[j]/edges<<" max_neighbor_delta="<<maxjump[j]<<'\n';std::cout<<"AO mean abs delta="<<ao/count<<" max="<<aoMax<<"\n";
 std::cout<<"Determinism and closed aperture zero visibility: PASS\n";
}
