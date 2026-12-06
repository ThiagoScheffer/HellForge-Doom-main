/* Native regression harness. Only engine-boundary dependencies are fixtures;
 * the hazard, grounding and thermal attribution functions are production code. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "doomdef.h"
#include "doomstat.h"
#include "p_local.h"
#include "p_hazard.h"
#include "p_weakpoints.h"
#include "p_abyssal.h"
#include "p_special_items.h"
#include "p_solid.h"
#include "p_ammunition.h"
#include "p_incendiary.h"
#include "p_acid.h"
#include "r_state.h"
#include "w_wad.h"

boolean netgame, deathmatch, demoplayback, demorecording;
int lan_session, arcade_active, leveltime, firstflat, numflats;
unsigned r_levelserial;
lumpinfo_t *lumpinfo;
/* Match p_spec.c's native animation table layout. */
typedef struct { boolean istexture; int picnum, basepic, numpics, speed; } anim_t;
extern anim_t *anims, *lastanim;
static int abyssal, summoned, holding, proton, solid, solidOK;
static int hellfire, oil, abyssalBurn, corrupted;
static fixed_t solidFloor;
static int lavaDamage, acidDamage;
int P_AbyssalId(const mobj_t *a) { (void)a; return abyssal; }
int P_AbyssalSummoned(const mobj_t *a) { (void)a; return summoned; }
int P_AbyssalHolding(const mobj_t *a) { (void)a; return holding; }
int P_ProtonHeld(const mobj_t *a) { (void)a; return proton; }
int P_AbyssalBurning(const mobj_t *a) { (void)a; return abyssalBurn; }
int P_AbyssalCorrupted(const mobj_t *a) { (void)a; return corrupted; }
int P_HellfireBurning(const mobj_t *a) { (void)a; return hellfire; }
int P_IncendiaryBurning(const mobj_t *a) { (void)a; return oil; }
int SV_Active(void) { return solid; }
int SV_Position(mobj_t *a, fixed_t x, fixed_t y, fixed_t *f, fixed_t *c) {
    (void)a; (void)x; (void)y; *f=solidFloor; *c=128*FRACUNIT; return solidOK;
}
void P_AcidTick(mobj_t *a) { (void)a; }
void P_AcidTickWithFloor(mobj_t *a,int damage) { (void)a; acidDamage+=damage; }
void P_DamageMobjLava(mobj_t *a,int damage) { (void)a; lavaDamage+=damage; }
static sector_t sector;
static subsector_t sub;
static mobjinfo_t info;
static mobj_t flyer(mobjtype_t type) {
    mobj_t a; memset(&a,0,sizeof a);
    info.flags=MF_FLOAT|MF_NOGRAVITY|MF_SHOOTABLE|MF_COUNTKILL|MF_SOLID;
    info.spawnhealth=400; sub.sector=&sector;
    a.type=type; a.info=&info; a.flags=info.flags|MF_INFLOAT;
    a.health=300; a.subsector=&sub; a.z=64*FRACUNIT; a.momz=FRACUNIT;
    return a;
}
static void setup(void) {
    static lumpinfo_t lumps[7];
    static anim_t animations[]={{0,1,0,2,8},{0,3,2,2,8},{0,5,4,2,8}};
    const char *names[]={"LAVA1","LAVA2","NUKAGE1","NUKAGE2","FWATER1","FWATER2","FLOOR0_1"};
    for(int i=0;i<7;++i) { memcpy(lumps[i].name,names[i],strlen(names[i])); lumps[i].handle=1; }
    lumpinfo=lumps; numflats=7; firstflat=0; anims=animations; lastanim=animations+3;
    sector.floorpic=0; sector.special=16; sector.floorheight=0;
}
static void test_grounding(void) {
    mobj_t a=flyer(MT_HEAD);
    P_HazardConfigure(1,1,1);
    assert(!P_ArcWireTryGround(&a)); /* default off */
    P_ArcWireFlightConfigure(1);
    P_HazardConfigure(0,1,1); assert(!P_ArcWireTryGround(&a)); P_HazardConfigure(1,1,1);
    assert(!P_HazardSupportedActor(&a));
    sector.special=0; assert(!P_ArcWireTryGround(&a)); sector.special=16;
    sector.floorpic=4; assert(!P_ArcWireTryGround(&a)); sector.floorpic=6; assert(!P_ArcWireTryGround(&a)); sector.floorpic=0;
    netgame=1; assert(!P_ArcWireTryGround(&a)); netgame=0;
    demoplayback=1; assert(!P_ArcWireTryGround(&a)); demoplayback=0;
    demorecording=1; assert(!P_ArcWireTryGround(&a)); demorecording=0;
    lan_session=1; assert(!P_ArcWireTryGround(&a)); lan_session=0;
    arcade_active=1; assert(!P_ArcWireTryGround(&a)); arcade_active=0;
    deathmatch=1; assert(!P_ArcWireTryGround(&a)); deathmatch=0;
    abyssal=1; assert(!P_ArcWireTryGround(&a)); abyssal=0;
    summoned=1; assert(!P_ArcWireTryGround(&a)); summoned=0;
    holding=1; assert(!P_ArcWireTryGround(&a)); holding=0;
    proton=1; assert(!P_ArcWireTryGround(&a)); proton=0;
    a.z=0; assert(!P_ArcWireTryGround(&a)); a.z=64*FRACUNIT;
    a.floorz=32*FRACUNIT; assert(!P_ArcWireTryGround(&a)); a.floorz=0;
    solid=1; solidOK=0; assert(!P_ArcWireTryGround(&a)); solidOK=1;
    solidFloor=32*FRACUNIT; assert(!P_ArcWireTryGround(&a)); solidFloor=0; solid=0;
    a.health=0; assert(!P_ArcWireTryGround(&a)); a.health=300;
    mobj_t skull=flyer(MT_SKULL); assert(!P_ArcWireTryGround(&skull));
    assert(P_ArcWireTryGround(&a)); assert(P_ArcWireGrounded(&a));
    assert(!(a.flags&(MF_FLOAT|MF_NOGRAVITY|MF_INFLOAT))); assert(a.momz==0);
    assert(a.health==300 && (a.flags&MF_SHOOTABLE) && (a.flags&MF_SOLID));
    assert(!P_ArcWireTryGround(&a)); assert(P_HazardSupportedActor(&a));
    leveltime=31; assert(!P_HazardFloorTickDue(&a)); leveltime=32; assert(P_HazardFloorTickDue(&a));
    P_HazardTick(&a); assert(lavaDamage==0);
    a.z=0; a.momz=-FRACUNIT; P_HazardTick(&a); assert(lavaDamage==0);
    a.momz=0; P_HazardTick(&a); assert(lavaDamage==20);
    sector.floorpic=6; P_HazardTick(&a); assert(lavaDamage==20);
    P_ArcWireFlightConfigure(0); assert(P_ArcWireGrounded(&a)); P_ArcWireFlightConfigure(1);
    a.health=0; a.flags|=MF_CORPSE; assert(P_HazardSupportedActor(&a)); assert(!P_HazardFloorTickDue(&a));
    a.health=400; a.flags=info.flags; assert(!P_ArcWireGrounded(&a));
    sector.floorpic=2; sector.special=5;
    mobj_t p=flyer(MT_PAIN); p.momz=-FRACUNIT;
    assert(P_ArcWireTryGround(&p)); assert(p.momz==-FRACUNIT);
    p.z=0; p.momz=0; P_HazardTick(&p); assert(acidDamage==10);
    solid=1; mobj_t s=flyer(MT_HEAD); solidFloor=0; assert(P_ArcWireTryGround(&s)); solid=0;
    puts("PASS grounding eligibility, flags, sessions, SOLID support, floor contact and dispatch");
}
static void test_thermal(void) {
    mobj_t a=flyer(MT_HEAD), source={0}, fire={0}, shot={0}, unrelated={0};
    assert(!P_ThermalFatalDamage(&a,0,0,0,0,0,0));
    assert(!P_ThermalFatalDamage(&a,0,0,2,0,0,0));
    assert(!P_ThermalFatalDamage(&a,0,0,COMBAT_ION,0,0,0));
    for(int i=1;i<=6;++i) if(i!=2) assert(P_ThermalFatalDamage(&a,0,0,i,0,0,0));
    assert(P_ThermalFatalDamage(&a,0,0,0,COMBAT_THERMAL,0,0));
    assert(!P_ThermalFatalDamage(&a,0,0,COMBAT_THERMAL,0,1,0));
    assert(P_ThermalFatalDamage(&a,0,0,0,0,0,1));
    shot.flags=MF_MISSILE; shot.type=MT_TROOPSHOT;
    assert(P_ThermalFatalDamage(&a,&shot,0,0,0,0,0)); shot.type=MT_FATSHOT;
    assert(P_ThermalFatalDamage(&a,&shot,0,0,0,0,0)); shot.flags=0;
    assert(!P_ThermalFatalDamage(&a,&shot,0,0,0,0,0));
    P_CombatFireBegin(&source,&fire);
    assert(P_ThermalFatalDamage(&a,&fire,&source,0,0,0,0));
    assert(!P_ThermalFatalDamage(&a,&unrelated,&source,0,0,0,0));
    P_CombatFireEnd(); assert(!P_ThermalFatalDamage(&a,&fire,&source,0,0,0,0));
    hellfire=1; assert(P_ThermalFatalDamage(&a,0,0,0,0,0,0)); hellfire=0;
    oil=1; assert(P_ThermalFatalDamage(&a,0,0,0,0,0,0)); oil=0;
    abyssalBurn=1; assert(P_ThermalFatalDamage(&a,0,0,0,0,0,0)); abyssalBurn=0;
    corrupted=1; assert(P_ThermalFatalDamage(&a,0,0,0,0,0,0)); corrupted=0;
    assert(!P_ThermalFatalDamage(&a,0,0,0,0,0,0));
    P_MarkThermalDeath(&a); assert(!(a.flags&MF_THERMALCORPSE));
    a.health=0; P_MarkThermalDeath(&a); assert(a.flags&MF_THERMALCORPSE);
    assert(!P_CorpseThermallyDestroyed(&a)); a.flags|=MF_CORPSE;
    assert(P_CorpseThermallyDestroyed(&a));
    mobj_t copy; memcpy(&copy,&a,sizeof copy); assert(P_CorpseThermallyDestroyed(&copy));
    copy.health=400; copy.flags=info.flags; assert(!P_CorpseThermallyDestroyed(&copy));
    puts("PASS fatal-source attribution, active/recovered burn, acid policy and corpse flags");
}
int main(void) { setup(); test_grounding(); test_thermal(); return 0; }
