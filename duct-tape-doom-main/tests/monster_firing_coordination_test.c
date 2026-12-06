/* Focused test of the actual engine include, with a small mock blockmap.
 * No WAD/renderer needed. Reference stepper deliberately does not call the
 * analytic clipping/corridor code. */
#include <assert.h>
#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "doomdef.h"
#include "doomstat.h"
#include "p_local.h"
#include "p_weakpoints.h"
#include "p_abyssal.h"
#include "p_imp_avoidance.h"
#include "d_deh.h"
#include "i_lan.h"
#include "m_arcade.h"
#include "p_swarm.h"
#include "performance_engine.h"
#include "r_state.h"
#include "s_sound.h"
#include "sounds.h"
#include "m_random.h"

boolean netgame, deathmatch, demoplayback, demorecording, deh_species_infighting;
int arcade_active,lan_session,leveltime,p_wp_injuries;
fixed_t bmaporgx,bmaporgy;
int bmapwidth=64,bmapheight=64;
static mobj_t *blocks[64*64];
mobj_t **blocklinks=blocks;
mobjinfo_t mobjinfo[NUMMOBJTYPES];
fixed_t *finecosine=&finesine[FINEANGLES/4];
static uint64_t counters[HFCount_Count];
static void count(unsigned id,uint64_t n){assert(id<HFCount_Count);counters[id]+=n;}
static uint64_t begin(unsigned phase){assert(phase==HFPerf_MonsterFire);return 1;}
static void end(uint64_t token){assert(token==1);}
static HFPerfHooks hooks={begin,end,count,NULL,1,NULL};
const HFPerfHooks *hf_perf_hooks=&hooks;
static int patched,tactics,aggressive,frenzy,furious,risk;
static mobj_t *variant;
static int variantId;
int P_SwarmDefinitionsPatched(void){return patched;}
boolean P_TacticsEnabled(void){return tactics;}
boolean P_AggressiveEnabled(void){return aggressive;}
int P_WeakpointFrenzied(mobj_t *a){(void)a;return frenzy;}
int P_AbyssalFurious(const mobj_t *a){(void)a;return furious;}
angle_t P_WeakpointAttackOffset(mobj_t *a){(void)a;return 0;}
int P_WeakpointImpSpeciesRisk(mobj_t *a,mobj_t *b){(void)a;(void)b;return risk;}
int P_AbyssalId(const mobj_t *a){return a==variant?variantId:0;}
int P_AbyssalModuleSpeciesMatch(const mobj_t *a,const mobj_t *b,int stock){int x=P_AbyssalId(a),y=P_AbyssalId(b);return (x||y)?x==y:stock;}
fixed_t FixedMul(fixed_t a,fixed_t b){return (fixed_t)(((int64_t)a*b)>>FRACBITS);}
fixed_t P_AproxDistance(fixed_t a,fixed_t b){a=abs(a);b=abs(b);return a+b-((a<b?a:b)>>1);}
angle_t R_PointToAngle2(fixed_t x,fixed_t y,fixed_t tx,fixed_t ty){double a=atan2((double)ty-y,(double)tx-x);if(a<0)a+=6.283185307179586;return (angle_t)(a*(4294967296.0/6.283185307179586));}
boolean P_BlockThingsIterator(int x,int y,boolean(*fn)(mobj_t *)){
    if(x<0||x>=bmapwidth||y<0||y>=bmapheight)return true;
    for(mobj_t *a=blocks[y*bmapwidth+x];a;a=a->bnext)if(!fn(a))return false;
    return true;
}
#include "p_monster_fire.inc"

