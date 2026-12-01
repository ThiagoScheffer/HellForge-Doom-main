#!/usr/bin/env python3
"""Focused standalone tests of production policy, exact cache and native guards.
Run from any directory: python tests/performance_defaults.py
Requires GCC/Clang-compatible C/C++ compilers (CC/CXX overrides). No GPU/SDL.
"""
import os, re, subprocess, tempfile
from pathlib import Path
root=Path(__file__).resolve().parents[1]
platform=root/'platform'; native=root/'linuxdoom-1.10'
source=(platform/'solid_runtime.cpp').read_text()
geometry=(platform/'scene3d/geometry.cpp').read_text()

def function(name):
    m=re.search(r'^.*\b'+name+r'\([^\n]*\)\s*\{',source,re.M)
    assert m,name
    depth=1; pos=m.end()
    while depth:
        depth+=(source[pos]=='{')-(source[pos]=='}'); pos+=1
    return source[m.start():pos]

cc=os.environ.get('CC','gcc'); cxx=os.environ.get('CXX','g++')
with tempfile.TemporaryDirectory() as td:
    tmp=Path(td)
    def run(cmd): subprocess.run([str(x) for x in cmd],check=True,cwd=root)
    def build(name, code, compiler, flags, sources=()):
        p=tmp/(name+('.cpp' if compiler==cxx else '.c')); p.write_text(code)
        exe=tmp/name
        run([compiler,*flags,'-I'+str(platform),'-I'+str(native),p,*sources,'-lm','-o',exe]);return exe
    # Reuse the actual policy functions and runtime sight entry point. Only the
    # unavailable map/ray backend is a mock; no duplicate cache implementation.
    policy='static size_t solidSightCapacity();\n'+'\n'.join(function(n) for n in ('solidMasterOff','solidDefaultOn','solidSightResultsRequested','solidRayCacheBudgetMiB','profileSolidReconstruction','configureSolidReconstruction'))
    globals_=source[source.index('using SolidSightResults='):source.index('static bool solidSupportSpatialEnabled()')]
    support='\n'.join(function(n) for n in ('solidSupportSpatialEnabled','solidSupportSpatialVerify','solidSupportFastEnabled','invalidateSolidSightResults','resetSolidSightResults'))
    hierarchy=re.search(r'static const bool smartOff=.*?;\s*static const bool smartEnabled=.*?;',geometry,re.S).group(0)
    cpp=r'''
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <cstddef>
#include <string>
#include <vector>
#include "solid_sight_result_cache.h"
#include "scene3d.h"
#include "world_frustum.h"
#include <random>
#include <limits>
using fixed_t=int32_t;
static std::vector<std::string> args;
int M_CheckParm(char *s){for(auto &a:args)if(a==s)return 1;return 0;}
struct Map {
 size_t budget=0;
 void setRayMeshBudget(size_t v){budget=v;}
 void setVolumeEvictionIndex(bool,bool,bool){} bool volumeEvictionIndexed(){return true;}
 void setCutReconstruction(bool,bool){} void setReplayXYReuse(bool){} void setSliceReuse(bool){}
 void setCellMask(bool){} void setReplayShapeReuse(bool,bool){}
 size_t rayMeshBudget(){return budget;} size_t cutCount(){return 0;}
 struct Stats {uint64_t hits=0,misses=0,evictions=0;size_t tiles=0,bytes=0;}; Stats rayMeshStats(){return {};}
 struct Vol {uint64_t requests=0,misses=0,attempts=0,evictions=0,scanVisits=0,indexedSelections=0,verified=0,mismatches=0;};
 Vol volumeCacheStats(){return {};} bool volumeEvictionFailed(){return false;} size_t volumeEvictionEntries(){return 0;}
 std::vector<int> tiles(){return {};}
 struct Index {bool complete=true;size_t cells=0,references=0,indexedCuts=0;}; Index cutIndexStats(){return {};}
} mapWorld;
struct mobj_t {fixed_t x=0,y=0,z=0,height=56;};
int gametic=0,leveltime=0;unsigned r_levelserial=1;
constexpr int TICRATE=35;
#define MP_AUTO(x) ((void)0)
static bool active=true,mapMode=true; int SV_Active(){return active;} int SV_MapMode(){return mapMode;}
static void P_SwarmWorldChanged(){}
static void P_SwarmSetSolidReady(int){}
static int traces=0,answer=0;
static int solidSightUncached(mobj_t*,mobj_t*,bool){++traces;return answer;}
'''+policy+'\n'+globals_+'\n'+support+'\n'+function('SV_Sight')+'\n'+r'''
int main(int argc,char **argv){
 assert(argc>=4);bool enabled=atoi(argv[1]);size_t budget=atoi(argv[2]);bool hierarchyExpected=atoi(argv[3]);
 for(int i=4;i<argc;++i)args.emplace_back(argv[i]);
 bool verify=M_CheckParm((char*)"-verifysolidsightresultcache")!=0;
 '''+hierarchy+'''\n assert(smartEnabled==hierarchyExpected);\n'''+r'''
 assert(solidSightResultsRequested()==enabled);assert(solidRayCacheBudgetMiB()==budget);
 configureSolidReconstruction();assert(mapWorld.budget==budget*1024*1024);
 mapWorld.budget=1;configureSolidReconstruction();assert(mapWorld.budget==budget*1024*1024);
 mobj_t a{},b{};b.x=100;
 active=false;assert(SV_Sight(&a,&b)==-1&&traces==0);active=true;
 mapMode=false;assert(SV_Sight(&a,&b)==0&&SV_Sight(&a,&b)==0&&traces==2);mapMode=true;
 resetSolidSightResults();traces=0;
 assert(solidSightResults.activeCapacity()==(M_CheckParm((char*)"-solidsightresults16k")?16384u:M_CheckParm((char*)"-solidsightresults32k")?32768u:65536u));
 assert(SV_Sight(&a,&b)==0&&SV_Sight(&a,&b)==0);
 assert(traces==(enabled&&!verify?1:2));
 assert(solidSightResults.stats().hits==(enabled?1u:0u));
 b.x++;assert(SV_Sight(&a,&b)==0);b.x--;
 invalidateSolidSightResults();int prev=traces;assert(SV_Sight(&a,&b)==0&&traces==prev+1);
 if(enabled&&verify){answer=1;assert(SV_Sight(&a,&b)==1&&solidSightResultFailed&&solidSightMismatches==1);
  resetSolidSightResults();answer=0;prev=traces;assert(SV_Sight(&a,&b)==0&&SV_Sight(&a,&b)==0&&traces==prev+2);}
 else {answer=1;invalidateSolidSightResults();prev=traces;assert(SV_Sight(&a,&b)==1&&SV_Sight(&a,&b)==1&&traces==prev+2);}
 doom3d::Settings s{};assert(s.monsterHibernation&&s.spriteFiltering&&s.ambushSightReuse&&s.mapLightCache&&!s.swarmDebug&&!s.performanceTrace);
 // Ordered hierarchy must match the existing flat scan exactly, including
 // invalid bounds and original iteration order.
 if(argc==4){std::mt19937 rng(1729);std::uniform_real_distribution<float> d(-10000,10000);
 for(int i=0;i<256;++i){std::vector<std::array<float,4>> boxes;
 for(int j=0;j<1024;++j){float x=d(rng),y=d(rng);boxes.push_back({x,y,x+16,y+32});}
 boxes[17][0]=std::numeric_limits<float>::quiet_NaN();boxes[59][2]=boxes[59][0]-1;
 doom_world_frustum::Frustum f({{d(rng),d(rng),0},{0,1,0},{0,0,1},{1,0,0},1,1,0.1});
 doom_world_frustum::OrderedBoundsTree tree;tree.build(boxes);std::vector<int> out,reference;tree.select(boxes,f,out);
 for(int j=0;j<int(boxes.size());++j)if(!f.outside(boxes[j]))reference.push_back(j);
 assert(out==reference);}}
}
'''
    cases=[['1','256','1'],['1','256','1','-solidsightresultcache','-smartvisibility'],['0','256','1','-nosolidsightresultcache','-solidsightresultcache'],['0','256','1','-nosolidsightcache'],['0','64','0','-nosmartoptimizations','-solidsightresultcache','-smartvisibility'],['1','64','1','-solidraycache64','-solidraycache256'],['1','128','1','-solidraycache128','-solidraycache256'],['1','256','0','-smartvisibility','-nosmartvisibility'],['1','256','1','-verifysolidsightresultcache'],['0','256','1','-verifysolidsightresultcache','-nosolidsightresultcache']]
    cases += [['1','256','1','-solidsightresults16k'],['1','256','1','-solidsightresults32k'],['1','256','1','-solidsightresults32k','-solidsightresults16k']]
    for mode,flags in [('opt',['-O2']),('ubsan',['-O1','-fsanitize=undefined','-fno-sanitize-recover=undefined'])]:
        exe=build('policy_'+mode,cpp,cxx,['-std=c++17','-Wall','-Wextra','-Werror','-Wno-missing-field-initializers',*flags])
        for c in cases:run([exe,*c])
    # Real native functions, linked with minimal isolated state. Existing
    # gameplay eligibility is exercised, not weakened to force cache hits.
    native_common=r'''
#include <assert.h>
#include <string.h>
#include "doomstat.h"
#include "p_local.h"
#include "p_swarm.h"
#include "m_argv.h"
boolean netgame,demoplayback,demorecording,respawnmonsters;
int arcade_active,leveltime;
player_t players[MAXPLAYERS];boolean playeringame[MAXPLAYERS];
static const char *flag;
int M_CheckParm(char *s){return flag&&!strcmp(s,flag);}
'''
    swarm=native_common+r'''
void A_Look(mobj_t *a){(void)a;}
boolean P_Unseen(mobj_t *m){(void)m;return false;}
int main(void){
 mobj_t a={0},p={0};sector_t sector={0};subsector_t sub={0};state_t state={0};
 sub.sector=&sector;state.action.acp1=(actionf_p1)A_Look;
 a.subsector=&sub;a.state=&state;a.flags=MF_COUNTKILL|MF_SHOOTABLE;a.health=100;
 p.subsector=&sub;p.health=100;players[0].mo=&p;players[0].health=100;players[0].playerstate=PST_LIVE;playeringame[0]=true;
 P_SwarmBeginLevel();assert(!P_SwarmIdleSkip(&a));P_SwarmIdleNegative(&a,0);assert(P_SwarmIdleSkip(&a));
 p.x++;assert(!P_SwarmIdleSkip(&a));p.x--;P_SwarmWorldChanged();assert(!P_SwarmIdleSkip(&a));
 P_SwarmIdleNegative(&a,0);assert(P_SwarmIdleSkip(&a));
 netgame=true;assert(!P_SwarmIdleSkip(&a));netgame=false;
 demoplayback=true;assert(!P_SwarmIdleSkip(&a));demoplayback=false;
 demorecording=true;assert(!P_SwarmIdleSkip(&a));demorecording=false;
 respawnmonsters=true;assert(!P_SwarmIdleSkip(&a));respawnmonsters=false;
 arcade_active=1;assert(!P_SwarmIdleSkip(&a));arcade_active=0;
 const char *modes[]={"-solidmaps","-solidlab","-digglobal","-digging"};
 for(int i=0;i<4;++i){flag=modes[i];P_SwarmBeginLevel();P_SwarmIdleNegative(&a,0);assert(!P_SwarmIdleSkip(&a));
   P_SwarmSetSolidReady(1);P_SwarmIdleNegative(&a,0);assert(P_SwarmIdleSkip(&a)==(i==0));
   P_SwarmWorldChanged();assert(!P_SwarmIdleSkip(&a));P_SwarmIdleNegative(&a,0);
   P_SwarmSetSolidReady(0);assert(!P_SwarmIdleSkip(&a));}
 flag=0;P_SwarmBeginLevel();P_SwarmConfigure(0,0);P_SwarmIdleNegative(&a,0);assert(!P_SwarmIdleSkip(&a));
 P_SwarmConfigure(1,0);P_SwarmIdleNegative(&a,0);assert(P_SwarmIdleSkip(&a));P_SwarmPatchedDefinitions();assert(!P_SwarmIdleSkip(&a));
}
'''
    ambush=native_common+r'''
int main(void){assert(P_AmbushSightReuseActive());P_SetAmbushSightReuse(0);assert(!P_AmbushSightReuseActive());P_SetAmbushSightReuse(1);assert(P_AmbushSightReuseActive());netgame=true;assert(!P_AmbushSightReuseActive());netgame=false;demoplayback=true;assert(!P_AmbushSightReuseActive());demoplayback=false;demorecording=true;assert(!P_AmbushSightReuseActive());}
'''
    for mode,flags in [('opt',['-O2']),('ubsan',['-O1','-fsanitize=undefined','-fno-sanitize-recover=undefined'])]:
        for name,code,src in [('swarm',swarm,'p_swarm.c'),('ambush',ambush,'p_enemy.c')]:
            exe=build(name+'_'+mode,code,cc,['-std=gnu11','-ffunction-sections','-fdata-sections','-Wl,--gc-sections',*flags],[native/src]);run([exe])
print('PASS: 13 launch policies, real cache/mismatch fallback, 262144 ordered bounds comparisons, native default and compatibility guards; optimized + UBSan.')
