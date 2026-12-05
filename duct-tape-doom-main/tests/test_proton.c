/* Executes the actual native special-item module with a minimal mocked world.
 * Build from Linux source root using -I linuxdoom-1.10 and -lm. */
#include "doomdef.h"
#include "p_local.h"
#include "doomstat.h"
#include "p_ammunition.h"
#include <assert.h>
#include <stdio.h>
#include <math.h>
#include <string.h>
#include "p_special_items.inc"
player_t players[MAXPLAYERS];
int consoleplayer,gameepisode=1,gamemap=1,leveltime,lan_session,arcade_active;
boolean netgame,deathmatch,demoplayback,demorecording;
thinker_t thinkercap;
fixed_t finesine[5*FINEANGLES/4];fixed_t *finecosine=finesine+FINEANGLES/4;
static int soundCue=-1, soundHandle, soundPlaying, soundStops, soundStarts[5];
static int mockSound(int cue,const mobj_t *origin){assert(origin);soundCue=cue;++soundStarts[cue];soundPlaying=1;return ++soundHandle;}
void I_SoundAt(int handle,fixed_t x,fixed_t y,fixed_t z){(void)handle;(void)x;(void)y;(void)z;}
void I_StopSound(int handle){if(handle){soundPlaying=0;++soundStops;}}
int I_SoundIsPlaying(int handle){return handle&&soundPlaying;}
static unsigned pains;
static mobjinfo_t testInfo={0};
void S_StartSound(void *origin,int sound){assert(origin&&sound==sfx_dmpain);++pains;}
static mobj_t pool[2048];static unsigned used,killed,blood,blocked,moveBlocked;static mobj_t *invisible;
void P_MobjThinker(mobj_t *a){(void)a;}
int P_FluidAmmoInputAllowed(void){return 1;}
angle_t R_PointToAngle2(fixed_t x,fixed_t y,fixed_t xx,fixed_t yy){return (angle_t)(uint64_t)(atan2((double)yy-y,(double)xx-x)*4294967296.0/(2*3.141592653589793)+4294967296.0);}
mobj_t *P_SpawnMobj(fixed_t x,fixed_t y,fixed_t z,mobjtype_t type){mobj_t *a=&pool[used++];assert(used<2048);memset(a,0,sizeof *a);a->x=x;a->y=y;a->z=z==ONFLOORZ?0:z;a->ceilingz=256*FRACUNIT;a->height=type==MT_MISC20?8*FRACUNIT:32*FRACUNIT;a->health=100;a->type=type;a->info=&testInfo;a->flags=type==MT_MISC20?MF_SPECIAL:(type==MT_PLAYER||type==MT_BLOOD)?MF_SHOOTABLE:MF_SHOOTABLE|MF_COUNTKILL;a->thinker.function.acp1=(actionf_p1)P_MobjThinker;a->thinker.prev=thinkercap.prev;a->thinker.next=&thinkercap;thinkercap.prev->next=&a->thinker;thinkercap.prev=&a->thinker;return a;}
void P_RemoveMobj(mobj_t *a){P_SpecialForget(a);a->thinker.prev->next=a->thinker.next;a->thinker.next->prev=a->thinker.prev;a->thinker.function.acp1=NULL;}
boolean P_TryMove(mobj_t *a,fixed_t x,fixed_t y){if(moveBlocked)return false;a->x=x;a->y=y;return true;}
boolean P_CheckSight(mobj_t *a,mobj_t *b){return !blocked&&a!=invisible&&b!=invisible;}
mobj_t *P_SpawnBlood(fixed_t x,fixed_t y,fixed_t z,int damage){(void)damage;++blood;return P_SpawnMobj(x,y,z,MT_BLOOD);}
void P_ProtonKill(mobj_t *a,mobj_t *source){assert(source==players[0].mo);++killed;a->health=-100;P_RemoveMobj(a);}
static void reset(void){P_SpecialNewGame();P_ProtonSound=mockSound;memset(soundStarts,0,sizeof soundStarts);soundCue=-1;soundHandle=soundPlaying=soundStops=0;memset(players,0,sizeof players);thinkercap.next=thinkercap.prev=&thinkercap;used=killed=blood=blocked=moveBlocked=pains=0;testInfo.painsound=sfx_dmpain;invisible=NULL;leveltime=0;players[0].mo=P_SpawnMobj(0,0,0,MT_PLAYER);players[0].mo->player=players;players[0].health=100;players[0].playerstate=PST_LIVE;}
static void tick(int n){while(n--){++leveltime;P_SpecialTick();}}
static mobj_t *getTrap(int state){int i;for(i=0;i<ptHigh;i++)if(ptRecords[i].state==(unsigned)state&&ptRecords[i].actor)return ptRecords[i].actor;return NULL;}
static void deploy(void){P_SpecialInput(SPECIAL_DEPLOY);P_SpecialPlayerTick(players);}
static void roundtrip(void){unsigned char save[20000];size_t n=P_SpecialSave(NULL);assert(n<sizeof save);assert(P_SpecialSave(save)==n);assert(P_SpecialLoad(save,n)==n);}
int main(void){int i,roll10=0,roll35=0;for(i=0;i<5*FINEANGLES/4;i++)finesine[i]=(fixed_t)(FRACUNIT*sin(i*2*3.141592653589793/FINEANGLES));reset();
 mobj_t sample={0};sample.spawnpoint.type=17;for(i=0;i<10000;i++){sample.spawnpoint.x=(short)i;sample.spawnpoint.y=(short)(i/43);roll10+=spRoll(&sample,0x50543031u,10);roll35+=spRoll(&sample,0x50544250u,35);}assert(roll10>850&&roll10<1150&&roll35>3300&&roll35<3700);printf("deterministic rolls: %d/10000 cell, %d/10000 backpack\n",roll10,roll35);
 assert(spGive(players)&&spGive(players)&&!spGive(players));moveBlocked=1;deploy();assert(P_SpecialCount(players,1)==2&&!getTrap(PT_ARMING)&&soundStarts[PT_SOUND_ARMING]==0);moveBlocked=0;deploy();assert(getTrap(PT_ARMING)&&P_SpecialCount(players,1)==1&&soundCue==PT_SOUND_ARMING);assert(!spGive(players));roundtrip();assert(P_SpecialRecover(players));assert(P_SpecialCount(players,1)==2&&!getTrap(PT_ARMING));deploy();tick(209);assert(getTrap(PT_ARMING));tick(1);assert(getTrap(PT_ARMED)&&soundCue==PT_SOUND_READY);soundPlaying=0;tick(1);assert(soundCue==PT_SOUND_WAITING);roundtrip();tick(1);assert(soundCue==PT_SOUND_WAITING);assert(P_SpecialRecover(players));assert(!soundPlaying);assert(P_SpecialCount(players,1)==2);puts("capacity, blocked deployment, arming/recovery and arming/armed saves passed");
 deploy();mobj_t *t=getTrap(PT_ARMING);assert(t);mobj_t *enemy[6];for(i=0;i<5;i++)enemy[i]=P_SpawnMobj((60+i*5)*FRACUNIT,20*FRACUNIT,32*FRACUNIT,(mobjtype_t)(i==0?MT_SKULL:i==1?MT_PAIN:MT_HEAD));enemy[5]=P_SpawnMobj(900*FRACUNIT,8*FRACUNIT,32*FRACUNIT,MT_TROOP);invisible=enemy[4];tick(210);assert(P_ProtonState(t)==PT_CAPTURE&&!P_SpecialRecover(players)&&soundCue==PT_SOUND_ACTIVATED);for(i=0;i<4;i++)assert(P_ProtonHeld(enemy[i]));assert(!P_ProtonHeld(enemy[4])&&!P_ProtonHeld(enemy[5]));{double before=ptDistance(t,enemy[0]);tick(10);assert(ptDistance(t,enemy[0])<before*.2&&pains>0);}tick(90);roundtrip();assert(P_ProtonState(t)==PT_CAPTURE&&P_ProtonHeld(enemy[0]));enemy[5]->x=80*FRACUNIT;tick(1);assert(P_ProtonHeld(enemy[5])&&soundStarts[PT_SOUND_ACTIVATED]==1);tick(108);assert(killed==0);tick(1);assert(killed==5&&P_ProtonState(t)==PT_SPENT&&blood>0&&!P_SpecialRecover(players)&&soundCue==PT_SOUND_FINISHED);assert(enemy[4]->health>0&&enemy[5]->health<0);roundtrip();assert(P_ProtonState(t)==PT_SPENT);printf("late capture, timing, blood (%u particles), spent device and capture/spent saves passed\n",blood);
 deploy();assert(P_SpecialCount(players,1)==0);P_SpecialExit();assert(P_SpecialCount(players,1)==1&&!getTrap(PT_ARMING));P_SpecialLevelReset();assert(P_SpecialCount(players,1)==1);P_SpecialDeathSnapshot();P_SpecialNewGame();P_SpecialDeathRestore(1);assert(P_SpecialCount(players,1)==1);P_SpecialNewGame();assert(P_SpecialCount(players,1)==0);puts("level exit, level reset, death recovery, new campaign passed");
 netgame=true;assert(!P_SpecialEnabled());P_SpecialInput(SPECIAL_DEPLOY);assert(spRequest==0);netgame=false;demoplayback=true;assert(!P_SpecialEnabled());demoplayback=false;unsigned char data[16]={0};assert(P_SpecialLoad(data,sizeof data)==0);puts("compatibility and old-save checks passed");
 return 0;}