static player_t player;
static mobj_t target,source,ally,other;
static uint32_t rng=0x5f37a391;
static unsigned rnd(unsigned max){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng%max;}
static void actor(mobj_t *a,int type,int x,int y,int z){
    memset(a,0,sizeof *a);a->type=type;a->x=x*FRACUNIT;a->y=y*FRACUNIT;a->z=z*FRACUNIT;
    a->health=100;a->radius=20*FRACUNIT;a->height=56*FRACUNIT;a->info=&mobjinfo[type];a->flags=MF_SOLID|MF_SHOOTABLE;a->target=&target;
}
static void linkActor(mobj_t *a){
    int64_t bx=((int64_t)a->x-bmaporgx)>>MAPBLOCKSHIFT,by=((int64_t)a->y-bmaporgy)>>MAPBLOCKSHIFT;
    if(bx>=0&&by>=0&&bx<bmapwidth&&by<bmapheight){a->bnext=blocks[by*bmapwidth+bx];blocks[by*bmapwidth+bx]=a;}
}
static void reset(void){
    memset(blocks,0,sizeof blocks);memset(counters,0,sizeof counters);
    P_MonsterFireReset();P_SetImpFireballAvoidance(1);leveltime=100;
    patched=tactics=aggressive=frenzy=furious=risk=p_wp_injuries=0;netgame=lan_session=deathmatch=demoplayback=demorecording=arcade_active=deh_species_infighting=0;
    variant=NULL;variantId=0;bmaporgx=bmaporgy=-4096*FRACUNIT;
    actor(&target,MT_PLAYER,700,0,0);target.player=&player;target.target=NULL;target.radius=16*FRACUNIT;
    actor(&source,MT_TROOP,0,0,0);actor(&ally,MT_TROOP,100,0,0);actor(&other,MT_HEAD,50,0,0);
}
static void projectile(int type,int speed){mobjinfo[type].flags=MF_MISSILE|MF_NOGRAVITY;mobjinfo[type].speed=speed*FRACUNIT;mobjinfo[type].radius=6*FRACUNIT;mobjinfo[type].height=8*FRACUNIT;}
static int launch(int type){return P_MonsterFireLaunchAllowed(&source,type,0,0,0,0,0,0);}
static void test_policy(void){
    const int species[]={MT_TROOP,MT_HEAD,MT_BRUISER,MT_KNIGHT,MT_UNDEAD,MT_FATSO,MT_BABY,MT_CYBORG};
    const int shots[]={MT_TROOPSHOT,MT_HEADSHOT,MT_BRUISERSHOT,MT_BRUISERSHOT,MT_TRACER,MT_FATSHOT,MT_ARACHPLAZ,MT_ROCKET};
    for(unsigned i=0;i<sizeof species/sizeof *species;++i){
        reset();source.type=ally.type=species[i];source.info=ally.info=&mobjinfo[species[i]];
        /* Revenant prediction is deliberately bounded to its near launch. */
        if(shots[i]==MT_TRACER)ally.x=55*FRACUNIT;
        linkActor(&ally);assert(!P_MonsterFireLaunchAllowed(&source,shots[i],shots[i]==MT_TRACER?16*FRACUNIT:0,0,0,0,0,0));
        assert(counters[HFCount_MonsterFireBlockedLaunch]==1);
        ally.health=0;assert(P_MonsterFireLaunchAllowed(&source,shots[i],shots[i]==MT_TRACER?16*FRACUNIT:0,0,0,0,0,0));
    }
    reset();linkActor(&ally);linkActor(&other);assert(launch(MT_TROOPSHOT)); /* other species first */
    reset();linkActor(&ally);other.x=ally.x;linkActor(&other);assert(launch(MT_TROOPSHOT)); /* tie */
    reset();linkActor(&ally);other.x=200*FRACUNIT;linkActor(&other);assert(!launch(MT_TROOPSHOT));
    reset();linkActor(&ally);ally.z=80*FRACUNIT;assert(launch(MT_TROOPSHOT));
    reset();source.type=MT_KNIGHT;ally.type=MT_BRUISER;linkActor(&ally);assert(!launch(MT_BRUISERSHOT));
    reset();variant=&ally;variantId=ABYSSAL_CARRIONNETTE;linkActor(&ally);assert(launch(MT_TROOPSHOT));
    reset();source.type=ally.type=MT_CYBORG;ally.x=target.x-60*FRACUNIT;linkActor(&ally);assert(launch(MT_ROCKET)); /* player within blast */
    reset();linkActor(&ally);P_SetImpFireballAvoidance(0);assert(launch(MT_TROOPSHOT));assert(!counters[HFCount_MonsterFireQueries]);
    P_SetImpFireballAvoidance(1);netgame=1;assert(launch(MT_TROOPSHOT));netgame=0;lan_session=1;assert(launch(MT_TROOPSHOT));lan_session=0;demoplayback=1;assert(launch(MT_TROOPSHOT));demoplayback=0;demorecording=1;assert(launch(MT_TROOPSHOT));demorecording=0;arcade_active=1;assert(launch(MT_TROOPSHOT));arcade_active=0;deathmatch=1;assert(launch(MT_TROOPSHOT));deathmatch=0;
    deh_species_infighting=1;assert(launch(MT_TROOPSHOT));deh_species_infighting=0;risk=1;assert(launch(MT_TROOPSHOT));risk=0;frenzy=1;assert(launch(MT_TROOPSHOT));frenzy=0;furious=1;assert(launch(MT_TROOPSHOT));furious=0;target.flags|=MF_SHADOW;assert(launch(MT_TROOPSHOT));
    reset();linkActor(&ally);source.target=&other;assert(launch(MT_TROOPSHOT)); /* deliberate infighting */
    reset();linkActor(&ally);projectile(MT_TROOPSHOT,20);assert(!launch(MT_TROOPSHOT));
    reset();source.x=700*FRACUNIT;target.x=0;ally.x=600*FRACUNIT;linkActor(&ally);assert(!launch(MT_TROOPSHOT)); /* negative-axis no split */
    reset();source.y=-700*FRACUNIT;target.x=0;ally.x=0;ally.y=-600*FRACUNIT;linkActor(&ally);assert(!launch(MT_TROOPSHOT));
    reset();source.type=ally.type=MT_CHAINGUY;assert(mfireHitscanBlocked(&source,&ally));assert(!mfireHitscanBlocked(&source,&other));assert(!mfireHitscanBlocked(&source,&target));
    source.target=&other;assert(!mfireHitscanBlocked(&source,&ally));
    reset();linkActor(&ally);mfireBudgetTic=(uint32_t)leveltime;mfireActors=MFIRE_TIC_ACTORS;assert(launch(MT_TROOPSHOT));assert(counters[HFCount_MonsterFireBudget]);
    reset();linkActor(&ally);assert(mfireStartBlocked(&source));assert(!mfireStartReady(&source));leveltime+=2;assert(mfireStartReady(&source));P_MonsterFireForget(&source);assert(mfireStartReady(&source));
}
/* Native attack functions are extracted verbatim by the test runner.
 * Mock only side effects and aim; the real policy and action branches run. */
