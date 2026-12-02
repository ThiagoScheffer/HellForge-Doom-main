/* Focused native patrol/Fluid/collision fixture. Link real p_map.c,
 * p_maputl.c, p_fluid.c, m_fixed.c; mock only unavailable subsystems/world. */
#include <assert.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "doomstat.h"
#include "p_local.h"
#include "p_fluid.h"
#include "p_fluid_plasma.h"
#include "p_hazard.h"
#include "p_swarm.h"
#include "p_solid.h"
#include "p_digwall.h"
#include "r_state.h"
#include "m_bbox.h"
#include "z_zone.h"
#include "i_system.h"
#include "i_lan.h"
#include "m_arcade.h"
#include "d_deh.h"

skill_t gameskill=sk_medium;
boolean netgame,deathmatch,demoplayback,demorecording;
int leveltime,arcade_active,lan_session,p_fluidfastpistol,validcount;
boolean deh_species_infighting;
state_t states[NUMSTATES];
mobjinfo_t mobjinfo[NUMMOBJTYPES];
static sector_t room[2];
static subsector_t leaf[2];
static line_t wall[1];
static vertex_t verts[2];
sector_t *sectors=room; line_t *lines=wall;
int numsectors=2,numlines=1;
int bmapwidth=16,bmapheight=16;
fixed_t bmaporgx=-1024*FRACUNIT,bmaporgy=-1024*FRACUNIT;
static int32_t blockData[258];
int32_t *blockmap=blockData,*blockmaplump=blockData;
static mobj_t *blockActors[256];mobj_t **blocklinks=blockActors;
static int patched,fluid,seen,combatActions,specialCalls,normalMoves,probeCalls;
static int confined,blocked,split;
static mobj_t playerTarget;

typedef enum {DI_EAST,DI_NORTHEAST,DI_NORTH,DI_NORTHWEST,DI_WEST,DI_SOUTHWEST,DI_SOUTH,DI_SOUTHEAST,DI_NODIR} dirtype_t;
void A_Look(mobj_t *a);
void A_Chase(mobj_t *a){(void)a;++combatActions;}
void A_VileChase(mobj_t *a){(void)a;}
void A_Hoof(mobj_t *a){(void)a;}
void A_Metal(mobj_t *a){(void)a;}
void A_BabyMetal(mobj_t *a){(void)a;}
static void P_PatrolAwareness(mobj_t *a){if(seen){a->target=&playerTarget;P_PatrolRetire(a);P_SetMobjState(a,a->info->seestate);}}
#include "p_patrol.inc"

