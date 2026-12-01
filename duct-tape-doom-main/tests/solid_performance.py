#!/usr/bin/env python3
"""Standalone regression tests of production adapter functions.
No SDL/GPU or MapWorld source required. Real cache/frustum and extracted C/C++
functions are used; geometry and engine state are intentionally mocked.
"""
import os, re, subprocess, tempfile
from pathlib import Path
root=Path(__file__).resolve().parents[1]
platform=root/'platform'; native=root/'linuxdoom-1.10'
cc=os.environ.get('CC','gcc'); cxx=os.environ.get('CXX','g++')
def fn(s,name):
    # Signatures in these translation units include multiline C declarations.
    m=re.search(r'(?m)^(?:static )?(?:[\w:*]+\s+)+\**'+re.escape(name)+r'\s*\([^;{}]*\)\s*\{',s)
    assert m,name
    depth=1;i=m.end()
    while depth:
        depth+=(s[i]=='{')-(s[i]=='}');i+=1
    return s[m.start():i]
def join(s,*names):return '\n'.join(fn(s,n) for n in names)
enemy=(native/'p_enemy.c').read_text(); runtime=(platform/'solid_runtime.cpp').read_text()
windows=(platform/'scene3d/windows.cpp').read_text(); lights=(platform/'scene3d/lights.cpp').read_text()
internal=(platform/'scene3d/internal.h').read_text()
look_type=enemy[enemy.index('typedef struct {'):enemy.index('} look_sight_t;')+len('} look_sight_t;')]
cache_test=r'''
#include <cassert>
#include <cstdio>
#include <cstdint>
#include <random>
#include <unordered_set>
#include "solid_sight_result_cache.h"
using Cache=doom_solid_sight::NegativeCache<int32_t,16384>;
static Cache cache;
static Cache::Key key(int x){return {x*31,x^123,x%39,56,x*7,x*3,0,48};}
int main(){
 std::mt19937 rng(42);std::unordered_set<int> live;
 for(auto capacity:{16384u,32768u,65536u}){
  cache.setCapacity(capacity);cache.reset();live.clear();assert(cache.activeCapacity()==capacity);
  for(int i=0;i<200000;++i){int k=int(rng()%40000);
   if(i%211==0){cache.invalidate();live.clear();auto generation=cache.generationChanges();for(int j=0;j<8;++j)cache.invalidate();assert(cache.generationChanges()==generation);}
   if(cache.contains(key(k)))assert(live.count(k));
   if(rng()%3){cache.remember(key(k));live.insert(k);assert(cache.contains(key(k)));}
  }
 }
 cache.reset();cache.remember(key(17));cache.setCapacity(16384);assert(!cache.contains(key(17)));cache.remember(key(17));cache.setCapacity(65536);assert(!cache.contains(key(17)));
 cache.setCapacity(12345);assert(cache.activeCapacity()==65536);
 printf("PASS cache: 600000 randomized operations, three capacities, no stale hits; sizeof=%zu bytes\n",sizeof(cache));
}
'''
native_test=r'''
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "doomstat.h"
#include "p_local.h"
#include "r_state.h"
#include "r_main.h"
#include "m_argv.h"
#include "monster_wake_audit.h"
boolean netgame,deathmatch,demoplayback,demorecording;
int consoleplayer;
player_t players[MAXPLAYERS];boolean playeringame[MAXPLAYERS];
fixed_t viewx,viewy;
static int mapped,disabled,visible,stealth,unseen,queries;
static angle_t bearing;
int M_CheckParm(char *s){return disabled&&strcmp(s,"-nosolidsightfov")==0;}
int SV_MapMode(void){return mapped;}
boolean P_AmbushSightReuseActive(void){return !disabled&&!netgame&&!demoplayback&&!demorecording;}
angle_t R_PointToAngle2(fixed_t x,fixed_t y,fixed_t xx,fixed_t yy){(void)xx;(void)yy;viewx=x;viewy=y;return bearing;}
boolean P_Unseen(mobj_t *m){(void)m;return unseen;}
static boolean P_StealthBlocks(const mobj_t *m){(void)m;return stealth;}
boolean P_CheckSight(mobj_t *a,mobj_t *b){(void)a;(void)b;++queries;return visible;}
static int illuminated(const mobj_t *a){(void)a;return 1;}
int (*R_FlashlightIlluminates)(const mobj_t*)=illuminated;
'''+look_type+'\n'+fn((native/'p_maputl.c').read_text(),'P_AproxDistance')+'\n'+join(enemy,'P_RememberFalse','P_AISight','P_LookBehind','P_LookForPlayersImpl','P_FlashlightAwarenessTarget')+r'''
int main(void){
 mobj_t a={0},b={0};subsector_t sub={0};sector_t sector={0};mobjinfo_t info={0};
 a.subsector=b.subsector=&sub;sub.sector=&sector;a.health=b.health=100;a.info=&info;a.flags=MF_COUNTKILL|MF_SHOOTABLE;b.flags=MF_SHOOTABLE;info.seestate=1;
 players[0].mo=&b;players[0].health=100;players[0].playerstate=PST_LIVE;playeringame[0]=true;
 const angle_t angles[]={0,ANG90-1,ANG90,ANG90+1,ANG180,ANG270-1,ANG270,ANG270+1,0xffffffffu};
 int cases=0,avoided=0;
 for(int i=0;i<9;i++)for(int j=0;j<9;j++)for(int k=0;k<5;k++)for(int mask=0;mask<32;mask++)for(int look=0;look<4;look++){
  a.angle=angles[i];bearing=angles[j];b.x=(k==0?0:k==1?MELEERANGE-1:k==2?MELEERANGE:k==3?MELEERANGE+1:128*FRACUNIT);
  visible=mask&1;stealth=(mask>>1)&1;unseen=(mask>>2)&1;boolean around=(mask>>3)&1;players[0].health=(mask&16)?0:100;
  mapped=0;a.lastlook=look;a.target=NULL;queries=0;boolean old=P_LookForPlayersImpl(&a,around,NULL);int oldLook=a.lastlook,oldCalls=queries;mobj_t *oldTarget=a.target;
  mapped=1;a.lastlook=look;a.target=NULL;queries=0;boolean result=P_LookForPlayersImpl(&a,around,NULL);
  assert(result==old&&a.lastlook==oldLook&&a.target==oldTarget&&queries<=oldCalls);avoided+=oldCalls-queries;++cases;
 }
 players[0].health=100;stealth=unseen=0;visible=0;a.angle=0;bearing=ANG180;b.x=128*FRACUNIT;queries=0;a.lastlook=0;a.target=NULL;
 assert(!P_LookForPlayersImpl(&a,false,NULL)&&queries==0);disabled=1;a.lastlook=0;assert(!P_LookForPlayersImpl(&a,false,NULL)&&queries>0);disabled=0;
 a.x=INT32_MIN;b.x=INT32_MAX;assert(!P_LookBehind(&a,&b,true));a.x=0;b.x=FRACUNIT;bearing=0;
 look_sight_t failed={0};queries=0;assert(!P_FlashlightAwarenessTarget(&a,NULL,&failed));assert(failed.actor==&a&&failed.target==&b&&queries==1);
 a.lastlook=0;a.target=NULL;assert(!P_LookForPlayersImpl(&a,false,&failed)&&queries==1);
 b.x++;a.lastlook=0;assert(!P_LookForPlayersImpl(&a,false,&failed)&&queries>1);
 printf("PASS native: %d acquisition combinations, %d avoided synthetic LOS requests; same-action flashlight reuse\n",cases,avoided);
}
'''
ray_globals=runtime[runtime.index('struct SolidRayWork {'):runtime.index('static SolidSightResults solidSightResults;')]
ray_test=r'''
#include <algorithm>
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <initializer_list>
using fixed_t=int32_t;constexpr int FRACUNIT=65536;
struct mobj_t {fixed_t x,y,z,height;};
namespace lab {struct Vec {float x,y,z;Vec operator*(float v)const{return{x*v,y*v,z*v};}};float length(Vec v){return std::sqrt(v.x*v.x+v.y*v.y+v.z*v.z);}struct Hit{Vec point,normal;float distance;};}
struct Map{struct Stats{uint64_t misses=0,evictions=0;};Stats stats;int calls=0,successAt=9;bool cold=true;
 Stats rayMeshStats(){return stats;}
 bool ray(lab::Vec,lab::Vec,float distance,lab::Hit &hit,bool){++calls;if(cold)++stats.misses;hit.distance=distance*.5f;hit.point={1,2,3};hit.normal={0,0,1};return calls!=successAt;}}mapWorld;
struct Scene {bool ray(lab::Vec,lab::Vec,float distance,lab::Hit& hit,int &owner){hit.distance=distance*.5f;owner=3;return true;}}scene;
static bool mapped=true,active=true,profiling=true;int gametic=0;
int SV_MapMode(){return mapped;}int SV_Active(){return active;}int M_CheckParm(char *s){return profiling&&s[8]=='s'&&s[9]=='o';}
'''+ray_globals+'\n'+join(runtime,'unit','solidTraceActive','solidTrace','solidSightUncached')+r'''
int main(){mobj_t a{0,0,0,56*FRACUNIT},b{100*FRACUNIT,0,0,56*FRACUNIT};
 for(int i=1;i<=4;i++){mapWorld.calls=0;mapWorld.successAt=i;assert(solidSightUncached(&a,&b,true)==(i<=3));assert(mapWorld.calls==std::min(i,3));}
 auto cold=solidRayWork.cold;mapWorld.cold=false;mapWorld.calls=0;mapWorld.successAt=9;assert(!solidSightUncached(&a,&b,true));assert(solidRayWork.cold==cold&&solidRayWork.warm==3);
 active=false;assert(solidTrace(0,0,0,100,0,0,nullptr,nullptr,true)==1);active=true;
 float point[6];int owner=-1;assert(solidTrace(0,0,0,100,0,0,point,&owner,true)==.5f&&owner==0&&point[0]==1);assert(solidRayWork.warm==3);
 mapped=false;assert(solidTrace(0,0,0,100,0,0,nullptr,&owner,true)==.5f&&owner==3);
 printf("PASS ray adapter: three samples, early success, cold/warm attribution, public trace and scene fallback\n");}
'''
# Exact glass scheduler and mirror selection, using the actual frustum and clock epoch.
mirror_globals=windows[windows.index('static float lastPlane[4];'):windows.index('static void chooseMirror')]
probe_globals=windows[windows.index('static int captureKey='):windows.index('bool planGlassCaptures(')]
mirror=fn(windows,'chooseMirror'); reference=mirror.replace('chooseMirror(', 'chooseMirrorReference(').replace('        if(angle>=best&&(!same||angle>=kept))continue;\n','')
glass_test=r'''
#include <cassert>
#include <cstdio>
#include <random>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include "scene3d.h"
#include "sky_cycle_rules.h"
#include "world_frustum.h"
using namespace doom3d;
namespace doom3d {Settings settings;bool glassMirrorActive=false;float glassMirrorPlane[4]={},glassMirrorFade=1;std::vector<GlassProbe> glassProbes;std::vector<int> glassCaptures;unsigned glassProbeSerial=1,settingsSerial=1;}
struct sector_t{};static sector_t sectors[2];struct Line{sector_t *frontsector,*backsector;};static Line lines[256];
struct GlassPane{int line,frame,outer,inner;float ax,ay,bx,by;uint32_t seed;bool broken=false,detached=false;int probe[2]={-1,-1};float shift=0;int hits=0,fractureAt=0,fractureEnd=-1;};
static std::vector<GlassPane> panes;static int leveltime=0;
static bool ready=true,pending=false,loading=false,sunBaked=true;static unsigned lightBakeSerial=1;static int bounceKey=2,ambientKey=3,flowKey=4,skytexture=5;
doom3d::Profile doom3d::profile{};static doom_cycle::State cycleFrame;static float coverage=0;
bool doom3d::atmosphericOpticsActive(){return cycleFrame.active;}static float liveStormCoverage(){return coverage;}
static bool glassReady(){return ready&&settings.windowGlass;}static bool bakesPending(){return pending;}static bool loadingOnThisThread(){return loading;}
static void paneHeights(const GlassPane&,float &bottom,float &top){bottom=0;top=128;}
static uint64_t SDL_GetTicksNS(){return 1234567890u;}
struct WallHit{};static int wallChecks=0;
static bool firstSolidWall(float,float,float,float dx,float dy,float,float,WallHit&){++wallChecks;return dx>.13f&&dy<.55f;}
'''+fn(internal,'hash32')+'\n'+mirror_globals+mirror+'\n'+reference+'\n'+probe_globals+fn(windows,'planGlassCaptures')+r'''
static Uniforms camera(float x,float y,float dir){Uniforms c{};c.eye[0]=x;c.eye[1]=y;c.eye[2]=64;c.forward[1]=dir;c.right[0]=dir;c.up[2]=1;c.projection[0]=c.projection[1]=1;c.projection[2]=.1f;return c;}
static void pane(float x,float y,int id){GlassPane p{};p.line=int(panes.size());p.outer=0;p.inner=1;p.ax=x-16;p.bx=x+16;p.ay=p.by=y;p.probe[0]=id;p.probe[1]=id+1;lines[p.line]={&sectors[0],&sectors[1]};panes.push_back(p);}
int main(){settings.windowGlass=settings.glassReflections=1;glassProbes.resize(16);cycleFrame.active=true;cycleFrame.day=1;
 pane(0,100,0);pane(0,200,2);pane(0,-100,4);pane(0,2000,6);pane(2000,100,8);pane(0,50,10);panes.back().detached=true;
 auto c=camera(0,0,1);assert(planGlassCaptures(c)&&glassCaptures==std::vector<int>{0});assert(planGlassCaptures(c)&&glassCaptures==std::vector<int>{2});assert(!planGlassCaptures(c));
 settings.glassReflections=0;assert(!planGlassCaptures(c)&&captured.empty()&&!glassMirrorActive);settings.glassReflections=1;assert(planGlassCaptures(c)&&glassCaptures[0]==0);
 cycleFrame.day=0;pending=true;assert(!planGlassCaptures(c)&&std::count(captured.begin(),captured.end(),1)==0);pending=false;assert(planGlassCaptures(c)&&glassCaptures[0]==0);
 c=camera(0,150,-1);assert(planGlassCaptures(c)&&glassCaptures[0]==1);profile.skip=I_RENDER3D_SKIP_REFLECTIONS;assert(!planGlassCaptures(c)&&!glassMirrorActive);profile.skip=0;
 std::mt19937 rng(441);int before=0,after=0;
 for(int i=0;i<1000;++i){panes.clear();for(int j=0;j<64;++j)pane(float(int(rng()%1200)-600),float(int(rng()%1400)-200),0);
  c=camera(0,0,1);lastActive=false;wallChecks=0;chooseMirrorReference(c);before+=wallChecks;bool active=glassMirrorActive;float plane[4];std::copy(glassMirrorPlane,glassMirrorPlane+4,plane);
  lastActive=false;wallChecks=0;chooseMirror(c);after+=wallChecks;assert(active==glassMirrorActive&&(!active||std::equal(plane,plane+4,glassMirrorPlane)));
 }
 assert(after<=before);printf("PASS glass: demand, side, toggle, clock/pending-bake invalidation; 1000 mirror fixtures, wall tests %d -> %d\n",before,after);
}
'''
light_test=r'''
#include <cassert>
#include <cstdio>
#include <cstdint>
#include "bake_cache_key.h"
struct mobj_t {struct {int x,y,type,angle;}spawnpoint;int type,x,y;struct Info{int spawnstate;}*info;};
struct state_t{int tics,nextstate;};state_t states[2]={{4,1},{-1,1}};
constexpr int flickerGroups=16;int lampGroupCount=0;
'''+fn(internal,'hash32')+'\n'+fn(lights,'flickerGroup')+r'''
int main(){mobj_t::Info info{0};mobj_t a{},b{};a.info=b.info=&info;int cases=0;
 for(int g=0;g<16;g++){lampGroupCount=g;for(int i=0;i<4096;i++){a.spawnpoint={i,-i,i%43,i%360};a.type=i%17;b=a;b.x=100;b.y=200;
  int group=flickerGroup(a);assert(group==flickerGroup(b));assert(g==15?group==0:group>g&&group<16);
  doom3d::BakeKeyHash x,y;x.value(group);y.value(flickerGroup(b));assert(x.result()==y.result());++cases;}}
 info.spawnstate=1;assert(!flickerGroup(a));printf("PASS stable decoration grouping: %d identity comparisons\n",cases);}
'''
with tempfile.TemporaryDirectory() as td:
    tmp=Path(td)
    for mode,flags in [('opt',['-O2']),('ubsan',['-O1','-fsanitize=undefined','-fno-sanitize-recover=undefined'])]:
        for name,code,compiler,std in [('cache',cache_test,cxx,'c++17'),('native',native_test,cc,'gnu11'),('ray',ray_test,cxx,'c++17'),('glass',glass_test,cxx,'c++17'),('light',light_test,cxx,'c++17')]:
            src=tmp/(name+('.c' if compiler==cc else '.cpp'));src.write_text(code);exe=tmp/(name+'_'+mode)
            subprocess.run([compiler,'-std='+std,*flags,'-I'+str(platform),'-I'+str(native),'-I'+str(platform/'scene3d'),str(src),'-lm','-o',str(exe)],check=True,cwd=root)
            subprocess.run([str(exe)],check=True,cwd=root)
