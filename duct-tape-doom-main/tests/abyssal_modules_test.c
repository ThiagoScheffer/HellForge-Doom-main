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
static mobj_t pool[128];static unsigned used;
static unsigned abClamp(int n,unsigned max){return n<0?0u:(unsigned)n>max?max:(unsigned)n;}
static int abEnabled(void){return enabled;}
static int ghPresent(const mobj_t *a){return a&&a->thinker.function.acp1==(actionf_p1)P_MobjThinker;}
static int abLive(const mobj_t *a){return ghPresent(a)&&a->health>0&&(a->flags&MF_SHOOTABLE);}
static const abyssal_definition_t defs[]={
#include "../monsters/abaddon/definition.h"
#include "../monsters/azazel/definition.h"
};
const abyssal_definition_t *P_AbyssalDefinition(int id){return id>=6&&id<=7?&defs[id-6]:NULL;}
void P_MobjThinker(mobj_t *a){(void)a;}
int M_CheckParm(char *s){(void)s;return 0;}
int ED_IsOriginal(const struct mobj_s *a){(void)a;return 0;}
int ED_IsAdditional(const struct mobj_s *a){(void)a;return 0;}
int P_AbyssalSummoned(const struct mobj_s *a){(void)a;return 0;}
int P_HellfireBlind(const mobj_t *a){(void)a;return 0;}
boolean P_CheckMeleeRange(mobj_t *a){(void)a;return false;}
boolean P_Unseen(mobj_t *a){(void)a;return false;}
boolean P_CheckSight(mobj_t *a,mobj_t *b){(void)a;(void)b;return true;}
angle_t R_PointToAngle2(fixed_t a,fixed_t b,fixed_t c,fixed_t d){(void)a;(void)b;(void)c;(void)d;return 0;}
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
static size_t amBaseSave(unsigned char *out){if(out)memcpy(out,"AB01",4);return 4;}
static size_t amBaseLoad(const unsigned char *data,size_t len){amReset();abLoadedValid=data&&len>=4&&!memcmp(data+len-4,"AB01",4);return abLoadedValid?4:0;}
#include "../linuxdoom-1.10/p_abyssal_modules.inc"
int P_AbyssalId(const struct mobj_s *a){return amId(a);}
mobj_t *P_SpawnMissile(mobj_t *source,mobj_t *dest,mobjtype_t type){(void)dest;mobj_t *a=P_SpawnMobj(source->x,source->y,source->z,type);a->flags=MF_MISSILE;amRegisterShot(source,a);return a;}
mobj_t *P_SpawnMissileDirectional(mobj_t *source,mobjtype_t type,angle_t yaw,fixed_t slope){(void)yaw;(void)slope;return P_SpawnMissile(source,source->target,type);}
static mobj_t *original(mobjtype_t type){mobj_t *a=P_SpawnMobj(0,0,0,type);a->spawnpoint.type=a->info->doomednum;return a;}
static void setup(unsigned mask,int a,int z){used=0;thinkercap.next=thinkercap.prev=&thinkercap;clearance=enabled=1;gamemap=1;gamemode=registered;P_AbyssalModulesConfigure(mask,a,z);amReset();}
static void init(void){mobjinfo_t h={0};h.spawnhealth=400;h.radius=31*FRACUNIT;h.height=56*FRACUNIT;h.speed=8;h.flags=MF_SOLID|MF_SHOOTABLE|MF_COUNTKILL|MF_FLOAT|MF_NOGRAVITY;h.spawnstate=S_HEAD_STND;h.seestate=S_HEAD_RUN1;h.missilestate=S_HEAD_ATK1;h.deathstate=S_HEAD_DIE1;h.doomednum=3005;h.seesound=sfx_cacsit;h.painsound=sfx_dmpain;h.deathsound=sfx_cacdth;h.activesound=sfx_dmact;mobjinfo[MT_HEAD]=h;h.spawnhealth=1000;h.radius=24*FRACUNIT;h.height=64*FRACUNIT;h.flags&=~(MF_FLOAT|MF_NOGRAVITY);h.spawnstate=S_BOSS_STND;h.seestate=S_BOSS_RUN1;h.missilestate=S_BOSS_ATK1;h.deathstate=S_BOSS_DIE1;h.doomednum=3003;mobjinfo[MT_BRUISER]=h;}
int main(void){const unsigned mask=(1u<<6)|(1u<<7);int frame;char path[128];unsigned char save[1024];init();
    assert(P_AbyssalModuleAssetPath(6,path,sizeof path)&&!strcmp(path,"monsters/abaddon/assets.pk3"));
    assert(!P_AbyssalModuleAssetPath(5,path,sizeof path)&&!P_AbyssalModuleAssetPath(6,path,2));
    setup(0,100,100);mobj_t *a=original(MT_HEAD);amMapReady();assert(!amId(a)&&a->health==400);
    setup(mask,0,0);a=original(MT_HEAD);amMapReady();assert(!amId(a));
    setup(mask,100,100);a=original(MT_HEAD);mobj_t *b=original(MT_HEAD);amMapReady();assert((amId(a)==6)+(amId(b)==6)==1);a=amRecords[0].actor;b=a==&pool[0]?&pool[1]:&pool[0];assert(a->health==1200&&(a->flags&MF_COUNTKILL)&&P_AbyssalModuleOriginal(a));amMapReady();assert(!amId(b));
    assert(P_AbyssalModuleFrame(a,&frame)==6&&frame==0);assert(!P_AbyssalModuleSpeciesMatch(a,b,1)&&P_AbyssalModuleSpeciesMatch(a,a,1));assert(!strcmp(P_AbyssalModuleSound(a,sfx_cacsit),"abyssal/abaddon/sight"));assert(!P_AbyssalModuleSound((mobj_t*)&frame,sfx_cacsit));
    a->target=b;assert(P_AbyssalModuleAttack(a));assert(used==4);assert(P_AbyssalModuleAttack(a));assert(used==7);for(int i=0;i<20;++i)P_AbyssalModuleAttack(a);assert(amFreeShot()<0&&used==34);assert(P_AbyssalModuleFrame(amShots[0].actor,&frame)==6&&frame>=32);amForget(amShots[0].actor);assert(amFreeShot()>=0);
    a->health=600;size_t n=P_AbyssalSave(NULL);assert(n<=sizeof save&&P_AbyssalSave(save)==n);assert(P_AbyssalLoad(save,n)==n&&amId(a)==6&&a->health==600);P_AbyssalModulesConfigure(0,100,100);assert(P_AbyssalLoad(save,n)==n&&!amId(a)&&a->health==200&&!P_AbyssalModuleOriginal(a));
    setup(mask,100,100);gamemap=8;b=original(MT_BRUISER);amDied(b);assert(!amRecords[1].pending);gamemode=commercial;gamemap=7;amDied(b);assert(!amRecords[1].pending);gamemap=1;amDied(b);assert(amRecords[1].pending==AM_PORTAL);b->health=0;b->flags|=MF_CORPSE;for(int i=0;i<AM_PORTAL;++i)amTick();a=amRecords[1].actor;assert(a&&amId(a)==7&&a->health==2400&&!(a->flags&MF_COUNTKILL)&&P_AbyssalModuleAdditional(a));a->health=2390;P_AbyssalModulePain(a);assert(a->health==2400);a->health=2000;P_AbyssalModulePain(a);assert(a->health==2000);for(int i=0;i<AM_REGEN;++i)amTick();P_AbyssalModulePain(a);assert(a->health==2060);a->health=1200;n=P_AbyssalSave(save);P_AbyssalModulesConfigure(0,100,100);assert(P_AbyssalLoad(save,n)==n&&!amId(a)&&a->health==500&&P_AbyssalModuleAdditional(a)&&!(a->flags&MF_COUNTKILL));
    setup(mask,100,100);b=original(MT_BRUISER);amDied(b);b->health=0;b->flags|=MF_CORPSE;clearance=0;amTick();assert(!amRecords[1].pending&&!amRecords[1].actor);assert(P_AbyssalLoad((const unsigned char*)"AB01",4)==4&&!amRecords[1].actor);
    puts("Abyssal native module fixture passed");return 0;}