static int spawned,aims,shots,sounds,flashes,damageCalls,melee,randomCalls,beginAttack,endAttack;
static mobj_t projectileBodies[8],*aimed;
mobj_t *linetarget;
static void muzzle(mobj_t *a,int weapon,int proj){(void)a;(void)weapon;(void)proj;++flashes;}
void (*R_MuzzleFlash)(mobj_t *,int,int)=muzzle;
void S_StartSound(void *origin,int id){(void)origin;(void)id;++sounds;}
int P_Random(void){++randomCalls;return 42;}
void A_FaceTarget(mobj_t *a){if(a->target)a->angle=R_PointToAngle2(a->x,a->y,a->target->x,a->target->y);}
static void P_AggressiveShotBegin(mobj_t *a){(void)a;}
static void P_AggressiveShotEnd(mobj_t *a){(void)a;}
fixed_t P_AimLineAttack(mobj_t *a,angle_t angle,fixed_t range){(void)a;(void)angle;(void)range;++aims;linetarget=aimed;return 0;}
static fixed_t P_TacticsHitscanSlope(mobj_t *a,fixed_t slope){(void)a;return slope;}
void P_LineAttack(mobj_t *a,angle_t angle,fixed_t range,fixed_t slope,int damage){(void)a;(void)angle;(void)range;(void)slope;(void)damage;++shots;}
void P_PhotoEvent(int event,mobj_t *a){(void)event;(void)a;}
void P_TacticsFired(mobj_t *a){(void)a;}
angle_t P_TacticsFatSpread(mobj_t *a){(void)a;return ANG90/8;}
int P_AbyssalModuleAttack(mobj_t *a){(void)a;return 0;}
int P_AbyssalMarineAttack(mobj_t *a){(void)a;return 0;}
int P_AbyssalHellAttack(mobj_t *a){(void)a;return 0;}
int P_WeakpointFeedingAttack(mobj_t *a){(void)a;return 0;}
int P_WeakpointBlind(mobj_t *a){(void)a;return 0;}
void P_WeakpointBlindAim(mobj_t *a,angle_t *yaw,fixed_t *slope){(void)a;*yaw=0;*slope=0;}
void P_WeakpointAttackBegin(mobj_t *a){(void)a;++beginAttack;}
void P_WeakpointAttackEnd(mobj_t *a){(void)a;++endAttack;}
boolean P_CheckMeleeRange(mobj_t *a){(void)a;return melee;}
void P_DamageMobj(mobj_t *a,mobj_t *inflictor,mobj_t *sourceActor,int damage){(void)a;(void)inflictor;(void)sourceActor;(void)damage;++damageCalls;}
mobj_t *P_SpawnMissile(mobj_t *a,mobj_t *dest,mobjtype_t type){
    assert(dest&&spawned<8);mobj_t *m=&projectileBodies[spawned++];memset(m,0,sizeof *m);m->info=&mobjinfo[type];m->z=a->z+32*FRACUNIT;m->angle=R_PointToAngle2(a->x,a->y,dest->x,dest->y);m->momx=FixedMul(m->info->speed,finecosine[m->angle>>ANGLETOFINESHIFT]);m->momy=FixedMul(m->info->speed,finesine[m->angle>>ANGLETOFINESHIFT]);return m;
}
mobj_t *P_SpawnMissileDirectional(mobj_t *a,mobjtype_t type,angle_t yaw,fixed_t slope){(void)yaw;(void)slope;return P_SpawnMissile(a,a->target,type);}
#include "monster_firing_native_actions.inc"
static void resetActions(void){reset();spawned=aims=shots=sounds=flashes=damageCalls=melee=randomCalls=beginAttack=endAttack=0;aimed=&target;}
static void test_native_actions(void){
    void (*hitscan[])(mobj_t *)={A_PosAttack,A_SPosAttack,A_CPosAttack};
    const int types[]={MT_POSSESSED,MT_SHOTGUY,MT_CHAINGUY},pellets[]={1,3,1};
    for(int i=0;i<3;++i){
        resetActions();source.type=ally.type=types[i];aimed=&ally;hitscan[i](&source);
        assert(aims==1&&shots==0&&sounds==0&&flashes==0&&randomCalls==0);
        aimed=&other;hitscan[i](&source);assert(aims==2&&shots==pellets[i]&&sounds==1&&flashes==1);
        resetActions();source.type=ally.type=types[i];aimed=&ally;P_SetImpFireballAvoidance(0);hitscan[i](&source);
        assert(aims==1&&shots==pellets[i]&&sounds==1&&flashes==1);
    }
    resetActions();source.type=ally.type=MT_TROOP;linkActor(&ally);A_TroopAttack(&source);assert(!spawned);
    melee=1;A_TroopAttack(&source);assert(!spawned&&damageCalls==1); /* melee independent */
    resetActions();source.type=ally.type=MT_CYBORG;linkActor(&ally);A_CyberAttack(&source);assert(!spawned&&beginAttack==1&&endAttack==1);
    resetActions();source.type=ally.type=MT_UNDEAD;ally.x=55*FRACUNIT;linkActor(&ally);A_SkelMissile(&source);assert(!spawned&&source.z==0);
    memset(blocks,0,sizeof blocks);A_SkelMissile(&source);assert(spawned==1&&source.z==0&&projectileBodies[0].tracer==&target&&projectileBodies[0].z==48*FRACUNIT);
    void (*fat[])(mobj_t *)={A_FatAttack1,A_FatAttack2,A_FatAttack3};
    for(int i=0;i<3;++i){
        resetActions();source.type=ally.type=MT_FATSO;ally.x=28*FRACUNIT;linkActor(&ally);fat[i](&source);assert(!spawned&&beginAttack==1&&endAttack==1);
        resetActions();source.type=MT_FATSO;fat[i](&source);assert(spawned==2&&beginAttack==1&&endAttack==1);
    }
    resetActions();source.type=MT_CHAINGUY;ally.type=MT_TROOP;other.type=MT_HEAD;ally.x=other.x=20*FRACUNIT;
    assert(P_MonsterFireDischargeAllowed(&ally)&&P_MonsterFireDischargeAllowed(&other));A_CPosAttack(&source);assert(!aims&&!shots&&!sounds&&!flashes);
    puts("Native attack actions: hitscan side effects, melee, rocket, tracer, Mancubus volleys, and group veto PASS");
}
static void test_groups(void){
    reset();mobj_t a[64];const int species[]={MT_TROOP,MT_HEAD,MT_BRUISER,MT_KNIGHT,MT_UNDEAD,MT_FATSO,MT_BABY,MT_CYBORG,MT_SPIDER,MT_WOLFSS,MT_CHAINGUY,MT_POSSESSED,MT_SHOTGUY};
    for(int i=0;i<64;++i)actor(&a[i],species[i%13],10+i%8,10+i/8,0);
    int starts=0,launches=0;
    for(int i=0;i<64;++i){assert(mfireRanged(&a[i]));if(mfireStartReady(&a[i]))starts+=mfireGroup(&a[i],0,1);launches+=P_MonsterFireDischargeAllowed(&a[i]);}
    assert(starts==2&&launches==2);assert(counters[HFCount_MonsterFireStartDeferred]==62&&counters[HFCount_MonsterFireLaunchDeferred]==62);
    for(int i=0;i<12;++i)assert(P_MonsterFireDischargeAllowed(&a[0])); /* native burst */
    leveltime+=4;assert(!P_MonsterFireDischargeAllowed(&a[0]));assert(P_MonsterFireDischargeAllowed(&a[2]));assert(P_MonsterFireDischargeAllowed(&a[3]));assert(!P_MonsterFireDischargeAllowed(&a[4]));
    a[4].x=300*FRACUNIT;assert(P_MonsterFireDischargeAllowed(&a[4]));a[5].z=130*FRACUNIT;assert(P_MonsterFireDischargeAllowed(&a[5]));
    a[6].target=&other;assert(P_MonsterFireDischargeAllowed(&a[6]));
    a[7].type=MT_SKULL;assert(P_MonsterFireDischargeAllowed(&a[7]));a[8].type=MT_PAIN;assert(P_MonsterFireDischargeAllowed(&a[8]));a[9].type=MT_BOSSSPIT;assert(P_MonsterFireDischargeAllowed(&a[9]));
    P_MonsterFireReset();assert(P_MonsterFireDischargeAllowed(&a[0]));assert(P_MonsterFireDischargeAllowed(&a[1]));assert(!P_MonsterFireDischargeAllowed(&a[2]));
    P_SetImpFireballAvoidance(0);for(int i=0;i<64;++i)assert(P_MonsterFireDischargeAllowed(&a[i]));P_SetImpFireballAvoidance(1);assert(P_MonsterFireDischargeAllowed(&a[2]));
    printf("Mixed group: %d/64 starts, %d/64 distinct shooters per window; burst, rotation, locality and reset PASS\n",starts,launches);
}
/* Slow discrete oracle: literally reproduce spawn and XYMovement's positive
 * substep rule, using independent overlap/candidate-cell checks. */
