/* Exercises the actual native registry with isolated engine services. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "doomdef.h"
#include "p_local.h"
#include "doomstat.h"
#include "i_lan.h"
#include "m_arcade.h"
#include "p_fluid.h"
#include "p_abyssal.h"
boolean netgame,deathmatch,demoplayback,demorecording;
int lan_session,arcade_active,gameepisode=1,gamemap=1;
thinker_t thinkercap;
fixed_t bmaporgx,bmaporgy;
int bmapwidth=8,bmapheight=8;
static mobj_t *cells[64];mobj_t **blocklinks=cells;
state_t states[NUMSTATES];mobjinfo_t mobjinfo[NUMMOBJTYPES];
#include "../linuxdoom-1.10/p_abyssal.inc"
static mobj_t actors[32];static int used,blocked,visible=1,damageCalls;
static subsector_t sub;static sector_t sector;
void P_MobjThinker(mobj_t *a){(void)a;}
void P_FluidRemove(mobj_t *a){(void)a;}
boolean P_TryMove(mobj_t *a,fixed_t x,fixed_t y){(void)a;(void)x;(void)y;return !blocked;}
boolean P_CheckSight(mobj_t *a,mobj_t *b){(void)a;(void)b;return visible;}
boolean P_SetMobjState(mobj_t *a,statenum_t s){a->state=&states[s];return true;}
mobj_t *P_SpawnMobj(fixed_t x,fixed_t y,fixed_t z,mobjtype_t type){
    assert(used<32);mobj_t *a=&actors[used++];memset(a,0,sizeof(*a));a->x=x;a->y=y;a->z=z;a->type=type;a->info=&mobjinfo[type];a->flags=a->info->flags;a->health=a->info->spawnhealth;a->height=a->info->height;a->radius=a->info->radius;a->ceilingz=128*FRACUNIT;a->subsector=&sub;a->state=&states[a->info->spawnstate];a->thinker.function.acp1=(actionf_p1)P_MobjThinker;
    a->thinker.prev=thinkercap.prev;a->thinker.next=&thinkercap;thinkercap.prev->next=&a->thinker;thinkercap.prev=&a->thinker;
    a->bnext=cells[0];cells[0]=a;return a;
}
void P_RemoveMobj(mobj_t *a){P_AbyssalForget(a);a->thinker.function.acv=(actionf_v)-1;}
void P_DamageMobj(mobj_t *a,mobj_t *inf,mobj_t *source,int damage){(void)inf;(void)source;a->health-=damage;if(a->health<=0){P_AbyssalDied(a);a->flags=(a->flags&~MF_SHOOTABLE)|MF_CORPSE;}}
void P_DamageMobjAbyssal(mobj_t *a,mobj_t *s,int damage){++damageCalls;P_DamageMobj(a,s,s,damage);}
static void tick(unsigned n){while(n--)P_AbyssalTick();}
static void reset(int on){used=blocked=damageCalls=0;visible=1;memset(cells,0,sizeof(cells));thinkercap.next=thinkercap.prev=&thinkercap;sub.sector=&sector;
    mobjinfo[MT_SKULL].flags=MF_SOLID|MF_SHOOTABLE|MF_FLOAT|MF_NOGRAVITY;mobjinfo[MT_SKULL].height=56*FRACUNIT;mobjinfo[MT_SKULL].radius=16*FRACUNIT;mobjinfo[MT_SKULL].spawnhealth=100;mobjinfo[MT_SKULL].spawnstate=S_SKULL_STND;mobjinfo[MT_SKULL].seestate=S_SKULL_RUN1;
    mobjinfo[MT_UNDEAD]=mobjinfo[MT_SKULL];mobjinfo[MT_UNDEAD].flags=MF_SOLID|MF_SHOOTABLE|MF_COUNTKILL;
    P_AbyssalConfigure(on,5,2,7);P_AbyssalReset();}
static void forceRoll(void){for(uint32_t i=1;;++i){abRandom=i;if(abRoll()%100<5){abRandom=i;return;}}}
static mobj_t *corpse(void){mobj_t *a=P_SpawnMobj(0,0,0,MT_UNDEAD);a->health=0;forceRoll();P_AbyssalDied(a);a->flags=MF_CORPSE;return a;}
static mobj_t *soul(void){mobj_t *c=corpse();assert(P_AbyssalEmerging(c)==58);tick(57);assert(P_AbyssalEmerging(c)==1);tick(1);assert(P_AbyssalEmerging(c)==0);mobj_t *a=&actors[used-1];assert(P_AbyssalId(a)==1&&a->health==125);return a;}
static int visits;static void visit(const mobj_t *a,int kind,int t,void *u){assert(a&&kind>=1&&kind<=4&&t>=0);(void)u;++visits;}
int main(void){unsigned char buf[AB_BYTES];const abyssal_definition_t *def=P_AbyssalDefinition(1);assert(def&&def->rarity==ABYSSAL_RARE&&def->chance==5&&def->health==125&&!P_AbyssalDefinition(999));
    reset(0);uint32_t rng=abRandom;mobj_t *c=P_SpawnMobj(0,0,0,MT_UNDEAD);P_AbyssalDied(c);assert(!abReservations&&abRandom==rng&&!P_AbyssalSave(NULL));P_AbyssalConfigure(1,5,2,7);assert(!abEnabled());P_AbyssalReset();assert(abEnabled());
    reset(1);c=corpse();blocked=1;tick(58);assert(!abReservations&&!P_AbyssalEmerging(c));blocked=0;c=corpse();c->health=100;tick(1);assert(!abReservations);
    reset(1);mobj_t *a=soul();assert(P_AbyssalDeflect(a,1)&&!P_AbyssalImmune(a,0));assert(!P_AbyssalImmune(&actors[0],1));visits=0;P_AbyssalVisitVisuals(visit,NULL);assert(visits==2);
    mobj_t *b=P_SpawnMobj(8*FRACUNIT,0,8*FRACUNIT,MT_SKULL);visible=0;tick(1);assert(a->target!=b);visible=1;tick(18);assert(a->target==b);a->health=90;assert(P_AbyssalContact(a,b));assert(P_AbyssalHolding(a));tick(27);assert(b->health==100);tick(1);assert(b->health<=0&&a->health==115&&!P_AbyssalHolding(a));
    mobj_t *v=P_SpawnMobj(0,0,8*FRACUNIT,MT_UNDEAD);P_AbyssalIgnite(a,v);assert(P_AbyssalBurning(v)==140);tick(35);assert(v->health==97&&damageCalls==1);P_AbyssalIgnite(a,v);tick(140);assert(v->health==85&&damageCalls==5&&!P_AbyssalBurning(v));v->z=100*FRACUNIT;P_AbyssalIgnite(a,v);assert(!P_AbyssalBurning(v));v->z=8*FRACUNIT;P_AbyssalIgnite(a,v);assert(P_AbyssalBurning(v));
    c=corpse();assert(P_AbyssalEmerging(c)==58);assert(P_AbyssalSave(buf)==sizeof(buf));assert(P_AbyssalLoad(buf,sizeof(buf))==sizeof(buf));assert(P_AbyssalId(a)==1&&P_AbyssalBurning(v)==140&&P_AbyssalEmerging(c)==58);assert(P_AbyssalLoad(buf,sizeof(buf)-1)==0);assert(!P_AbyssalId(a));assert(P_AbyssalLoad(buf,sizeof(buf))==sizeof(buf));buf[0]=2;assert(P_AbyssalLoad(buf,sizeof(buf))==sizeof(buf)&&!P_AbyssalId(a));
    reset(1);a=soul();c=corpse();assert(P_AbyssalEmerging(c));mobj_t *d=corpse();assert(!P_AbyssalEmerging(d));tick(58);assert(abActive()==2&&abReservations==2);P_DamageMobj(a,NULL,NULL,200);P_AbyssalForget(a);c=corpse();assert(P_AbyssalEmerging(c));tick(58);assert(abReservations==3);d=corpse();assert(!P_AbyssalEmerging(d));
    reset(1);a=soul();c=&actors[0];c->health=100;c->flags=MF_SHOOTABLE|MF_COUNTKILL;c->health=0;forceRoll();P_AbyssalDied(c);c->flags=MF_CORPSE;assert(abReservations==1&&!P_AbyssalEmerging(c));
    P_AbyssalConfigure(1,999,99,0);assert(abPolicy.abilities==7);P_AbyssalReset();assert(abPolicy.chance==20&&abPolicy.limit==3&&abPolicy.abilities==0);forceRoll();c=corpse();tick(58);a=&actors[used-1];assert(P_AbyssalId(a)&&!P_AbyssalImmune(a,1));b=P_SpawnMobj(0,0,8*FRACUNIT,MT_SKULL);assert(!P_AbyssalContact(a,b));P_AbyssalIgnite(a,b);assert(!P_AbyssalBurning(b));
    reset(1);a=soul();b=P_SpawnMobj(0,0,8*FRACUNIT,MT_SKULL);assert(P_AbyssalContact(a,b));--a->health;tick(1);assert(!P_AbyssalHolding(a)&&b->health==100);P_AbyssalForget(b);assert(a->target!=b);netgame=true;P_AbyssalReset();assert(!abEnabled());netgame=false;
    puts("PASS: registry, map latch, blocked/revived emergence, rarity limits, immunity/deflection, bounded prey search, feeding/healing/interruption, burn refresh/height/timers, save restoration/corruption, disabled/network fallback");return 0;}
