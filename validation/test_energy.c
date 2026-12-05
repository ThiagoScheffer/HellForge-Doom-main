/* Actual p_user.c module with mocked map, damage and sound callbacks. */
#include "doomdef.h"
#include "doomstat.h"
#include "p_local.h"
#include "p_wcf_energy.h"
#include "p_arcwire_curve.h"
#include "p_abyssal.h"
#include "p_solid.h"
#include "p_ammunition.h"
#include "r_state.h"
#include "d_event.h"
#include "s_sound.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
GameMode_t gamemode=commercial; player_t players[MAXPLAYERS]; int consoleplayer,gameepisode=1,gamemap=1,lan_session,arcade_active;
boolean netgame,deathmatch,demoplayback,demorecording,la_freeaim;
state_t states[NUMSTATES]; weaponinfo_t weaponinfo[NUMWEAPONS];
thinker_t thinkercap;
fixed_t finesine[5*FINEANGLES/4],*finecosine=finesine+FINEANGLES/4,bulletslope,openrange,opentop,openbottom;
void (*R_WeaponAttack)(player_t*)=NULL;
static sector_t sector;static subsector_t sub;static mobj_t owner,monster,other,boss,projectile;static mobjinfo_t info;
static int damageCalls,damageTotal,wall,removeCalls;
#ifdef ARC_THERMAL_TEST
static line_t wallLine;line_t *lines=&wallLine;int numlines=1;
static int gibCalls,wallCount,bodyCount;
static wcf_arc_wall lastWall;
int P_PointOnLineSide(fixed_t x,fixed_t y,line_t*l){return 0;}
int P_AbyssalSummoned(const mobj_t*a){return 0;}
static void gib(const mobj_t*a,fixed_t x,fixed_t y,fixed_t z){gibCalls++;}
static void wallVisit(const wcf_arc_wall*m,void*o){lastWall=*m;wallCount++;}
static void bodyVisit(const mobj_t*a,const wcf_arc_body*m,void*o){bodyCount++;}
#endif

static mobj_t *traceHit;
static int legendaryTargets;
void P_MobjThinker(mobj_t *a){(void)a;}
subsector_t *R_PointInSubsector(fixed_t x,fixed_t y){(void)x;(void)y;return &sub;}
int SV_Active(void){return 0;}
float SV_Trace(float a,float b,float c,float d,float e,float f,float*g,int*h){return 1;}
boolean P_PathTraverse(fixed_t a,fixed_t b,fixed_t c,fixed_t d,int flags,boolean(*fn)(intercept_t*)){
    if(wall&&a<80*FRACUNIT&&c>=80*FRACUNIT){line_t l={0};intercept_t in={0};in.isaline=1;
#ifdef ARC_THERMAL_TEST
        wallLine.frontsector=&sector;wallLine.sidenum[0]=0;wallLine.sidenum[1]=-1;in.d.line=&wallLine;
#else
        in.d.line=&l;
#endif
        in.frac=(fixed_t)((double)(80*FRACUNIT-a)*FRACUNIT/(c-a));return fn(&in);}return 1;}