void A_Look(mobj_t *a){P_PatrolAwareness(a);P_PatrolIdle(a);}
boolean P_SetMobjState(mobj_t *a,statenum_t n){
    actionf_p1 fn;
    a->state=&states[n];a->tics=a->state->tics;a->sprite=a->state->sprite;a->frame=a->state->frame;
    fn=P_PatrolAction(a,a->state->action.acp1);
    if(fn&&!P_FluidChase(a,fn))fn(a);
    return true;
}
void *Z_Malloc(int size,int tag,void *owner){(void)tag;(void)owner;void *p=malloc(size);assert(p);return p;}
void Z_Free(void *p){free(p);}
int P_SwarmDefinitionsPatched(void){return patched;}
void P_SwarmForget(mobj_t *a){(void)a;}
int P_WeakpointBlind(mobj_t *a){(void)a;return 0;}
int P_WeakpointEyeRage(mobj_t *a){(void)a;return 0;}
int P_WeakpointFrenzied(mobj_t *a){(void)a;return 0;}
int P_WeakpointFeeding(mobj_t *a){(void)a;return 0;}
int P_WeakpointImmobilized(mobj_t *a){(void)a;return 0;}
int P_FluidIonStunned(const mobj_t *a){(void)a;return 0;}
fixed_t P_WeakpointWalkSpeed(mobj_t *a,fixed_t speed){(void)a;return speed;}
hazard_kind_t P_HazardFloorKind(int flat){return flat==99?HAZARD_LAVA:HAZARD_NONE;}
int M_CheckParm(char *s){return fluid&&!strcmp(s,"-fluidmonsters");}
boolean P_Move(mobj_t *a){(void)a;++normalMoves;return true;}
subsector_t *R_PointInSubsector(fixed_t x,fixed_t y){(void)y;return &leaf[split&&x>=0];}
int SV_Active(void){return 0;}
int SV_MapPosition(mobj_t *a,fixed_t x,fixed_t y){(void)a;(void)x;(void)y;return 0;}
int SV_Position(mobj_t *a,fixed_t x,fixed_t y,fixed_t *f,fixed_t *c){(void)a;(void)x;(void)y;(void)f;(void)c;return 1;}
int P_GlobalDigEnabled(void){return 0;}
int P_GlobalDigFit(int l,int s,mobj_t *a,fixed_t x,fixed_t y){(void)l;(void)s;(void)a;(void)x;(void)y;return 0;}
int P_GlobalDigRetreat(int l,int s,mobj_t *a,fixed_t x,fixed_t y){(void)l;(void)s;(void)a;(void)x;(void)y;return 0;}
int P_GlobalDigBreachSupportRoom(int s){(void)s;return -1;}
void P_GlobalDigBreachRoomBounds(int s,float *f,float *c){(void)s;(void)f;(void)c;abort();}
int P_GlobalDigPosition(mobj_t *a,fixed_t x,fixed_t y,int *s){(void)a;(void)s;++probeCalls;return !blocked&&(!confined||(llabs(x)<=24*FRACUNIT&&llabs(y)<=24*FRACUNIT));}
void P_GlobalDigFlatHeights(mobj_t *a,fixed_t x,fixed_t y,int s,fixed_t *f,fixed_t *c){(void)a;(void)x;(void)y;(void)s;(void)f;(void)c;}
fixed_t P_GlobalDigBreachStepFloor(mobj_t *a,fixed_t x,fixed_t y,fixed_t f){(void)a;(void)x;(void)y;return f;}
int P_ArenaBlocks(mobj_t *a,fixed_t x,fixed_t y){(void)a;(void)x;(void)y;return 0;}
void P_CrossSpecialLine(int n,int side,mobj_t *a){(void)n;(void)side;(void)a;++specialCalls;}
void P_TacticsChargeBlocked(mobj_t *a){(void)a;abort();}
void P_DamageMobj(mobj_t *a,mobj_t *b,mobj_t *c,int d){(void)a;(void)b;(void)c;(void)d;abort();}
int P_WeakpointCanHitSpecies(mobj_t *a,mobj_t *b){(void)a;(void)b;return 0;}
int P_WeakpointThermalPass(mobj_t *a,mobj_t *b){(void)a;(void)b;return 0;}
void P_GlobalDigMonsterContact(mobj_t *a,fixed_t x,fixed_t y){(void)a;(void)x;(void)y;abort();}
void SV_MonsterContact(mobj_t *a,mobj_t *b){(void)a;(void)b;abort();}
void P_WeakpointProjectileHit(mobj_t *a,mobj_t *b,int d){(void)a;(void)b;(void)d;abort();}
void P_TouchSpecialThing(mobj_t *a,mobj_t *b){(void)a;(void)b;abort();}
int P_Random(void){fprintf(stderr,"Unexpected gameplay RNG\n");abort();}
void I_Error(char *fmt,...){va_list a;va_start(a,fmt);vfprintf(stderr,fmt,a);va_end(a);abort();}

