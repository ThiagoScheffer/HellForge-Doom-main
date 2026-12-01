#include "../platform/sky_cycle_rules.h"
#include "../platform/atmospheric_skylight.h"
#include <cstdio>
#include <cstdlib>
using namespace doom_cycle;
using namespace doom3d;
void check(bool v){if(!v)std::abort();}
int main(){
 unsigned clouds=0,clear=0,overcast=0,anchors=0,epochs=0;
 for(uint32_t seed=0;seed<1000;++seed) {
  float last=fairCloud(0,seed);
  for(int n=0;n<=1600;++n){
   double t=n*.5;float v=fairCloud(t,seed);
   check(v>=0&&v<=1&&std::abs(v-last)<.008f);
   check(v==fairCloud(t,seed));
   if(v<.08f)++clear;
   if(v>.85f){++overcast;check(celestialBeamTransmission(1,true,v)==0);}
   last=v;++clouds;
  }
 }
 check(clear>100000&&overcast>100000);
 for(int e=0;e<8;++e)for(int hour=0;hour<24;++hour)for(int model=0;model<3;++model)for(int preset=0;preset<3;++preset){
  auto env=Environment(e);auto state=evaluate(true,env,hour*3600.,model);
  check(referencePreset(preset,automaticClouds(env))==(automaticClouds(env)?1:preset));
  check(referencePreset(preset,false)==preset);
  check(twilight(state)>=0&&twilight(state)<=1);
 }
 for(uint32_t seed=0;seed<1000;++seed){
  std::vector<int> crest(1024);
  for(int i=0;i<1024;++i)crest[i]=16+int(random01(seed+uint32_t(i)*0x9e3779b9u)*73);
  int center=100+int(seed%800);
  for(int d=-30;d<=30;++d)crest[center+d]=72;
  const auto a=duskAnchor(crest,128,0);
  constexpr float pi=3.14159265358979323846f;
  int x=int(std::lround(-a[0]*1024/(2*pi)-.5f));
  check(x>=0&&x<1024);
  int half=int(std::ceil(1024*5.f/360.f));
  int row=128;
  for(int d=-half;d<=half;++d)row=std::min(row,crest[(x+d+1024)%1024]);
  check(row>=72);
  check(a[1]>=std::atan((.70f-row/128.f)/.68f)+5.99f*pi/180.f);
  check(a[1]>=20.f*pi/180.f&&a[1]<.9f);++anchors;
 }
 for(int cloud=0;cloud<=100;++cloud){
  int prev=probeEpoch(true,1,cloud*.01f);
  for(int i=1000;i>=0;--i){
   int now=probeEpoch(true,i*.001f,cloud*.01f,prev);
   check(now>=0&&now<=44&&now/5<=prev/5);
   if(i<=20)check(now/5==0);
   prev=now;++epochs;
  }
 }
 int stable=probeEpoch(true,.5f,.5f);
 for(int n=0;n<10000;++n){int k=probeEpoch(true,.5f+((n%2)?-.02f:.02f),.5f+((n%2)?-.03f:.03f),stable);check(k==stable);++epochs;}
 check(probeEpoch(false,0,0,stable)==-1);
 check(probeEpoch(true,0,0,44)==0);
 constexpr float deg=180.f/3.14159265358979323846f;
 float p=2*deg*marsAngularRadius(Environment::Phobos),d=2*deg*marsAngularRadius(Environment::Deimos);
 check(p>42.3f&&p<42.5f&&d>16.5f&&d<16.7f);
 for(int e=0;e<8;++e)if(e!=int(Environment::Phobos)&&e!=int(Environment::Deimos))check(marsAngularRadius(Environment(e))==0);
 std::printf("%u fair-cloud samples (%u clear, %u overcast); %u terrain anchors; %u probe epochs; Mars %.3f / %.3f degrees\n",clouds,clear,overcast,anchors,epochs,p,d);
}
