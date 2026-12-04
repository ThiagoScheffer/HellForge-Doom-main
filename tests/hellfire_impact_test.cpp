// Execute the production thermal-contact adapter with isolated scene services.
#include "../platform/scene3d.h"
#include <algorithm>
#include <cmath>
#include <cassert>
#include <cstdio>
extern "C" {
#include "p_local.h"
#include "doomstat.h"
#include "p_ammunition.h"
}
static line_t testLines[1];static sector_t front{},back{};
extern "C" {int leveltime=0;unsigned r_levelserial=1;int p_hellfire_visuals=1,p_hellfire_char=1;gamestate_t gamestate=GS_LEVEL;line_t *lines=testLines;int skytexture=999;}
static bool enabled=true;
extern "C" int P_HellfireEnabled(){return enabled;}
namespace doom3d {
Settings settings;float renderFraction=.5f;
std::map<int,std::vector<Vertex>> effectBatches,effectAddBatches;
struct WallHit {int line=-1,side=0,section=0;float t=0;};
struct P2{float x,y;};struct WallSpan {P2 a,b;float bottom,top,anchor;int texture;};
bool edited=false,nearPlayer=true,wallSupported=true;int stamps=0,flashCount=0,lastPart=-1,lastType=-1;
bool thermalWallMeltEnabled(){return settings.accelerated&&settings.fireballWallMelt;}
float thermalWallIntensity(){return .75f;}
bool wallSpan(const line_t &,int,int part,WallSpan &s,bool){s={{0,0},{64,0},0,64,0,1};lastPart=part;return wallSupported;}
bool monsterProjectileNearPlayer(float,float,float){return nearPlayer;}
bool SV_Edited(float,float,float){return edited;}
void resetMonsterProjectileEffects(){}
float addThermalWallMelt(const WallHit &,float u,float z,float nx,float ny,int type){assert(u>=0&&u<=64&&z>=0&&z<=64&&std::abs(nx)<.001f&&ny==-1);lastType=type;++stamps;return stamps==1?20.f:0.f;}
void sparkFlash(float,float,float,float,float,const std::array<float,3>&){++flashCount;}
uint32_t hash32(uint32_t n){return n*2654435761u;}
#include "../platform/scene3d/hellfire_impacts.inc"
}
int main(){using namespace doom3d;settings.accelerated=1;settings.emissive=1;testLines[0].frontsector=&front;testLines[0].sidenum[0]=0;testLines[0].sidenum[1]=-1;
    assert(hellfireWallImpact(testLines,0,32*FRACUNIT,0,24*FRACUNIT)==1&&stamps==1&&lastPart==0&&lastType==MT_FATSHOT&&flashCount==1);
    assert(hellfireWallImpact(testLines,0,32*FRACUNIT,0,24*FRACUNIT)==1&&stamps==2&&flashCount==1);
    edited=true;assert(!hellfireWallImpact(testLines,0,0,0,24*FRACUNIT));edited=false;
    testLines[0].backsector=&back;back.floorheight=0;back.ceilingheight=64*FRACUNIT;
    assert(!hellfireWallImpact(testLines,0,0,0,24*FRACUNIT));
    back.ceilingheight=16*FRACUNIT;assert(hellfireWallImpact(testLines,0,0,0,24*FRACUNIT)&&lastPart==1);
    settings.fireballWallMelt=0;assert(!hellfireWallImpact(testLines,0,0,0,24*FRACUNIT));settings.fireballWallMelt=1;
    mobj_t a{};a.type=MT_FATSO;a.flags=MF_COUNTKILL;a.radius=48*FRACUNIT;a.height=64*FRACUNIT;
    hellfireBodyImpact(&a,-.5f,0,.5f);assert(hellfireBodyMeltActive(&a));
    Image im;im.width=64;im.height=64;Uniforms cam{};cam.forward[0]=1;
    std::vector<Vertex> mesh(6);mesh[0].x=32;mesh[0].u=10;mesh[0].v=12;
    drawHellfireBodyMelt(&a,cam,im,-124,false,0,1,mesh,0);
    assert(effectBatches[123].size()==6&&effectAddBatches[123].size()==6);
    const auto &v=effectBatches[123][0];assert(v.mode==MODE_THERMAL_BODY_MELT&&v.x<32&&v.u==10&&v.v==12&&v.sunV==.5f);
    assert(effectAddBatches[123][0].mode==(MODE_THERMAL_BODY_MELT|MODE_THERMAL_BODY_HOT));
    leveltime=6*TICRATE;effectAddBatches.clear();drawHellfireBodyMelt(&a,cam,im,-124,false,0,1,mesh,0);assert(effectAddBatches[123].empty());
    leveltime=hellfireBodyLife;assert(!hellfireBodyMeltActive(&a));hellfireBodyImpact(&a,0,0,.5f);assert(hellfireBodyMeltActive(&a));
    forgetHellfireBodyMelt(&a);assert(!hellfireBodyMeltActive(&a));
    mobj_t actors[64]{};for(auto &b:actors){b.type=MT_FATSO;b.flags=MF_COUNTKILL;hellfireBodyImpact(&b,0,0,.5f);}assert(hellfireBodyMelts.size()==maxHellfireBodies);
    ++r_levelserial;assert(!hellfireBodyMeltActive(&actors[63]));hellfireBodyImpact(&a,0,0,.5f);assert(hellfireBodyMelts.size()==1);
    p_hellfire_char=0;assert(!hellfireBodyMeltActive(&a));p_hellfire_char=1;clearHellfireBodyMelts();assert(hellfireBodyMelts.empty());
    puts("PASS: Hellfire thermal wall adapter, original Mancubus profile, open/edited faces, duplicate handling, body overlay geometry, cooling, lifecycle and bounded storage");
}
