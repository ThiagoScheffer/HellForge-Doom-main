/* Focused test of the real native module implementation. The surrounding
 * native engine, legacy footer and geometry probe are fixture adapters. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "../linuxdoom-1.10/doomdef.h"
#include "../linuxdoom-1.10/p_local.h"
#include "../linuxdoom-1.10/doomstat.h"
#include "../linuxdoom-1.10/m_argv.h"
#include "../linuxdoom-1.10/p_abyssal.h"
#include "../linuxdoom-1.10/p_encounter.h"
#include "../linuxdoom-1.10/p_arena.h"
#include "../linuxdoom-1.10/p_ammunition.h"
#include "../linuxdoom-1.10/s_sound.h"
#include "../linuxdoom-1.10/sounds.h"
#include "../monsters/registry.h"
#include "../linuxdoom-1.10/r_main.h"
thinker_t thinkercap;
mobjinfo_t mobjinfo[NUMMOBJTYPES];
state_t states[NUMSTATES];
GameMode_t gamemode=registered;
int gameepisode=1,gamemap=1,myargc=1;
char *argv0[]={"test",NULL};char **myargv=argv0;
static uint32_t abRandom=17;static int abLoadedValid,enabled=1,clearance=1;
player_t players[MAXPLAYERS];int consoleplayer,leveltime;
fixed_t tmfloorz,tmceilingz;static sector_t testsector;static subsector_t testsubsector;
static int acidDamage,removed,legacyReservation,melee;
static mobj_t pool[128];static unsigned used;
static unsigned abClamp(int n,unsigned max){return n<0?0u:(unsigned)n>max?max:(unsigned)n;}
static int abEnabled(void){return enabled;}
static int ghPresent(const mobj_t *a){return a&&a->thinker.function.acp1==(actionf_p1)P_MobjThinker;}
static int abLive(const mobj_t *a){return ghPresent(a)&&a->health>0&&(a->flags&MF_SHOOTABLE);}
static const abyssal_definition_t defs[]={
#include "../monsters/abaddon/definition.h"
#include "../monsters/azazel/definition.h"
#include "../monsters/blood_ghost/definition.h"
#include "../monsters/blot/definition.h"
#include "../monsters/carrionnette/definition.h"
#include "../monsters/fleshwizard/definition.h"
#include "../monsters/imptrite/definition.h"
#include "../monsters/slimeworm/definition.h"
#include "../monsters/smallrat/definition.h"
};
const abyssal_definition_t *P_AbyssalDefinition(int id){return id>=6&&id<=14?&defs[id-6]:NULL;}
void P_MobjThinker(mobj_t *a){(void)a;}
int M_CheckParm(char *s){(void)s;return 0;}
int ED_IsOriginal(const struct mobj_s *a){(void)a;return 0;}
int ED_IsAdditional(const struct mobj_s *a){(void)a;return 0;}
int P_AbyssalSummoned(const struct mobj_s *a){(void)a;return 0;}
int P_HellfireBlind(const mobj_t *a){(void)a;return 0;}
boolean P_CheckMeleeRange(mobj_t *a){(void)a;return melee;}
boolean P_Unseen(mobj_t *a){(void)a;return false;}
boolean P_CheckSight(mobj_t *a,mobj_t *b){(void)a;(void)b;return true;}
static angle_t aimAngle;
angle_t R_PointToAngle2(fixed_t a,fixed_t b,fixed_t c,fixed_t d){(void)a;(void)b;(void)c;(void)d;return aimAngle;}
void S_StartSound(void *a,int id){(void)a;(void)id;}
void P_DamageMobj(mobj_t *a,mobj_t *b,mobj_t *c,int damage){(void)b;(void)c;a->health-=damage;}
mobj_t *P_SpawnMobj(fixed_t x,fixed_t y,fixed_t z,mobjtype_t type){assert(used<128);mobj_t *a=&pool[used++];memset(a,0,sizeof(*a));a->type=type;a->info=&mobjinfo[type];a->health=a->info->spawnhealth;a->flags=a->info->flags;a->x=x;a->y=y;a->z=z;a->radius=a->info->radius;a->height=a->info->height;a->ceilingz=128*FRACUNIT;a->state=&states[a->info->spawnstate];a->thinker.function.acp1=(actionf_p1)P_MobjThinker;a->thinker.prev=thinkercap.prev;a->thinker.next=&thinkercap;thinkercap.prev->next=&a->thinker;thinkercap.prev=&a->thinker;return a;}
static int ghChoosePosition(mobjtype_t type,mobj_t *source,mobj_t *viewer,fixed_t *x,fixed_t *y,fixed_t *z){(void)type;(void)viewer;*x=source->x+64*FRACUNIT;*y=source->y;*z=0;return clearance;}
static mobj_t *ghSpawnAt(mobjtype_t type,fixed_t x,fixed_t y,fixed_t z,mobj_t *source,mobj_t *viewer){(void)source;(void)viewer;return clearance?P_SpawnMobj(x,y,z,type):NULL;}
static void abPut(unsigned char **p,uint32_t n){for(int k=0;k<4;++k)*(*p)++=(unsigned char)(n>>(8*k));}
static uint32_t abGet(const unsigned char **p){const unsigned char *s=*p;*p+=4;return (uint32_t)s[0]|(uint32_t)s[1]<<8|(uint32_t)s[2]<<16|(uint32_t)s[3]<<24;}
static uint32_t abActorIndex(const mobj_t *a){return a?(uint32_t)(a-pool+1):0;}
static mobj_t *abActorAt(uint32_t n){return n&&n<=used?&pool[n-1]:NULL;}
static void amReset(void);
static void amForget(mobj_t *a);
static int ldLegacyReserved(const mobj_t *a){(void)a;return legacyReservation;}
subsector_t *R_PointInSubsector(fixed_t x,fixed_t y){(void)x;(void)y;testsubsector.sector=&testsector;return &testsubsector;}
boolean P_CheckPosition(mobj_t *a,fixed_t x,fixed_t y){(void)a;(void)x;(void)y;tmfloorz=0;tmceilingz=128*FRACUNIT;return clearance;}
boolean P_TryMove(mobj_t *a,fixed_t x,fixed_t y){(void)a;(void)x;(void)y;return clearance;}
boolean P_SetMobjState(mobj_t *a,statenum_t s){a->state=&states[s];return true;}
void P_RemoveMobj(mobj_t *a){amForget(a);a->thinker.prev->next=a->thinker.next;a->thinker.next->prev=a->thinker.prev;a->thinker.function.acv=(actionf_v)(-1);++removed;}
void P_DamageMobjAcid(mobj_t *a,mobj_t *source,int damage){(void)source;acidDamage+=damage;a->health-=damage;}

static unsigned blNight;
int numlines,numsides,numsectors,bmapwidth,bmapheight;
line_t *lines;side_t *sides;sector_t *sectors;
mobj_t **blocklinks;fixed_t bmaporgx,bmaporgy;
static mobj_t *testlinks[1];
int R_CheckTextureNumForName(char *name){return !strcmp(name,"BODY_1")?10:-1;}
int R_CheckFlatNumForName(char *name){return !strcmp(name,"FWATER1")?20:!strcmp(name,"NUKAGE1")?30:-1;}
boolean P_BlockThingsIterator(int x,int y,boolean(*f)(mobj_t*)){(void)x;(void)y;for(unsigned i=0;i<used;++i)if(ghPresent(&pool[i])&&!f(&pool[i]))return false;return true;}
static int pathOK(mobj_t *a,mobj_t *b){(void)a;(void)b;return clearance;}
int (*P_WeakpointFoodPath)(mobj_t*,mobj_t*)=pathOK;
int (*P_WeakpointFoodMove)(mobj_t*),(*P_WeakpointFoodRetreat)(mobj_t*,mobj_t*);
int P_WeakpointFoodEligible(mobj_t *a,int corpse){return corpse&&ghPresent(a)&&a->health<=0&&(a->flags&MF_CORPSE);}
boolean P_TryPatrolMove(mobj_t *a,fixed_t x,fixed_t y){if(!clearance)return false;a->x=x;a->y=y;return true;}
static int shade=1;
static int darkProbe(int32_t x,int32_t y,int32_t z,int night){(void)x;(void)y;(void)z;(void)night;return shade;}
static size_t amBaseSave(unsigned char *out){if(out)memcpy(out,"AB01",4);return 4;}
static size_t amBaseLoad(const unsigned char *data,size_t len){amReset();abLoadedValid=data&&len>=4&&!memcmp(data+len-4,"AB01",4);return abLoadedValid?4:0;}
#include "../linuxdoom-1.10/p_imp_avoidance.h"
int P_SmartAIVisualRange(const mobj_t *actor,const mobj_t *target){(void)actor;(void)target;return 1;}
int P_MonsterFireLaunchAllowed(struct mobj_s *actor,int type,int zoffset,uint32_t postYaw,int directed,uint32_t yaw,int32_t slope,int32_t speedOverride){(void)actor;(void)type;(void)zoffset;(void)postYaw;(void)directed;(void)yaw;(void)slope;(void)speedOverride;return 1;}
#include "../linuxdoom-1.10/p_abyssal_modules.inc"
int P_AbyssalId(const struct mobj_s *a){return amId(a);}
mobj_t *P_SpawnMissile(mobj_t *source,mobj_t *dest,mobjtype_t type){(void)dest;mobj_t *a=P_SpawnMobj(source->x,source->y,source->z,type);a->flags=MF_MISSILE;a->target=source;amRegisterShot(source,a);return a;}
mobj_t *P_SpawnMissileDirectional(mobj_t *source,mobjtype_t type,angle_t yaw,fixed_t slope){(void)yaw;(void)slope;return P_SpawnMissile(source,source->target,type);}
static mobj_t *original(mobjtype_t type){mobj_t *a=P_SpawnMobj(0,0,0,type);a->spawnpoint.type=a->info->doomednum;return a;}
static void setup(unsigned mask,int a,int z){used=0;leveltime=0;blNight=0;numlines=numsides=0;blocklinks=NULL;P_AbyssalDarkSite=NULL;thinkercap.next=thinkercap.prev=&thinkercap;clearance=enabled=1;acidDamage=removed=legacyReservation=melee=0;memset(players,0,sizeof players);testsector.ceilingheight=128*FRACUNIT;gamemap=1;gamemode=registered;P_AbyssalModulesConfigure(mask,a,z);amReset();}
static void init(void){mobjinfo_t h={0};h.spawnhealth=400;h.radius=31*FRACUNIT;h.height=56*FRACUNIT;h.speed=8;h.flags=MF_SOLID|MF_SHOOTABLE|MF_COUNTKILL|MF_FLOAT|MF_NOGRAVITY;h.spawnstate=S_HEAD_STND;h.seestate=S_HEAD_RUN1;h.missilestate=S_HEAD_ATK1;h.deathstate=S_HEAD_DIE1;h.doomednum=3005;h.seesound=sfx_cacsit;h.painsound=sfx_dmpain;h.deathsound=sfx_cacdth;h.activesound=sfx_dmact;mobjinfo[MT_HEAD]=h;h.spawnhealth=1000;h.radius=24*FRACUNIT;h.height=64*FRACUNIT;h.flags&=~(MF_FLOAT|MF_NOGRAVITY);h.spawnstate=S_BOSS_STND;h.seestate=S_BOSS_RUN1;h.missilestate=S_BOSS_ATK1;h.deathstate=S_BOSS_DIE1;h.doomednum=3003;mobjinfo[MT_BRUISER]=h;
    h.spawnhealth=60;h.speed=8;h.spawnstate=S_TROO_STND;h.seestate=S_TROO_RUN1;h.missilestate=S_TROO_ATK1;h.meleestate=S_TROO_ATK1;h.deathstate=S_TROO_DIE1;h.doomednum=3001;mobjinfo[MT_TROOP]=h;
    h.spawnhealth=150;h.speed=10;h.spawnstate=S_SARG_STND;h.seestate=S_SARG_RUN1;h.missilestate=S_NULL;h.meleestate=S_SARG_ATK1;h.deathstate=S_SARG_DIE1;h.doomednum=3002;mobjinfo[MT_SERGEANT]=h;
    h.spawnhealth=300;h.doomednum=66;mobjinfo[MT_UNDEAD]=h;h.doomednum=15;h.flags=0;h.spawnhealth=1000;mobjinfo[MT_MISC62]=h;
}
static void countLight(const struct mobj_s *a,int id,int shot,void *opaque){unsigned *counts=opaque;assert(ghPresent(a));assert(id>=6&&id<=11);++counts[shot?1:0];}
int main(void){const unsigned mask=(1u<<6)|(1u<<7);int frame;char path[128];unsigned char save[4096];init();
    assert(P_AbyssalModuleAssetPath(6,path,sizeof path)&&!strcmp(path,"monsters/abaddon/assets.pk3"));
    assert(!P_AbyssalModuleAssetPath(5,path,sizeof path)&&!P_AbyssalModuleAssetPath(6,path,2));
    setup(0,100,100);mobj_t *a=original(MT_HEAD);amMapReady();assert(!amId(a)&&a->health==400);
    setup(mask,0,0);a=original(MT_HEAD);amMapReady();assert(!amId(a));
    setup(mask,100,100);a=original(MT_HEAD);mobj_t *b=original(MT_HEAD);amMapReady();assert((amId(a)==6)+(amId(b)==6)==1);a=amRecords[0].actor;b=a==&pool[0]?&pool[1]:&pool[0];assert(a->health==1200&&(a->flags&MF_COUNTKILL)&&P_AbyssalModuleOriginal(a));amMapReady();assert(!amId(b));
    assert(P_AbyssalModuleFrame(a,&frame)==6&&frame==0);assert(!P_AbyssalModuleSpeciesMatch(a,b,1)&&P_AbyssalModuleSpeciesMatch(a,a,1));assert(!strcmp(P_AbyssalModuleSound(a,sfx_cacsit),"abyssal/abaddon/sight"));assert(!P_AbyssalModuleSound((mobj_t*)&frame,sfx_cacsit));
    a->target=b;assert(P_AbyssalModuleAttack(a));assert(used==4);{unsigned counts[2]={0};P_AbyssalVisitModuleLights(countLight,counts);assert(counts[0]==1&&counts[1]==2);a->health=0;counts[0]=counts[1]=0;P_AbyssalVisitModuleLights(countLight,counts);assert(counts[0]==0&&counts[1]==2);a->health=1200;}assert(P_AbyssalModuleAttack(a));assert(used==7);for(int i=0;i<20;++i)P_AbyssalModuleAttack(a);assert(amFreeShot()<0&&used==34);assert(P_AbyssalModuleFrame(amShots[0].actor,&frame)==6&&frame>=32);amForget(amShots[0].actor);assert(amFreeShot()>=0);
    a->health=600;size_t n=P_AbyssalSave(NULL);assert(n<=sizeof save&&P_AbyssalSave(save)==n);assert(P_AbyssalLoad(save,n)==n&&amId(a)==6&&a->health==600);P_AbyssalModulesConfigure(0,100,100);assert(P_AbyssalLoad(save,n)==n&&!amId(a)&&a->health==200&&!P_AbyssalModuleOriginal(a));
    setup(mask,100,100);gamemap=8;b=original(MT_BRUISER);amDied(b);assert(!amRecords[1].pending);gamemode=commercial;gamemap=7;amDied(b);assert(!amRecords[1].pending);gamemap=1;amDied(b);assert(amRecords[1].pending==AM_PORTAL);b->health=0;b->flags|=MF_CORPSE;for(int i=0;i<AM_PORTAL;++i)amTick();a=amRecords[1].actor;assert(a&&amId(a)==7&&a->health==2400&&!(a->flags&MF_COUNTKILL)&&P_AbyssalModuleAdditional(a));a->health=2390;P_AbyssalModulePain(a);assert(a->health==2400);a->health=2000;P_AbyssalModulePain(a);assert(a->health==2000);for(int i=0;i<AM_REGEN;++i)amTick();P_AbyssalModulePain(a);assert(a->health==2060);a->health=1200;n=P_AbyssalSave(save);P_AbyssalModulesConfigure(0,100,100);assert(P_AbyssalLoad(save,n)==n&&!amId(a)&&a->health==500&&P_AbyssalModuleAdditional(a)&&!(a->flags&MF_COUNTKILL));
    setup(mask,100,100);b=original(MT_BRUISER);amDied(b);b->health=0;b->flags|=MF_CORPSE;clearance=0;amTick();assert(!amRecords[1].pending&&!amRecords[1].actor);assert(P_AbyssalLoad((const unsigned char*)"AB01",4)==4&&!amRecords[1].actor);
    puts("Abyssal 2.0 native module fixture passed");
    const unsigned newMask=mask|(1u<<8)|(1u<<10)|(1u<<12);
    P_AbyssalModuleChance(8,100);P_AbyssalModuleChance(10,100);P_AbyssalModuleChance(12,100);
    setup(newMask|1u<<9|1u<<11|1u<<13|1u<<14,0,0);
    assert(P_AbyssalModuleAvailable(9)&&P_AbyssalModuleAvailable(11)&&P_AbyssalModuleAvailable(13)&&P_AbyssalModuleAvailable(14));
    assert(P_AbyssalModuleAssetPath(11,path,sizeof path)&&!strcmp(path,"monsters/fleshwizard/assets.pk3"));
    b=original(MT_MISC62);mobj_t *p=original(MT_BRUISER);p->x=1024*FRACUNIT;players[0].mo=p;
    amMapReady();assert(ldCount(8,0)==1);for(int i=0;i<LD_DELAY*2;++i)amTick();assert(ldCount(8,1)==1&&ldRecords[0].status==LD_PENDING);
    p->x=0;for(int i=0;i<LD_DELAY;++i)amTick();a=ldRecords[0].actor;assert(a&&amId(a)==8&&a->health==180&&a->radius==16*FRACUNIT&&a->height==56*FRACUNIT&&P_AbyssalModuleAdditional(a));assert(!P_AbyssalModuleOriginal(a)&&!(a->flags&MF_COUNTKILL));
    assert(P_AbyssalModuleFrame(a,&frame)==8);assert(!strcmp(P_AbyssalModuleSound(a,sfx_cacsit),"abyssal/blood_ghost/sight"));
    assert(P_AbyssalModuleAttack(a));assert(amShots[0].id==8&&P_AbyssalModuleFrame(amShots[0].actor,&frame)==8&&frame>=32);
    mobj_t *shot=amShots[0].actor;n=P_AbyssalSave(save);assert(n==P_AbyssalSave(NULL)&&!memcmp(save+n-4,"AB06",4));
    assert(P_AbyssalLoad(save,n)==n&&amId(a)==8&&amShots[0].actor==shot&&ldCount(8,0)==1);
    P_AbyssalModulesConfigure(0,0,0);assert(P_AbyssalLoad(save,n)==n&&ldRecords[0].status==LD_REMOVE&&removed==0);P_AbyssalModuleCleanup();assert(removed==2&&!amId(a)&&!amShots[0].actor);
    setup(newMask,0,0);b=original(MT_TROOP);b->health=-100;b->flags|=MF_CORPSE;P_AbyssalDeathOutcome(b,NULL,0);assert(!ldCount(12,0));P_AbyssalDeathOutcome(b,NULL,1);assert(ldCount(12,0)==1);P_AbyssalDeathOutcome(b,NULL,1);assert(ldCount(12,0)==1);for(int i=0;i<LD_DELAY;++i)amTick();a=ldRecords[0].actor;assert(a&&amId(a)==12&&a->height==24*FRACUNIT&&amMovePercent(a)==140);a->target=original(MT_BRUISER);melee=1;P_AbyssalModuleAttack(a);assert(acidDamage==6);assert(P_AbyssalModuleFrame(a,&frame)==12);
    setup(newMask,0,0);b=original(MT_UNDEAD);b->health=0;b->flags|=MF_CORPSE;p=original(MT_BRUISER);legacyReservation=1;P_AbyssalDeathOutcome(b,p,0);assert(!ldCount(10,0));legacyReservation=0;P_AbyssalDeathOutcome(b,p,0);assert(ldCount(10,0)==1);for(int i=0;i<LD_DELAY;++i)amTick();a=ldRecords[0].actor;assert(a&&amId(a)==10&&a->target==p&&a->health==250&&!ghPresent(b)&&!ldRecords[0].anchor);n=P_AbyssalSave(save);assert(P_AbyssalLoad(save,n)==n&&amId(a)==10&&!ldRecords[0].anchor);assert(P_AbyssalModuleAttack(a));assert(amShots[0].id==10);
    setup(newMask,0,0);b=original(MT_UNDEAD);b->health=0;b->flags|=MF_CORPSE;P_AbyssalDeathOutcome(b,NULL,0);clearance=0;for(int i=0;i<LD_DELAY;++i)amTick();assert(ldRecords[0].status==LD_SPENT&&!ldRecords[0].actor&&ghPresent(b));P_AbyssalDeathOutcome(b,NULL,0);assert(ldCount(10,0)==1);
    setup(newMask,0,0);for(int i=0;i<6;++i){b=original(MT_TROOP);b->health=-100;b->flags|=MF_CORPSE;P_AbyssalDeathOutcome(b,NULL,1);}assert(ldCount(12,0)==4);for(int i=0;i<LD_DELAY;++i)amTick();assert(ldCount(12,1)==4);
    puts("Living Darkness corpse encounters and AB06 fixture passed");
    /* Death presentation: the wrong IMHDH0 frame is never requested and
       terminal conversion creates precisely one nonblocking stock pile. */
    a=ldRecords[0].actor;assert(amId(a)==12);a->health=0;a->flags|=MF_CORPSE;a->state=&states[S_SARG_DIE5];a->tics=4;
    assert(P_AbyssalModuleFrame(a,&frame)==12&&frame==6);unsigned prev=used;
    P_AbyssalModuleCleanup();assert(used==prev+1&&pool[prev].type==MT_MISC71&&pool[prev].health==0&&!(pool[prev].flags&(MF_SOLID|MF_SHOOTABLE|MF_COUNTKILL))&&!amId(a));
    P_AbyssalModuleCleanup();assert(used==prev+1);
    setup(newMask,0,0);b=original(MT_MISC62);p=original(MT_BRUISER);players[0].mo=p;amMapReady();for(int i=0;i<LD_DELAY;++i)amTick();a=ldRecords[0].actor;assert(a&&P_AbyssalGhostMeltAge(a)==-1);
    a->health=0;a->flags|=MF_CORPSE;a->state=&states[S_HEAD_DIE6];a->tics=-1;for(int i=0;i<70;++i)P_AbyssalModuleCleanup();assert(P_AbyssalGhostMeltAge(a)==70);
    n=P_AbyssalSave(save);assert(P_AbyssalLoad(save,n)==n&&P_AbyssalGhostMeltAge(a)==70);for(int i=0;i<60;++i)P_AbyssalModuleCleanup();assert(P_AbyssalGhostMeltAge(a)==LD_MELT_TICS&&ghPresent(b));
    setup(newMask,0,0);b=original(MT_UNDEAD);b->health=0;b->flags|=MF_CORPSE;p=original(MT_BRUISER);P_AbyssalDeathOutcome(b,p,0);for(int i=0;i<LD_DELAY;++i)amTick();a=ldRecords[0].actor;assert(a&&amId(a)==10&&!ghPresent(b)&&!ldRecords[0].anchor);a->health=0;a->flags|=MF_CORPSE;P_AbyssalModuleCleanup();assert(!ghPresent(b)&&ghPresent(a)&&!ldRecords[0].anchor);
    setup(newMask,0,0);b=original(MT_UNDEAD);b->health=0;b->flags|=MF_CORPSE;P_AbyssalDeathOutcome(b,NULL,0);b->health=300;b->flags&=~MF_CORPSE;for(int i=0;i<LD_DELAY;++i)amTick();assert(ghPresent(b)&&!ldRecords[0].actor);
    /* Older AB06 active encounter can still reference an intact body. */
    setup(newMask,0,0);b=original(MT_UNDEAD);b->health=0;b->flags|=MF_CORPSE;P_AbyssalDeathOutcome(b,NULL,0);for(int i=0;i<LD_DELAY;++i)amTick();a=ldRecords[0].actor;assert(a);b=original(MT_UNDEAD);b->health=0;b->flags|=MF_CORPSE;ldRecords[0].anchor=b;n=P_AbyssalSave(save);assert(P_AbyssalLoad(save,n)==n&&ldRecords[0].anchor==b);P_AbyssalModuleCleanup();assert(!ghPresent(b)&&ghPresent(a)&&!ldRecords[0].anchor);
    puts("Death presentation and save continuity passed");
    const unsigned envMask=(1u<<9)|(1u<<11)|(1u<<13)|(1u<<14);
    for(int id=9;id<=14;++id)P_AbyssalModuleChance(id,100);
    setup(envMask,0,0);P_AbyssalDarkSite=darkProbe;shade=0;
    vertex_t v1={0,0},v2={64*FRACUNIT,0};line_t wall={0};side_t side={0};
    wall.v1=&v1;wall.v2=&v2;wall.frontsector=&testsector;wall.sidenum[0]=0;wall.sidenum[1]=-1;
    side.midtexture=10;lines=&wall;sides=&side;numlines=numsides=1;testsector.floorpic=20;
    ldEnvironmentalSpawn();assert(!ldCount(9,0)&&!ldCount(11,0)&&!ldCount(13,0));
    shade=-1;ldEnvironmentalSpawn();assert(!ldCount(9,0));shade=1;
    ldEnvironmentalSpawn();assert(ldCount(9,0)==1&&!ldCount(11,0));
    mobj_t *blot=ldRecords[0].actor;assert(blot&&P_AbyssalModuleEmergence(blot)==TICRATE);
    blNight=1;ldEnvironmentalSpawn();assert(ldCount(11,0)==1);mobj_t *wiz=ldRecords[1].actor;assert(wiz);
    testsector.floorpic=31;ldSitesReady=0;memset(ldSiteCount,0,sizeof ldSiteCount);ldEnvironmentalSpawn();assert(!ldCount(13,0));
    testsector.floorpic=30;ldSitesReady=0;memset(ldSiteCount,0,sizeof ldSiteCount);ldEnvironmentalSpawn();assert(ldCount(13,0)==1);mobj_t *worm=ldRecords[2].actor;assert(worm);
    ldRecords[0].delay=ldRecords[1].delay=ldRecords[2].delay=0;
    blocklinks=testlinks;bmapwidth=bmapheight=1;bmaporgx=bmaporgy=-64*FRACUNIT;
    mobj_t *victims[6];for(int i=0;i<6;++i){victims[i]=original(MT_TROOP);victims[i]->x=FRACUNIT*i;}
    ldRefreshSupport();int boosted=0;for(int i=0;i<6;++i){assert(P_AbyssalSupportSpeed(victims[i])==2);boosted+=P_AbyssalSupportDamage(victims[i],10)==20;}
    /* Blot is also an eligible damage recipient. Total cap is exactly four. */
    boosted+=P_AbyssalSupportDamage(blot,10)==20;assert(boosted==4);
    victims[0]->x=1000*FRACUNIT;assert(P_AbyssalSupportSpeed(victims[0])==2);leveltime+=2*TICRATE;assert(P_AbyssalSupportSpeed(victims[0])==1);
    blot->health=0;wiz->health=0;assert(P_AbyssalSupportSpeed(victims[1])==1&&P_AbyssalSupportDamage(victims[1],10)==10);
    b=original(MT_TROOP);b->health=0;b->flags|=MF_CORPSE;worm->health=300;worm->x=worm->y=0;ldRecords[2].killer=b;ldRecords[2].delay=0;
    for(int i=0;i<2*TICRATE;++i)ldWormFeed(&ldRecords[2]);assert(!ghPresent(b)&&worm->health==325);
    worm->target=victims[1];melee=0;P_AbyssalModuleAttack(worm);assert(amShots[0].id==13);assert(P_AbyssalModuleAcidHit(amShots[0].actor,victims[1],7)&&acidDamage==7);
    setup(envMask,0,0);P_AbyssalDarkSite=darkProbe;shade=1;b=original(MT_MISC62);p=original(MT_BRUISER);players[0].mo=p;
    assert(ldQueue(14,b,NULL));for(int i=0;i<LD_DELAY;++i)ldTick();a=ldRecords[0].actor;assert(a&&amId(a)==14&&a->radius==8*FRACUNIT&&P_AbyssalModuleChase(a));
    n=P_AbyssalSave(save);assert(P_AbyssalLoad(save,n)==n&&amId(a)==14);P_AbyssalModulesConfigure(0,0,0);assert(P_AbyssalLoad(save,n)==n);P_AbyssalModuleCleanup();assert(!ghPresent(a)&&ghPresent(b));
    puts("Environmental encounters, support caps, feeding, acid and fallback passed");
    setup(mask,0,100);P_AbyssalAzazelConfigure(1,1);assert(P_AbyssalAzazelNightRequired()&&P_AbyssalAzazelExplosiveResistance());
    b=original(MT_BRUISER);amDied(b);assert(!amRecords[1].pending);blNight=1;amDied(b);assert(amRecords[1].pending==AM_PORTAL);
    b->health=0;b->flags|=MF_CORPSE;blNight=0;amTick();assert(!amRecords[1].pending);
    P_AbyssalAzazelConfigure(0,0);assert(!P_AbyssalAzazelNightRequired()&&!P_AbyssalAzazelExplosiveResistance());
    setup(mask,0,100);b=original(MT_BRUISER);amDied(b);b->health=0;b->flags|=MF_CORPSE;
    for(int i=0;i<AM_PORTAL;++i)amTick();a=amRecords[1].actor;assert(a);p=original(MT_TROOP);a->target=p;shot=P_SpawnMissile(a,p,MT_HEADSHOT);assert(shot->tracer==p);shot->momx=10*FRACUNIT;aimAngle=ANG90;amSteer(shot);assert(shot->angle==ANG45/15&&shot->momy>0);
    shot->angle=0;aimAngle=(angle_t)(0u-ANG90);amSteer(shot);assert(shot->angle==(angle_t)(0u-ANG45/15)&&shot->momy<0);
    P_RemoveMobj(p);assert(!shot->tracer);angle_t old=shot->angle;amSteer(shot);assert(shot->angle==old);
    puts("Azazel night admission, resistance setting and steering passed");return 0;}