static void endFixture(void){P_FluidReset();free(patrolSectors);free(patrolLines);P_PatrolReset();}
static void fixture(int population,skill_t skill,int option,int special,int tag){
    int i;
    endFixture();memset(room,0,sizeof(room));memset(wall,0,sizeof(wall));memset(blockActors,0,sizeof(blockActors));
    gameskill=skill;p_monsterpatrols=option;leveltime=0;netgame=deathmatch=demoplayback=demorecording=0;arcade_active=lan_session=patched=0;
    confined=blocked=split=seen=fluid=specialCalls=combatActions=normalMoves=probeCalls=0;
    for(i=0;i<2;++i){room[i].ceilingheight=128*FRACUNIT;leaf[i].sector=&room[i];}
    room[0].tag=tag;
    for(i=0;i<256;++i)blockData[i]=256;blockData[256]=0;blockData[257]=-1;
    verts[0]=(vertex_t){0,-512*FRACUNIT};verts[1]=(vertex_t){0,512*FRACUNIT};
    wall[0].v1=&verts[0];wall[0].v2=&verts[1];wall[0].dy=1024*FRACUNIT;wall[0].slopetype=ST_VERTICAL;
    wall[0].bbox[BOXLEFT]=wall[0].bbox[BOXRIGHT]=0;wall[0].bbox[BOXBOTTOM]=verts[0].y;wall[0].bbox[BOXTOP]=verts[1].y;
    wall[0].frontsector=&room[0];wall[0].backsector=&room[1];wall[0].flags=ML_TWOSIDED;wall[0].sidenum[1]=1;wall[0].special=special;
    states[S_POSS_STND]=(state_t){SPR_POSS,0,10,{(actionf_p1)A_Look},S_POSS_STND,0,0};
    states[S_POSS_RUN1]=(state_t){SPR_POSS,1,4,{(actionf_p1)A_Chase},S_POSS_RUN1,0,0};
    mobjinfo[MT_POSSESSED].flags=mobjinfo[MT_SHOTGUY].flags=mobjinfo[MT_CHAINGUY].flags=mobjinfo[MT_SERGEANT].flags=mobjinfo[MT_SHADOWS].flags=MF_COUNTKILL|MF_SOLID|MF_SHOOTABLE;
    for(i=0;i<population;++i)P_PatrolCountOriginal(i%2?MT_POSSESSED:MT_SKULL);
    P_PatrolMapReady();patrolRandom=12345;
}
static void actorInit(mobj_t *a,mobjtype_t type,int x,int y,int ambush){
    memset(a,0,sizeof(*a));a->type=type;a->info=&mobjinfo[type];a->info->spawnstate=S_POSS_STND;a->info->seestate=S_POSS_RUN1;a->info->speed=8;
    a->x=x*FRACUNIT;a->y=y*FRACUNIT;a->radius=20*FRACUNIT;a->height=56*FRACUNIT;a->ceilingz=128*FRACUNIT;a->health=20;
    a->flags=MF_COUNTKILL|MF_SOLID|MF_SHOOTABLE|(ambush?MF_AMBUSH:0);a->spawnpoint.type=3004;a->spawnpoint.x=x;a->spawnpoint.y=y;a->spawnpoint.options=ambush?MTF_AMBUSH:0;
    patrolSetIdle(a);P_SetThingPosition(a);
}
static void runTic(mobj_t *a){
    ++leveltime;P_PatrolTick(a);P_FluidTick(a);
    if(--a->tics<=0)P_SetMobjState(a,a->state->nextstate);
}
static void untilWalking(mobj_t *a){int end=leveltime+2500;while(!P_PatrolWalking(a)&&leveltime<end)runTic(a);assert(P_PatrolWalking(a));}
static void untilPause(mobj_t *a){int end=leveltime+1000;while(P_PatrolWalking(a)&&leveltime<end)runTic(a);assert(!P_PatrolWalking(a));assert(patrolFind(a,0)->phase==PATROL_WAIT);}
static void testCycle(int fluidOn){
    mobj_t a,copy;patrol_t *p;int i,start;
    fixture(299,sk_medium,1,0,0);fluid=fluidOn;actorInit(&a,MT_POSSESSED,-128,0,0);
    A_Look(&a);p=patrolFind(&a,0);assert(p&&p->due>=350&&p->due<=700);
    start=(int)p->due;while(leveltime<start-1)runTic(&a);assert(a.x==-128*FRACUNIT&&a.y==0);
    untilWalking(&a);assert(p->count>=4&&p->count<=PATROL_PATH&&p->next>0);
    assert(patrolDistance(PATROL_CENTER)==0);
    copy=a;P_PatrolNormalizeSave(&a,&copy);assert(copy.state==&states[S_POSS_STND]&&a.state==&states[S_POSS_RUN1]);assert(copy.x==a.x&&copy.y==a.y&&copy.health==a.health&&copy.spawnpoint.x==a.spawnpoint.x);
    untilPause(&a);assert(p->reverse&&p->due-(uint32_t)leveltime>=350&&p->due-(uint32_t)leveltime<=700);
    untilWalking(&a);untilPause(&a);assert(a.x==-128*FRACUNIT&&a.y==0&&!p->reverse);
    assert(!normalMoves&&!combatActions&&!specialCalls);for(i=0;i<1000;++i){uint32_t d=patrolPause();assert(d>=350&&d<=700);}
    P_PatrolForget(&a);assert(!P_PatrolWalking(&a)&&!patrolFind(&a,0));
}
static void testGate(void){
    mobj_t a;int i;const mobjtype_t eligible[]={MT_POSSESSED,MT_SHOTGUY,MT_CHAINGUY,MT_SERGEANT};
    for(i=0;i<4;++i){fixture(1,sk_medium,1,0,0);actorInit(&a,eligible[i],-128,0,0);A_Look(&a);assert(patrolFind(&a,0));}
    fixture(300,sk_medium,1,0,0);actorInit(&a,MT_POSSESSED,-128,0,0);A_Look(&a);assert(!patrolFind(&a,0));
    fixture(1,sk_nightmare,1,0,0);actorInit(&a,MT_POSSESSED,-128,0,0);A_Look(&a);assert(!patrolFind(&a,0));
    fixture(1,sk_medium,0,0,0);actorInit(&a,MT_POSSESSED,-128,0,0);A_Look(&a);assert(!patrolFind(&a,0));p_monsterpatrols=1;A_Look(&a);assert(patrolFind(&a,0));
    fixture(1,sk_medium,1,0,0);actorInit(&a,MT_SHADOWS,-128,0,0);A_Look(&a);assert(!patrolFind(&a,0));
    fixture(1,sk_medium,1,0,0);actorInit(&a,MT_POSSESSED,-128,0,1);A_Look(&a);assert(!patrolFind(&a,0));
    fixture(1,sk_medium,1,0,0);actorInit(&a,MT_POSSESSED,-128,0,0);netgame=1;A_Look(&a);assert(!patrolFind(&a,0));netgame=0;lan_session=1;A_Look(&a);assert(!patrolFind(&a,0));lan_session=0;arcade_active=1;A_Look(&a);assert(!patrolFind(&a,0));arcade_active=0;demoplayback=1;A_Look(&a);assert(!patrolFind(&a,0));demoplayback=0;demorecording=1;A_Look(&a);assert(!patrolFind(&a,0));demorecording=0;patched=1;A_Look(&a);assert(!patrolFind(&a,0));
}
static void testGeometry(void){
    mobj_t a;int i,before;
    fixture(1,sk_medium,1,39,0);actorInit(&a,MT_POSSESSED,-8,0,0);
    assert(!P_PatrolProbePosition(&a,-4*FRACUNIT,0));assert(!P_TryPatrolMove(&a,4*FRACUNIT,0));assert(a.x==-8*FRACUNIT&&specialCalls==0);
    assert(P_TryMove(&a,4*FRACUNIT,0));assert(specialCalls==1); /* normal combat movement unchanged */
    wall[0].special=0;assert(!P_TryPatrolMove(&a,-4*FRACUNIT,0)); /* map snapshot survives consumed trigger */
    fixture(1,sk_medium,1,0,7);actorInit(&a,MT_POSSESSED,-128,0,0);A_Look(&a);assert(patrolFind(&a,0)->phase==PATROL_RETIRED);
    fixture(1,sk_medium,1,0,0);actorInit(&a,MT_POSSESSED,-128,0,0);room[0].specialdata=&room[0];A_Look(&a);assert(patrolFind(&a,0)->phase==PATROL_RETIRED);
    fixture(1,sk_medium,1,0,0);actorInit(&a,MT_POSSESSED,-128,0,0);room[0].floorpic=99;A_Look(&a);assert(patrolFind(&a,0)->phase==PATROL_RETIRED);
    fixture(1,sk_medium,1,0,0);actorInit(&a,MT_POSSESSED,0,0,0);confined=1;A_Look(&a);
    for(i=0;i<1200;++i){before=probeCalls;runTic(&a);assert(probeCalls-before<=PATROL_EDGES_PER_TIC*8);}
    assert(patrolFind(&a,0)->phase==PATROL_RETIRED&&a.x==0&&a.y==0);before=probeCalls;for(i=0;i<100;++i)runTic(&a);assert(before==probeCalls);
}
static void testExtendedEligibilityAndSearch(void){
    const int safe[]={0,1,2,3,8,12,13,17};
    const int unsafe[]={4,5,7,9,11,16,1|32,8|128,17|256};
    mobj_t a; patrol_t *p; int i, before, end;
    for(i=0;i<(int)(sizeof(safe)/sizeof(safe[0]));++i){
        fixture(1,sk_medium,1,0,0);room[0].special=safe[i];
        assert(P_PatrolSectorSafe(&room[0]));
        patrolSectors[0]=!patrolSafeSpecial(room[0].special);
        assert(P_PatrolSectorSafe(&room[0]));
    }
    for(i=0;i<(int)(sizeof(unsafe)/sizeof(unsafe[0]));++i){
        fixture(1,sk_medium,1,0,0);room[0].special=unsafe[i];
        assert(!P_PatrolSectorSafe(&room[0]));
        patrolSectors[0]=!patrolSafeSpecial(room[0].special);room[0].special=0;
        assert(!P_PatrolSectorSafe(&room[0]));
    }
    fixture(1,sk_medium,1,0,0);room[0].floordata=&room[0];
    assert(!P_PatrolSectorSafe(&room[0]));
    for(i=0;i<2;++i){
        fixture(1,sk_medium,1,0,0);fluid=i;actorInit(&a,MT_POSSESSED,-128,0,0);
        A_Look(&a);p=patrolFind(&a,0);patrolStartSearch(p);
        patrolSearch.desired=16;patrolSearch.goalX=16;patrolSearch.goalY=0;
        end=leveltime+700;
        while(patrolSearch.owner&&leveltime<end){++leveltime;before=probeCalls;P_PatrolTick(&a);assert(probeCalls-before<=32);}
        assert(!patrolSearch.owner&&p->count>1);
        assert(llabs((int64_t)p->x[p->count-1]-p->x[0])+llabs((int64_t)p->y[p->count-1]-p->y[0])==512*FRACUNIT);
    }
    fixture(1,sk_medium,1,0,0);actorInit(&a,MT_POSSESSED,-128,0,0);
    A_Look(&a);p=patrolFind(&a,0);patrolStartSearch(p);
    patrolSearch.desired=16;patrolSearch.goalX=16;patrolSearch.goalY=0;
    while(patrolSearch.owner && patrolSearch.fallback<0){++leveltime;P_PatrolTick(&a);}
    before=patrolSearch.fallback;patrolFinishSearch(p,before);
    assert(p->count>=4&&p->phase==PATROL_WAIT);
}
static void testInterrupt(void){
    mobj_t a,copy;fixed_t x,y;
    fixture(1,sk_medium,1,0,0);fluid=1;actorInit(&a,MT_POSSESSED,-128,0,0);untilWalking(&a);x=a.x;y=a.y;p_monsterpatrols=0;runTic(&a);assert(a.x==x&&a.y==y&&a.state==&states[S_POSS_STND]);
    p_monsterpatrols=1;untilWalking(&a);seen=1;while(!a.target)runTic(&a);assert(!P_PatrolWalking(&a)&&combatActions>0);copy=a;P_PatrolNormalizeSave(&a,&copy);assert(copy.state==a.state&&copy.target==a.target);
    fixture(1,sk_medium,1,0,0);fluid=1;actorInit(&a,MT_POSSESSED,-128,0,0);untilWalking(&a);x=a.x;y=a.y;blocked=1;runTic(&a);assert(!P_PatrolWalking(&a)&&a.x==x&&a.y==y&&!normalMoves);
    fixture(1,sk_medium,1,0,0);fluid=1;actorInit(&a,MT_POSSESSED,-128,0,0);untilWalking(&a);P_PatrolRetire(&a);assert(!P_PatrolWalking(&a)&&a.state==&states[S_POSS_STND]);
}
static void testSharedPlannerAndReload(void){
    mobj_t a,b,copy;int i,before;
    fixture(2,sk_medium,1,0,0);actorInit(&a,MT_POSSESSED,-128,-128,0);actorInit(&b,MT_SHOTGUY,128,128,0);
    A_Look(&a);A_Look(&b);patrolFind(&a,0)->due=patrolFind(&b,0)->due=0;
    A_Look(&a);A_Look(&b);assert(patrolSearch.owner==patrolFind(&a,0));assert(patrolFind(&b,0)->phase==PATROL_WAIT);
    for(i=0;i<700&&patrolSearch.owner;++i){++leveltime;before=probeCalls;P_PatrolTick(&a);P_PatrolTick(&a);P_PatrolTick(&b);assert(probeCalls-before<=PATROL_EDGES_PER_TIC*8);}
    assert(!patrolSearch.owner&&patrolFind(&a,0)->count>=4);
    A_Look(&b);assert(patrolSearch.owner==patrolFind(&b,0));P_PatrolForget(&b);assert(!patrolSearch.owner);
    A_Look(&a);assert(P_PatrolWalking(&a));copy=a;P_PatrolNormalizeSave(&a,&copy);
    fixture(2,sk_medium,1,0,0);assert(!patrolFind(&a,0));a=copy;a.snext=a.sprev=a.bnext=a.bprev=NULL;P_SetThingPosition(&a);
    A_Look(&a);assert(patrolFind(&a,0)->phase==PATROL_WAIT&&patrolFind(&a,0)->count==0);
    assert(a.x==copy.x&&a.y==copy.y&&a.health==copy.health&&a.spawnpoint.x==copy.spawnpoint.x);
}
int main(void){testGate();testGeometry();testExtendedEligibilityAndSearch();testCycle(0);testCycle(1);testInterrupt();testSharedPlannerAndReload();endFixture();puts("monster patrol native fixture: PASS");return 0;}