static int oracleSample(const mfire_query_t *q,const mobj_t *a,int64_t x,int64_t y,int64_t z){
    int64_t dx=llabs(x-a->x),dy=llabs(y-a->y),r=q->radius+a->radius;
    int64_t bx=((int64_t)a->x-bmaporgx)>>MAPBLOCKSHIFT,by=((int64_t)a->y-bmaporgy)>>MAPBLOCKSHIFT;
    return a->radius>0&&a->height>0&&!(a->flags&MF_NOBLOCKMAP)&&x>=INT_MIN&&x<=INT_MAX&&y>=INT_MIN&&y<=INT_MAX&&z>=INT_MIN&&z<=INT_MAX&&dx<r&&dy<r&&z<=a->z+(int64_t)a->height&&z+q->height>=a->z&&
        bx>=0&&bx<bmapwidth&&by>=0&&by<bmapheight&&bx>=((x-q->extent-bmaporgx)>>MAPBLOCKSHIFT)&&bx<=((x+q->extent-bmaporgx)>>MAPBLOCKSHIFT)&&by>=((y-q->extent-bmaporgy)>>MAPBLOCKSHIFT)&&by<=((y+q->extent-bmaporgy)>>MAPBLOCKSHIFT);
}
static int oracle(const mfire_query_t *q,const mobj_t *a,int64_t x,int64_t y,int64_t z,fixed_t mx,fixed_t my,fixed_t mz,fixed_t tx,fixed_t ty,int steps,int tracer,int limit){
    x+=mx>>1;y+=my>>1;z+=mz>>1;if(oracleSample(q,a,x,y,z))return 0;
    if(tracer){x+=tx;y+=ty;}
    for(int n=0;n<steps;++n){int64_t dx=tx,dy=ty;
        if(dx>MAXMOVE/2||dy>MAXMOVE/2){x+=dx/2;y+=dy/2;dx>>=1;dy>>=1;if(2*n+1<=limit&&oracleSample(q,a,x,y,z))return 2*n+1;}
        x+=dx;y+=dy;if(2*n+2<=limit&&oracleSample(q,a,x,y,z))return 2*n+2;
        z+=mz;
    }return -1;
}
static void test_oracle(void){
    reset();unsigned comparisons=0,scans=0;uint64_t cells=0,rectangle=0;
    for(int run=0;run<2500;++run){
        mfire_query_t q={0},scan; mobj_t candidates[48];
        int64_t x=((int)rnd(2000)-1000)*FRACUNIT,y=((int)rnd(2000)-1000)*FRACUNIT,z=((int)rnd(80)-20)*FRACUNIT;
        int steps=4+(int)rnd(100),tracer=(int)rnd(2);fixed_t mx=((int)rnd(40)-20)*FRACUNIT+(int)rnd(11)-5,my=((int)rnd(40)-20)*FRACUNIT+(int)rnd(11)-5,mz=((int)rnd(4)-2)*FRACUNIT+(int)rnd(11)-5;
        fixed_t tx=mx,ty=my;if(run%3==0){tx+=((int)rnd(8)-4)*FRACUNIT;ty+=((int)rnd(8)-4)*FRACUNIT;}
        q.source=&source;q.target=&target;q.radius=6*FRACUNIT;q.height=8*FRACUNIT;q.extent=MAXRADIUS+q.radius;
        mfirePath(&q,x,y,z,mx,my,mz,tx,ty,steps,tracer);q.cutoff=q.earliest=2*steps;
        int earliest=q.cutoff,blocked=0;
        memset(blocks,0,sizeof blocks);mfireCells=mfireActors=0;
        for(int i=0;i<48;++i){
            int n=(int)rnd((unsigned)steps);const mfire_line_t *l=&q.lines[q.nlines-1];
            actor(&candidates[i],rnd(3)?MT_TROOP:MT_HEAD,0,0,0);
            candidates[i].x=(fixed_t)(l->x+l->dx*n+((int)rnd(140)-70)*FRACUNIT);
            candidates[i].y=(fixed_t)(l->y+l->dy*n+((int)rnd(140)-70)*FRACUNIT);
            candidates[i].z=(fixed_t)(l->z+l->dz*n+((int)rnd(90)-70)*FRACUNIT);
            candidates[i].radius=(8+(int)rnd(70))*FRACUNIT; candidates[i].height=(12+(int)rnd(60))*FRACUNIT;
            int expected=oracle(&q,&candidates[i],x,y,z,mx,my,mz,tx,ty,steps,tracer,q.cutoff);
            int actual=mfireFirst(&q,&candidates[i],q.cutoff);
            if(expected!=actual){fprintf(stderr,"sample mismatch run=%d actor=%d expected=%d actual=%d\n",run,i,expected,actual);abort();}
            ++comparisons;linkActor(&candidates[i]);
            if(expected>=0&&expected<=earliest){int same=candidates[i].type==source.type;if(expected<earliest){earliest=expected;blocked=same;}else if(!same)blocked=0;}
        }
        scan=q;int result=mfireScan(&scan);if(!scan.incomplete){
            if(result!=(blocked&&earliest<q.cutoff)||scan.earliest!=earliest){fprintf(stderr,"corridor mismatch run=%d expected=%d/%d actual=%d/%d\n",run,blocked,earliest,result,scan.earliest);abort();}
            ++scans;cells+=scan.cells;
            int64_t minx=INT64_MAX,miny=INT64_MAX,maxx=INT64_MIN,maxy=INT64_MIN;
            for(int j=0;j<q.nlines;++j){const mfire_line_t *l=&q.lines[j];int64_t endx=l->x+l->dx*(l->count-1),endy=l->y+l->dy*(l->count-1);minx=mfireMin(minx,mfireMin(l->x,endx));maxx=mfireMax(maxx,mfireMax(l->x,endx));miny=mfireMin(miny,mfireMin(l->y,endy));maxy=mfireMax(maxy,mfireMax(l->y,endy));}
            int64_t bx0=(minx-q.extent-bmaporgx)>>MAPBLOCKSHIFT,bx1=(maxx+q.extent-bmaporgx)>>MAPBLOCKSHIFT,by0=(miny-q.extent-bmaporgy)>>MAPBLOCKSHIFT,by1=(maxy+q.extent-bmaporgy)>>MAPBLOCKSHIFT;
            rectangle+=(uint64_t)(bx1-bx0+1)*(uint64_t)(by1-by0+1);
        }
    }
    printf("Discrete samples: %u comparisons; corridor: %u complete oracle scans; %llu cells vs %llu enclosing rectangle cells\n",comparisons,scans,(unsigned long long)cells,(unsigned long long)rectangle);
}
int main(void){
    projectile(MT_TROOPSHOT,10);projectile(MT_HEADSHOT,10);projectile(MT_BRUISERSHOT,15);projectile(MT_TRACER,10);projectile(MT_FATSHOT,20);projectile(MT_ARACHPLAZ,25);projectile(MT_ROCKET,20);
    test_policy();test_native_actions();test_groups();test_oracle();puts("Monster Firing Coordination regression PASS");return 0;
}
