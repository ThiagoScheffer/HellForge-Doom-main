"""Compile production sky selector and probe planner with bounded fixtures."""
from pathlib import Path
import subprocess,tempfile,os
root=Path(__file__).resolve().parents[1]
def func(file,signature):
 s=(root/file).read_text();start=s.index(signature);a=s.index('{',start);depth=0
 for i in range(a,len(s)):
  if s[i]=='{':depth+=1
  if s[i]=='}':
   depth-=1
   if depth==0:return s[start:i+1]
 raise RuntimeError(signature)
s=r'''
#include "platform/sky_cycle_rules.h"
#include "platform/sky_polish_rules.h"
#include "platform/atmospheric_skylight.h"
#include <cstdio>
#include <cstdlib>
using namespace doom3d;
struct Image{doom_cycle::Environment env;};
struct Settings{int doom2DeepSky=1,immersiveSky=1,marsSky=0,sun=1,sunDisc=1,moonlight=0;};Settings settings;
Image primary{doom_cycle::Environment::Phobos};int skytexture=0;Image&wallImage(int){return primary;}
doom_cycle::Environment atmosphericEnvironment(const Image &sky){return sky.env;}
doom_cycle::Environment cycleEnvironment=doom_cycle::Environment::Phobos;
doom_cycle::State cycleFrame{};bool cycleReference=false;
CelestialSource activeCelestial=CelestialSource::Sun;
int manual=0;int brownSkyVariantFor(const Image&){return manual;}
float storm=0;float liveStormCoverage(){return storm;}
float dynamicCloudNow=0,fairCloudNow=0;bool weatherActive=false;bool dynamicWeatherAllowed(){return weatherActive;}
bool atmosphericOpticsActive(){return cycleFrame.active||weatherActive;}
'''
for f in ['float atmosphericCloudCoverage()','bool automaticCloudSky(const Image &sky)','float atmosphericTwilight(const Image &sky)','std::array<float,3> marsSkyOptics(const Image &sky)']:
 s+=func('platform/scene3d/scene.cpp',f)+'\n'
s+=r'''
struct Uniforms{float effects[4]={};};
std::vector<int> glassCaptures,glassProbes(11);bool glassReady(){return true;}
unsigned lightBakeSerial=0,settingsSerial=0,glassProbeSerial=0;
int bounceKey=0,ambientKey=0,flowKey=0;bool sunBaked=true,pending=false;
bool bakesPending(){return pending;}bool loadingOnThisThread(){return false;}
uint32_t hash32(uint32_t x){return doom_cycle::hash(x);}
static int captureKey=-1,captureAtmosphere=-2;static std::vector<char> captured;
'''+func('platform/scene3d/windows.cpp','bool planGlassCaptures(const Uniforms &camera)')+r'''
void check(bool v){if(!v)std::abort();}
int main(){unsigned gates=0;
 for(int e=0;e<8;++e)for(int art=0;art<8;++art)for(int enabled=0;enabled<=1;++enabled)for(int moon=0;moon<=1;++moon)for(int sun=0;sun<=1;++sun)for(int hour=0;hour<24;++hour){
  using E=doom_cycle::Environment;primary.env=E(e);cycleEnvironment=E(e);Image sky{E(art)};
  cycleReference=enabled;cycleFrame=doom_cycle::evaluate(enabled,E(e),hour*3600.,0);
  settings.marsSky=1;settings.sun=sun;settings.moonlight=moon;storm=0;
  check(automaticCloudSky(sky)==(enabled&&e==art&&doom_cycle::automaticClouds(E(e))));
  auto m=marsSkyOptics(sky);bool wanted=e==art&&(e==int(E::Phobos)||e==int(E::Deimos))&&sun&&(!moon||enabled);
  check((m[0]>0)==wanted);if(wanted){check(m[1]==1.f);storm=1;check(marsSkyOptics(sky)[1]==0);}
  ++gates;
 }
 Uniforms view;settings={};cycleFrame=doom_cycle::evaluate(true,doom_cycle::Environment::Phobos,43200,0);storm=0;
 check(planGlassCaptures(view)&&glassCaptures.size()==4);check(planGlassCaptures(view)&&glassCaptures.size()==4);check(planGlassCaptures(view)&&glassCaptures.size()==3);check(!planGlassCaptures(view));
 for(char c:captured)check(c);
 cycleFrame=doom_cycle::evaluate(true,doom_cycle::Environment::Phobos,0,0);pending=true;
 check(!planGlassCaptures(view));for(char c:captured)check(!c);
 pending=false;check(planGlassCaptures(view));check(glassCaptures.size()==4);
 for(int i=0;i<11;++i)check(bool(captured[i])==(i<4));
 check(planGlassCaptures(view));check(planGlassCaptures(view));check(!planGlassCaptures(view));
 storm=.9;check(planGlassCaptures(view));check(glassCaptures.size()==4);
 cycleFrame={};storm=0;check(planGlassCaptures(view));check(captureAtmosphere==-1);
 std::printf("%u production sky/Mars gates and probe invalidation/budget scenarios passed\n",gates);
}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d);(p/'test.cpp').write_text(s)
 for flags in (['-O2','-Wall','-Wextra','-Werror'],['-O1','-fsanitize=undefined','-fno-sanitize-recover=all']):
  subprocess.run([os.getenv('CXX','g++'),'-std=c++17',*flags,'-I',str(root),str(p/'test.cpp'),'-o',str(p/'test')],check=True)
  subprocess.run([str(p/'test')],check=True)