void P_LineOpening(line_t*l){openbottom=0;opentop=256*FRACUNIT;openrange=opentop;}
int P_FluidAmmoInputAllowed(void){return 1;}
void P_BulletSlope(mobj_t*a){bulletslope=0;}
int P_WcfFreeAim(void){return 0;}
fixed_t P_HellfireShotZ(const mobj_t*a){return 32*FRACUNIT;}
boolean P_PeekShotOrigin(mobj_t*a,fixed_t*x,fixed_t*y,fixed_t*z){return 0;}
int P_AbyssalHolding(const mobj_t*a){return 0;}
/* Only rarity is mocked; the real weapon controller decides when to scale. */
int P_AbyssalId(const mobj_t*a){return legendaryTargets&&a==&monster?ABYSSAL_GHOUL:legendaryTargets&&a==&other?ABYSSAL_HELL_REVENANT:0;}
const abyssal_definition_t *P_AbyssalDefinition(int id){static const abyssal_definition_t gh={ABYSSAL_GHOUL,ABYSSAL_LEGENDARY},hr={ABYSSAL_HELL_REVENANT,ABYSSAL_LEGENDARY};return id==ABYSSAL_GHOUL?&gh:id==ABYSSAL_HELL_REVENANT?&hr:NULL;}
void S_StartSound(void *origin,int id){(void)origin;(void)id;}
void P_PhotoEvent(int e,mobj_t*a){}
void P_NoiseAlert(mobj_t*a,mobj_t*b){}
boolean P_SetMobjState(mobj_t*a,statenum_t state){a->state=&states[state];return 1;}
boolean P_TryMove(mobj_t*a,fixed_t x,fixed_t y){a->x=x;a->y=y;return 1;}
void P_RemoveMobj(mobj_t*a){P_WcfEnergyForget(a);a->thinker.function.acp1=NULL;removeCalls++;}
void P_DamageMobj(mobj_t*a,mobj_t*b,mobj_t*c,int damage){damageCalls++;damageTotal+=damage;a->health-=damage;if(a->health<=0){
#ifdef ARC_THERMAL_TEST
if(P_WcfArcGibDeath(c,a))a->state=&states[S_POSS_XDIE1];
#endif
P_WcfEnergyDeath(c,a);a->flags&=~MF_SHOOTABLE;a->tics=-1;}}
void P_LineAttack(mobj_t*a,angle_t yaw,fixed_t range,fixed_t slope,int damage){if(traceHit)P_DamageMobj(traceHit,a,a,P_WcfNullTraceDamage(a,traceHit,damage));P_WcfEnergyTrace(a,traceHit,a->x,a->y,32*FRACUNIT,96*FRACUNIT,0,32*FRACUNIT,1);}
static void add(mobj_t*a,int x,int y,int hp,int type){memset(a,0,sizeof *a);a->x=x*FRACUNIT;a->y=y*FRACUNIT;a->height=56*FRACUNIT;a->radius=16*FRACUNIT;a->health=hp;a->info=&info;a->type=type;a->flags=MF_SHOOTABLE|MF_COUNTKILL;a->ceilingz=256*FRACUNIT;a->thinker.function.acp1=(actionf_p1)P_MobjThinker;a->thinker.next=&thinkercap;a->thinker.prev=thinkercap.prev;thinkercap.prev->next=&a->thinker;thinkercap.prev=&a->thinker;}
static player_t*p=&players[0];
static int counts[5];static void visit(const wcf_energy_visual*v,void*arg){counts[v->kind]++;assert(v->age>=0);}
static void selectModule(int id){P_WcfReset();P_WcfConfigure(1,0xffffffffu);memset(p,0,sizeof *p);p->health=100;p->playerstate=PST_LIVE;p->readyweapon=wp_plasma;p->pendingweapon=wp_nochange;p->weaponowned[wp_plasma]=1;p->mo=&owner;owner.player=p;p->ammo[am_cell]=100;weaponinfo[wp_plasma].readystate=S_PLASMA;p->psprites[ps_weapon].state=&states[S_PLASMA];assert(P_WcfAcquire(p,wp_plasma,id,0));assert(P_WcfActive(p)==id);P_WcfEnergyPlayerTick(p);}
static void reset(void){P_WcfEnergyReset();thinkercap.next=thinkercap.prev=&thinkercap;add(&owner,0,0,100,MT_PLAYER);add(&monster,48,0,200,MT_TROOP);add(&other,112,16,200,MT_TROOP);add(&boss,140,16,4000,MT_CYBORG);wall=damageCalls=damageTotal=removeCalls=0;traceHit=NULL;legendaryTargets=0;
#ifdef ARC_THERMAL_TEST
gibCalls=wallCount=bodyCount=0;info.xdeathstate=S_POSS_XDIE1;R_ArcWireGib=gib;
#endif
}
static void tic(int held){p->cmd.buttons=held?BT_ATTACK:0;P_WcfEnergyPlayerTick(p);P_WcfEnergyTick();}
int main(void){int i;unsigned char buffer[65536];size_t n;sub.sector=&sector;sector.ceilingheight=256*FRACUNIT;info.mass=100;info.flags=MF_COUNTKILL;
for(i=0;i<5*FINEANGLES/4;i++)finesine[i]=(fixed_t)(sin(i*6.283185307179586/FINEANGLES)*FRACUNIT);
reset();selectModule(7);tic(1);assert(p->ammo[am_cell]==97);assert(monster.health==140);for(i=0;i<6;i++)tic(0);assert(p->ammo[am_cell]==91);assert(monster.health==20);assert(damageCalls>=3);memset(counts,0,sizeof counts);P_WcfEnergyVisit(visit,NULL);assert(counts[WCF_ARC_LIVE]==3);n=P_WcfEnergySave(buffer);assert(n==P_WcfEnergySave(NULL));assert(P_WcfEnergyLoad(buffer,n)==n);memset(counts,0,sizeof counts);P_WcfEnergyVisit(visit,NULL);assert(counts[WCF_ARC_LIVE]==3);puts("ArcWire: burst costs, swept contact, once/pair and save round trip PASS");
reset();selectModule(7);wall=1;monster.x=120*FRACUNIT;other.x=130*FRACUNIT;for(i=0;i<10;i++)tic(i==0);assert(monster.health==200&&other.health==200);puts("ArcWire: wall occlusion PASS");
assert(ArcWireOpening(0)==0&&ArcWireOpening(96)==0&&ArcWireOpening(416)==1&&ArcWireDamage(0)==60&&ArcWireDamage(256)==42&&ArcWireDamage(416)==24);
for(i=1;i<640;i++){assert(ArcWireOpening(i)>=ArcWireOpening(i-1));assert(ArcWireDamage(i)<=ArcWireDamage(i-1));}
reset();selectModule(7);wall=1;monster.x=68*FRACUNIT;other.x=130*FRACUNIT;for(i=0;i<10;i++)tic(i==0);assert(monster.health==20&&other.health==200);puts("ArcWire: damage before wall retained; occluded target untouched PASS");
#ifdef ARC_THERMAL_TEST
P_WcfArcVisitWalls(wallVisit,NULL);assert(wallCount==1&&lastWall.line==0&&lastWall.x==80*FRACUNIT);
{wcf_arc_body mark;assert(P_WcfArcBody(&monster,&mark)&&!mark.gib);assert(!P_WcfArcBody(&other,NULL));
n=P_WcfEnergySave(buffer);assert(!memcmp(buffer+n-4,"WE02",4));assert(P_WcfEnergyLoad(buffer,n)==n);assert(P_WcfArcBody(&monster,&mark));wallCount=0;P_WcfArcVisitWalls(wallVisit,NULL);assert(wallCount==1);}
reset();selectModule(7);monster.health=60;tic(1);assert(monster.health==0&&monster.state==&states[S_POSS_XDIE1]&&gibCalls==1);{wcf_arc_body mark;assert(P_WcfArcBody(&monster,&mark)&&mark.gib);for(i=0;i<141;i++)tic(0);assert(P_WcfArcBody(&monster,&mark)&&mark.age>=140);n=P_WcfEnergySave(buffer);assert(P_WcfEnergyLoad(buffer,n)==n);assert(P_WcfArcBody(&monster,&mark)&&mark.gib);P_WcfArcForgetBody(&monster);assert(!P_WcfArcBody(&monster,NULL));}
reset();selectModule(7);legendaryTargets=1;monster.health=60;tic(1);assert(monster.health==0&&gibCalls==0);{wcf_arc_body mark;assert(P_WcfArcBody(&monster,&mark)&&!mark.gib);}
/* Original WE01 empty footer and malformed WE02 counts. */
{unsigned char old[20]={0};old[12]=20;memcpy(old+16,"WE01",4);assert(P_WcfEnergyLoad(old,20)==20);assert(!P_WcfArcBody(&monster,NULL));n=P_WcfEnergySave(buffer);assert(n==28);buffer[12]=255;assert(P_WcfEnergyLoad(buffer,n)==n);assert(P_WcfEnergySave(NULL)==28);}
puts("ArcWire: contact records, linedef scar, low-tier native gib context, Abyssal exclusion, cooling, WE02 and WE01 compatibility PASS");
#endif
reset();selectModule(7);monster.x=480*FRACUNIT;other.x=1200*FRACUNIT;for(i=0;i<22;i++)tic(i==0);assert(monster.health==128);puts("ArcWire: fully expanded damage 24 per pair PASS");
reset();selectModule(8);monster.x=96*FRACUNIT;monster.health=150;traceHit=&monster;for(i=0;i<70;i++)tic(1);assert(P_WcfEnergyCharge(p)==100);tic(0);assert(p->ammo[am_cell]==80&&monster.health==0);assert(P_WcfEnergyDissolving(&monster));assert(other.health<200);assert(boss.x==140*FRACUNIT);n=P_WcfEnergySave(buffer);assert(P_WcfEnergyLoad(buffer,n)==n);assert(P_WcfEnergyDissolving(&monster));for(i=0;i<35;i++)tic(0);assert(removeCalls==1);puts("NullPoint: max charge, 150 damage, 20 cells, secondary effect, boss immunity, dissolve and save PASS");
reset();selectModule(8);for(i=0;i<20;i++)tic(1);tic(0);assert(p->ammo[am_cell]==100);p->ammo[am_cell]=8;for(i=0;i<70;i++)tic(1);assert(P_WcfEnergyCharge(p)>=30&&P_WcfEnergyCharge(p)<40);tic(0);assert(p->ammo[am_cell]==0);puts("NullPoint: subminimum cancellation and affordable charge PASS");
/* Same positions and charge, ordinary vs Legendary; direct and secondary both double. */
{int secondary;
reset();selectModule(8);monster.x=96*FRACUNIT;monster.health=1000;traceHit=&monster;assert(P_WcfNullLight(p)==0);
assert(P_WcfNullTraceDamage(&owner,&monster,150)==150);
for(i=0;i<70;i++)tic(1);assert(P_WcfNullLight(p)==100);tic(0);assert(monster.health==850&&p->ammo[am_cell]==80&&P_WcfNullLight(p)==108);secondary=200-other.health;assert(secondary>0);
for(i=0;i<8;i++)tic(0);assert(P_WcfNullLight(p)==0);p->pendingweapon=wp_pistol;assert(P_WcfNullLight(p)==-1);
reset();selectModule(8);legendaryTargets=1;monster.x=96*FRACUNIT;monster.health=1000;traceHit=&monster;
assert(P_WcfNullTraceDamage(&owner,&monster,150)==150);for(i=0;i<70;i++)tic(1);tic(0);assert(monster.health==700&&200-other.health==secondary*2&&p->ammo[am_cell]==80);
assert(P_WcfNullTraceDamage(&owner,&monster,150)==150);p->health=0;assert(P_WcfNullLight(p)==-1);
puts("NullPoint: Legendary direct/secondary damage doubles only inside actual shot; light standby/charge/discharge/holster/death PASS");}
assert(P_WcfEnergyLoad(buffer,3)==0);puts("Truncated footer rejection PASS");
reset();P_WcfReset();P_WcfConfigure(1,0xffffffffu);p->readyweapon=wp_pistol;p->weaponowned[wp_pistol]=1;p->pendingweapon=wp_nochange;p->health=100;p->playerstate=PST_LIVE;
{mobj_t pack={0};pack.flags=MF_SPECIAL;pack.spawnpoint.type=8;P_WcfBackpackChance(100);P_WcfBackpack(p,&pack);p->cmd.buttons=BT_CHANGE|(wp_pistol<<BT_WEAPONSHIFT);assert(P_WcfSelectionTick(p));P_WcfCommit(p);p->pendingweapon=wp_nochange;assert(P_WcfActive(p)==5);p->psprites[ps_weapon].state=&states[S_PISTOL2];p->psprites[ps_weapon].tics=2;P_WcfShot(p);assert(!strcmp(P_WcfSprite(p),"B92LA0"));P_WcfShot(p);assert(!strcmp(P_WcfSprite(p),"B92RA0"));n=P_WcfSave(buffer);assert(P_WcfLoad(buffer,n)==n);assert(!strcmp(P_WcfSprite(p),"B92RA0"));assert(P_WcfSemiAuto(p));}puts("Dual Berettas: backpack, category switch, parity and WV01 v3 PASS");
P_WcfReset();p->readyweapon=wp_chaingun;p->weaponowned[wp_chaingun]=1;p->pendingweapon=wp_nochange;assert(P_WcfAcquire(p,wp_chaingun,6,0));weaponinfo[wp_chaingun].readystate=S_CHAIN;p->psprites[ps_weapon].state=&states[S_CHAIN];P_WcfAltInput(0,1);P_WcfAltInput(1,1);P_WcfScopeTick(p);assert(P_WcfScoped(p));p->psprites[ps_weapon].state=&states[S_PISTOL3];assert(!P_WcfScoped(p));p->psprites[ps_weapon].state=&states[S_CHAIN];assert(P_WcfScoped(p));P_WcfAltInput(0,0);assert(!P_WcfScoped(p));assert(P_WcfGameDamage(p)==105);P_WcfConfigure(0,0);assert(P_WcfActive(p)==0);puts("Sniper scope state, bolt hide, input cancel, damage and disabled fallback PASS");return 0;}
