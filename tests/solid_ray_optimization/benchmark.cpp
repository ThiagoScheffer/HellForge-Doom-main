#include "map_world.h"
#include "solid_environment_ray_cache.h"
#include <chrono>
#include <iostream>
#include <algorithm>
using namespace lab;
static MapSource fixture(){MapRegion r;r.sector=0;r.floor=8;r.ceiling=128;Vec p[]={{0,0,0},{512,0,0},{512,512,0},{0,512,0}};for(int i=0;i<4;++i)r.edges.push_back({p[i],p[(i+1)%4],i});MapSource s;s.reset({r});return s;}
int main(){MapWorld legacy,adaptive;legacy.reset(fixture());adaptive.reset(fixture());legacy.setCellMask(true);adaptive.setCellMask(true);doom_solid_ray::EnvironmentCache<8192> cache;volatile float sink=0;using P=MapWorld::RayPolicy;
 auto pass=[&](int mode,int count){for(int j=0;j<count;++j){adaptive.beginRayBatch();for(int y=0;y<8;++y)for(int x=0;x<8;++x){float px=x*64+32,py=y*64+32;auto ray=[&](MapWorld& w,P p){Hit h{};return w.ray({px,py,40},{0,0,-1},40,h,p)?h.distance/40:1.f;};if(mode==0)sink+=ray(legacy,P::Legacy);else if(mode==1)sink+=ray(adaptive,P::Adaptive);else{bool hit;sink+=cache.query(adaptive.geometryRevision(),{px,py,40,0,0,-40},[&]{return ray(adaptive,P::Adaptive);},hit);}}}};
 pass(0,1);pass(1,20);pass(2,1);std::cout<<"warm_mesh_tiles="<<adaptive.rayMeshStats().tiles<<'\n';for(int mode=0;mode<3;++mode){double times[5];for(auto& t:times){auto begin=std::chrono::steady_clock::now();pass(mode,100);t=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count();}std::sort(times,times+5);std::cout<<mode<<" median_ms="<<times[2]<<'\n';}std::cout<<"checksum="<<sink<<'\n';}
