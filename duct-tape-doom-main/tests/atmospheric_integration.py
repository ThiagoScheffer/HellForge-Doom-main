"""Compile the exact runtime lighting/transmission functions in an isolated fixture.
This does not compile the whole renderer or replace its local gameplay tests.
Run from the repository root: python tests/atmospheric_integration.py
"""
from pathlib import Path
import os, subprocess, tempfile
root=Path(__file__).resolve().parents[1]
def function(file,signature):
    text=(root/file).read_text();start=text.index(signature);body=text.index('{',start);depth=0
    for i in range(body,len(text)):
        if text[i]=='{':depth+=1
        if text[i]=='}':
            depth-=1
            if depth==0:return text[start:i+1]
    raise RuntimeError(signature)
source='''#include "platform/lighting_model.h"
#include "platform/atmospheric_cycle.h"
#include "platform/sky_cycle_rules.h"
#include "platform/sky_polish_rules.h"
#include "platform/atmospheric_skylight.h"
#include <vector>
#include <cstdio>
#include <cstdlib>
using namespace doom3d;
struct sector_t {int ceilingpic, lightlevel;};
sector_t sectors[]={{1,180},{0,180}};int skyflatnum=1,numsectors=2;
struct Settings {int sun=1,model=0;} settings;
int effectiveLightingModel(Settings s){return s.model;}
int lampLightLevel(const sector_t *s){return s->lightlevel;}
struct Mood{float outdoor=.55f;};Mood levelMood(){return {};}
std::vector<float> lampDrop={.05f,.1f},shotDim={1.f,1.f};bool bakedLightsActive=true;
CelestialSource activeCelestial=CelestialSource::Sun;
bool cycleReference=false,weatherActive=false;
bool dynamicWeatherAllowed(){return weatherActive;}
doom_cycle::State cycleFrame{};doom_cycle::Environment cycleEnvironment=doom_cycle::Environment::Phobos;float dynamicCloudNow=0.f,sunWeatherFactor=1.f,rainNow=0.f,stormCurtainNow=0.f;
int activeSolarVariant=0;
float fairCloudNow=0.f;
float atmosphericCloudCoverage(){return std::max(weatherActive?dynamicCloudNow:0.f,fairCloudNow);}
'''+function('platform/scene3d/weather.cpp','float liveStormCoverage()')+'\n'+function('platform/scene3d/map.cpp','float lighting(const sector_t *sector')+'\n'+function('platform/scene3d/bake_sun.cpp','float liveCelestialTransmission()')+'''
static void check(bool ok){if(!ok)std::abort();}
static bool near(float a,float b){return std::abs(a-b)<1.e-6f;}
int main(){unsigned count=0;
 for(int model=0;model<3;++model)for(int source=0;source<4;++source)for(int variant=0;variant<3;++variant){
   settings.model=model;activeCelestial=CelestialSource(source);activeSolarVariant=variant;
   for(int sun=0;sun<=1;++sun)for(int r=0;r<=10;++r){
     settings.sun=sun;cycleReference=false;cycleFrame={};weatherActive=false;fairCloudNow=0.f;
     rainNow=r/10.f;stormCurtainNow=(10-r)/10.f;sunWeatherFactor=.35f+.065f*r;
     const float legacySun=celestialBeamTransmission(sunWeatherFactor,source==0&&variant!=0,brownClearStorm(rainNow,stormCurtainNow));
     check(near(liveCelestialTransmission(),legacySun));
     const float base=180/255.f-.05f;
     const float legacyOutdoor=sun?std::clamp(base*.55f*celestialProfile(activeCelestial).ambient,.12f,1.f):.12f;
     check(near(lighting(sectors,false,true,true),legacyOutdoor));
     const float indoors=lighting(sectors+1,false,true,true);
     cycleReference=true;const float reference=lighting(sectors,false,true,false);
     for(int t=0;t<86400;t+=3600){
        cycleFrame=doom_cycle::evaluate(true,source>=2?doom_cycle::Environment::Inferno:doom_cycle::Environment::Phobos,t,model);
        weatherActive=true;dynamicCloudNow=r/10.f;
        check(near(lighting(sectors,false,true,false),reference));
        check(near(lighting(sectors+1,false,true,true),indoors));
        check(lighting(sectors,true,true,true)==1.f);
        const float wanted=sun?reference*cycleFrame.ambient*doom_cycle::weatherAmbient(dynamicCloudNow):reference;
        check(near(lighting(sectors,false,true,true),wanted));
        check(near(liveCelestialTransmission(),celestialBeamTransmission(sunWeatherFactor,source==0,doom_cycle::coverage(dynamicCloudNow,rainNow,stormCurtainNow))*cycleFrame.energy));
        weatherActive=false;fairCloudNow=r/10.f;
        check(near(lighting(sectors,false,true,true),wanted));
        check(near(lighting(sectors,false,true,false),reference));
        check(near(liveCelestialTransmission(),celestialBeamTransmission(sunWeatherFactor,source==0,doom_cycle::coverage(fairCloudNow,rainNow,stormCurtainNow))*cycleFrame.energy));
        fairCloudNow=0.f;
        ++count;
     }
   }
 }
 unsigned lunar=0;
 for(int model=0;model<3;++model)for(int env=1;env<8;++env)for(int r=0;r<=10;++r){
   settings.sun=1;settings.model=model;cycleReference=true;activeCelestial=doom_cycle::hell(doom_cycle::Environment(env))?CelestialSource::Eclipse:CelestialSource::Sun;
   cycleEnvironment=doom_cycle::Environment(env);activeSolarVariant=doom_cycle::automaticClouds(cycleEnvironment)?1:0;weatherActive=true;dynamicCloudNow=r/10.f;fairCloudNow=0;rainNow=r/10.f;stormCurtainNow=0;sunWeatherFactor=.35f+.065f*r;
   const float reference=lighting(sectors,false,true,false), indoor=lighting(sectors+1,false,true,true);
   for(int hour=0;hour<24;++hour){
     cycleFrame=doom_cycle::evaluate(true,cycleEnvironment,hour*3600.,model);
     doom_cycle::applyMoon(cycleFrame,cycleEnvironment,true);
     check(near(lighting(sectors,false,true,false),reference));
     check(near(lighting(sectors+1,false,true,true),indoor));
     const float expected=celestialBeamTransmission(sunWeatherFactor,activeCelestial==CelestialSource::Sun,doom_cycle::coverage(dynamicCloudNow,rainNow,stormCurtainNow))*cycleFrame.energy;
     check(near(liveCelestialTransmission(),expected));
     if(hour==0&&!doom_cycle::hell(cycleEnvironment)&&r==0)check(near(liveCelestialTransmission(),.35f*.28f));
     ++lunar;
   }
 }
 std::printf("%u production ambient/transmission combinations; %u lunar combinations passed\\n",count,lunar);
}
'''
with tempfile.TemporaryDirectory() as d:
    p=Path(d);(p/'test.cpp').write_text(source)
    for opts in (['-O2','-Wall','-Wextra','-Werror'],['-O1','-fsanitize=undefined','-fno-sanitize-recover=all']):
        subprocess.run([os.getenv('CXX','g++'),'-std=c++17',*opts,'-I',str(root),str(p/'test.cpp'),'-o',str(p/'test')],check=True)
        subprocess.run([str(p/'test')],check=True)
