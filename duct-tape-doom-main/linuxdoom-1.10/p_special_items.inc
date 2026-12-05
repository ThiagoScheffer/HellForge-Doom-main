/* Native simulation, included by p_user.c. No renderer dependence or new TU. */
#include "p_special_items.h"
#include "p_inventory_policy.h"
#include "i_lan.h"
#include "m_arcade.h"
#include "s_sound.h"
#include "i_sound.h"
#include "sounds.h"
#include <stdint.h>
#include <string.h>
#define PT_CAP 512
#define PT_TICS (6*TICRATE)
#define PT_RADIUS 450 //updated to be better effective
#define PT_CARRY 2
static struct { unsigned char count[SPECIAL_ITEM_COUNT+1],selected; } spPlayers[MAXPLAYERS];
typedef struct { mobj_t *actor,*target[PT_TARGETS]; unsigned state,owner,tics; int sound; } pt_record;
int (*P_ProtonSound)(int,const mobj_t *) = NULL;
static void ptStop(pt_record *r){if(r->sound){I_StopSound(r->sound);r->sound=0;}}
static void ptSound(pt_record *r,int cue){ptStop(r);if(P_ProtonSound)r->sound=P_ProtonSound(cue,r->actor);}
static pt_record ptRecords[PT_CAP];
static int spRequest,ptHigh,ptCapturing;
static int spDeathCount=-1;
static int spPlayer(const player_t *p){int i;for(i=0;i<MAXPLAYERS;i++)if(p==players+i)return i;return -1;}
int P_SpecialEnabled(void){return !netgame&&!lan_session&&!deathmatch&&!demoplayback&&!demorecording&&!arcade_active;}
int P_SpecialCount(const player_t *p,int id){int i=spPlayer(p);return i>=0&&id>0&&id<=SPECIAL_ITEM_COUNT?spPlayers[i].count[id]:0;}
int P_SpecialSelected(const player_t *p){int i=spPlayer(p);return i>=0&&spPlayers[i].selected?spPlayers[i].selected:SPECIAL_PROTON;}
static pt_record *ptFind(const mobj_t *a){int i;if(!a)return NULL;if(a->type!=MT_MISC20)return NULL;for(i=0;i<ptHigh;i++)if(ptRecords[i].actor==a)return ptRecords+i;return NULL;}
static pt_record *ptFree(void){int i;for(i=0;i<PT_CAP;i++)if(!ptRecords[i].actor){if(i>=ptHigh)ptHigh=i+1;return ptRecords+i;}return NULL;}
static int ptEligible(const mobj_t *a){return a&&a->health>0&&(a->flags&MF_SHOOTABLE)&&((a->flags&MF_COUNTKILL)||a->type==MT_SKULL);}
static int ptLive(const mobj_t *a){return a&&a->thinker.function.acp1==(actionf_p1)P_MobjThinker;}
static int ptUnused(unsigned i){int j;for(j=0;j<ptHigh;j++)if(ptRecords[j].actor&&ptRecords[j].owner==i&&(ptRecords[j].state==PT_ARMING||ptRecords[j].state==PT_ARMED))return 1;return 0;}
static int ptActive(unsigned i){int j;for(j=0;j<ptHigh;j++)if(ptRecords[j].actor&&ptRecords[j].owner==i&&ptRecords[j].state>=PT_ARMING&&ptRecords[j].state<=PT_CAPTURE)return 1;return 0;}
static int spGive(player_t *p){int i=spPlayer(p);if(i<0||spPlayers[i].count[SPECIAL_PROTON]+ptUnused(i)>=PT_CARRY)return 0;++spPlayers[i].count[SPECIAL_PROTON];spPlayers[i].selected=SPECIAL_PROTON;p->message="PROTON TRAP ACQUIRED";return 1;}
static int spRoll(const mobj_t *a,unsigned salt,unsigned chance){uint32_t h=EQ_Hash((uint32_t)gameepisode^salt);h=EQ_Hash(h^(uint32_t)gamemap);h=EQ_Hash(h^(uint32_t)a->spawnpoint.x);h=EQ_Hash(h^(uint32_t)a->spawnpoint.y);h=EQ_Hash(h^(uint32_t)a->spawnpoint.angle);return h%100u<chance;}
void P_SpecialMapPickup(mobj_t *a){pt_record *r;if(!P_SpecialEnabled()||a->type!=MT_MISC20||!(a->flags&MF_SPECIAL)||!spRoll(a,0x50543031u,10))return;if(!(r=ptFree()))return;*r=(pt_record){0};r->actor=a;r->state=PT_PICKUP;r->owner=MAXPLAYERS;}
void P_SpecialBackpack(player_t *p,const mobj_t *a){if(P_SpecialEnabled()&&a->spawnpoint.type>0&&!(a->flags&MF_DROPPED)&&spRoll(a,0x50544250u,35))spGive(p);}
int P_SpecialTouch(player_t *p,mobj_t *a){pt_record *r=ptFind(a);if(!r)return 0;if(!P_SpecialEnabled()||r->state!=PT_PICKUP||!spGive(p))return -1;return 1;}
void P_SpecialClearInput(void){spRequest=0;}
void P_SpecialInput(int action){if(P_SpecialEnabled()&&P_FluidAmmoInputAllowed()&&(action==SPECIAL_DEPLOY||action==SPECIAL_SWITCH))spRequest|=action;}
void P_SpecialLevelReset(void){int i;for(i=0;i<ptHigh;i++)ptStop(ptRecords+i);memset(ptRecords,0,sizeof ptRecords);spRequest=0;ptHigh=0;ptCapturing=0;}
void P_SpecialNewGame(void){P_SpecialLevelReset();memset(spPlayers,0,sizeof spPlayers);}
void P_SpecialExit(void){int i;for(i=0;i<ptHigh;i++){pt_record *r=ptRecords+i;if(r->actor&&r->owner<MAXPLAYERS&&(r->state==PT_ARMING||r->state==PT_ARMED)&&spPlayers[r->owner].count[SPECIAL_PROTON]<PT_CARRY)++spPlayers[r->owner].count[SPECIAL_PROTON];}P_SpecialLevelReset();}
void P_SpecialForget(mobj_t *a){int i,j;pt_record *r=ptFind(a);if(r){ptStop(r);if(r->state==PT_CAPTURE&&ptCapturing>0)--ptCapturing;memset(r,0,sizeof *r);}while(ptHigh>0&&!ptRecords[ptHigh-1].actor)--ptHigh;if(ptCapturing)for(i=0;i<ptHigh;i++)for(j=0;j<PT_TARGETS;j++)if(ptRecords[i].target[j]==a)ptRecords[i].target[j]=NULL;}
int P_ProtonState(const mobj_t *a){pt_record *r=ptFind(a);return r?(int)r->state:0;}
static pt_record *ptHolding(const mobj_t *a){int i,j;if(!ptCapturing||!ptEligible(a))return NULL;for(i=0;i<ptHigh;i++)if(ptRecords[i].actor&&ptRecords[i].state==PT_CAPTURE)for(j=0;j<PT_TARGETS;j++)if(ptRecords[i].target[j]==a)return ptRecords+i;return NULL;}
int P_ProtonHeld(const mobj_t *a){return a&&a->health>0&&ptHolding(a)!=NULL;}
float P_ProtonProgress(const mobj_t *a){pt_record *r=ptHolding(a);return r?(float)r->tics/PT_TICS:0.f;}
const mobj_t *P_ProtonTarget(const mobj_t *a,int j){pt_record *r=ptFind(a);return r&&r->state==PT_CAPTURE&&j>=0&&j<PT_TARGETS?r->target[j]:NULL;}
static double ptDistance(const mobj_t *a,const mobj_t *b){double x=((double)a->x-b->x)/FRACUNIT,y=((double)a->y-b->y)/FRACUNIT,z=((double)a->z+a->height/2-b->z-b->height/2)/FRACUNIT;return x*x+y*y+z*z;}
int P_SpecialRecover(player_t *p){int i=spPlayer(p),j;pt_record *best=NULL;double near=65.*65.;if(!P_SpecialEnabled()||i<0||!p->mo||p->health<=0)return 0;for(j=0;j<ptHigh;j++){pt_record *r=ptRecords+j;double d;fixed_t dx,dy;angle_t angle;if(!r->actor||r->owner!=(unsigned)i||(r->state!=PT_ARMING&&r->state!=PT_ARMED))continue;d=ptDistance(p->mo,r->actor);if(d>=near)continue;dx=r->actor->x-p->mo->x;dy=r->actor->y-p->mo->y;angle=R_PointToAngle2(p->mo->x,p->mo->y,r->actor->x,r->actor->y)-p->mo->angle;if((dx||dy)&&angle>ANG45&&angle<(angle_t)(0-ANG45))continue;if(!P_CheckSight(p->mo,r->actor))continue;best=r;near=d;}if(!best||spPlayers[i].count[SPECIAL_PROTON]>=PT_CARRY)return 0;++spPlayers[i].count[SPECIAL_PROTON];P_RemoveMobj(best->actor);p->message="PROTON TRAP RECOVERED";return 1;}
static void ptDeploy(player_t *p,int i){pt_record *r;mobj_t *a;int angle;fixed_t x,y;if(!spPlayers[i].count[SPECIAL_PROTON]){p->message="NO PROTON TRAP";return;}if(ptActive(i)){p->message="PROTON TRAP ALREADY DEPLOYED";return;}if(!(r=ptFree()))return;angle=p->mo->angle>>ANGLETOFINESHIFT;x=p->mo->x+48*finecosine[angle];y=p->mo->y+48*finesine[angle];/* Spawn at player first; use native collision-aware placement, never teleport through walls. */a=P_SpawnMobj(p->mo->x,p->mo->y,ONFLOORZ,MT_MISC20);a->flags&=~(MF_SPECIAL|MF_COUNTITEM);a->flags|=MF_DROPPED;if(!P_TryMove(a,x,y)||!P_CheckSight(p->mo,a)){P_RemoveMobj(a);p->message="CANNOT DEPLOY HERE";return;}a->z=a->floorz;a->momx=a->momy=a->momz=0;*r=(pt_record){0};r->actor=a;r->owner=i;r->state=PT_ARMING;ptSound(r,PT_SOUND_ARMING);--spPlayers[i].count[SPECIAL_PROTON];p->message="PROTON TRAP ARMING";}
void P_SpecialPlayerTick(player_t *p){int i=spPlayer(p),request;if(i!=consoleplayer)return;request=spRequest;spRequest=0;if(!P_SpecialEnabled()||!P_FluidAmmoInputAllowed()||!p->mo||p->health<=0||p->playerstate!=PST_LIVE)return;if(request&SPECIAL_SWITCH){int next=P_SpecialSelected(p)%SPECIAL_ITEM_COUNT+1;spPlayers[i].selected=next;p->message="SPECIAL ITEM: PROTON TRAP";}if((request&SPECIAL_DEPLOY)&&P_SpecialSelected(p)==SPECIAL_PROTON)ptDeploy(p,i);}
static void ptAcquire(pt_record *r){int j,initial=r->state!=PT_CAPTURE;for(j=0;j<PT_TARGETS;j++){thinker_t *t;mobj_t *best=NULL;double near=(double)PT_RADIUS*PT_RADIUS;if(r->target[j])continue;for(t=thinkercap.next;t!=&thinkercap;t=t->next){mobj_t *a;double d;if(t->function.acp1!=(actionf_p1)P_MobjThinker)continue;a=(mobj_t*)t;if(!ptEligible(a)||P_ProtonHeld(a))continue;d=ptDistance(a,r->actor);if(d>near||!P_CheckSight(r->actor,a))continue;best=a;near=d;}if(!best)break;if(r->state!=PT_CAPTURE)++ptCapturing;r->state=PT_CAPTURE;r->target[j]=best;best->momx=best->momy=best->momz=0;best->flags&=~MF_SKULLFLY;}if(initial&&r->state==PT_CAPTURE){ptSound(r,PT_SOUND_ACTIVATED);r->tics=0;players[r->owner].message="PROTON TRAP TRIGGERED";}}
static void ptBlood(mobj_t *a,int burst){int j;if(a->type==MT_SKULL||(a->flags&MF_NOBLOOD))return;for(j=0;j<burst;j++){mobj_t *b=P_SpawnBlood(a->x,a->y,a->z+a->height/2,24);int f=((j*FINEANGLES/burst)+(leveltime*97))&FINEMASK;if(a->type==MT_HEAD)b->flags|=1<<MF_TRANSSHIFT;b->momx=3*finecosine[f];b->momy=3*finesine[f];b->momz=(1+j%3)*FRACUNIT;}}
void P_SpecialTick(void){int i,j;if(!P_SpecialEnabled())return;for(i=0;i<ptHigh;i++){pt_record *r=ptRecords+i;mobj_t *a=r->actor;if(a&&r->sound&&I_SoundIsPlaying(r->sound))I_SoundAt(r->sound,a->x,a->y,a->z);if(!a||r->state==PT_PICKUP||r->state==PT_SPENT)continue;if(r->state==PT_ARMING){if(++r->tics>=PT_TICS){r->state=PT_ARMED;r->tics=0;ptSound(r,PT_SOUND_READY);}}if(r->state==PT_ARMED){ptAcquire(r);if(r->state==PT_ARMED&&(!r->sound||!I_SoundIsPlaying(r->sound)))ptSound(r,PT_SOUND_WAITING);continue;}if(r->state!=PT_CAPTURE)continue;ptAcquire(r);++r->tics;for(j=0;j<PT_TARGETS;j++){mobj_t *m=r->target[j];fixed_t dx,dy,dz,step;if(!ptLive(m)||!ptEligible(m)){r->target[j]=NULL;continue;}if(!P_CheckSight(a,m)){r->target[j]=NULL;continue;}m->momx=m->momy=m->momz=0;if((r->tics+7*j)%70==1&&m->info&&m->info->painsound)S_StartSound(m,m->info->painsound);dx=(fixed_t)(((int64_t)a->x-m->x)/5);dy=(fixed_t)(((int64_t)a->y-m->y)/5);step=8*FRACUNIT;if(dx>step)dx=step;if(dx< -step)dx=-step;if(dy>step)dy=step;if(dy< -step)dy=-step;P_TryMove(m,m->x+dx,m->y+dy);dz=(fixed_t)(((int64_t)a->z+20*FRACUNIT-m->z-m->height/2)/5);if(m->z+dz>=m->floorz&&m->z+dz+m->height<=m->ceilingz)m->z+=dz;if(r->tics%21==0)ptBlood(m,2);if(r->tics>=PT_TICS){ptBlood(m,10);r->target[j]=NULL;P_ProtonKill(m,players[r->owner].mo);}}if(r->tics>=PT_TICS){r->state=PT_SPENT;ptSound(r,PT_SOUND_FINISHED);if(ptCapturing>0)--ptCapturing;r->tics=0;players[r->owner].message="PROTON TRAP SPENT";}}}
/* PT01: little-endian fixed records, length and magic at EOF; old saves remain readable. */
static void spPut(unsigned char **p,uint32_t x){int j;for(j=0;j<4;j++)*(*p)++=(unsigned char)(x>>(j*8));}
static uint32_t spGet(const unsigned char **p){uint32_t x=0;int j;for(j=0;j<4;j++)x|=(uint32_t)*(*p)++<<(j*8);return x;}
static unsigned ptIndex(const mobj_t *a){thinker_t *t;unsigned n=0;if(!a)return 0;for(t=thinkercap.next;t!=&thinkercap;t=t->next)if(t->function.acp1==(actionf_p1)P_MobjThinker){++n;if((const mobj_t*)t==a)return n;}return 0;}
static mobj_t *ptAt(unsigned n){thinker_t *t;if(!n)return NULL;for(t=thinkercap.next;t!=&thinkercap;t=t->next)if(t->function.acp1==(actionf_p1)P_MobjThinker&&!--n)return (mobj_t*)t;return NULL;}
size_t P_SpecialSave(unsigned char *out){unsigned n=0,i,j;size_t size;unsigned char *p=out;for(i=0;i<ptHigh;i++)if(ptRecords[i].actor)n++;size=4+MAXPLAYERS*8+n*32+8;if(!out)return size;spPut(&p,n);for(i=0;i<MAXPLAYERS;i++){spPut(&p,spPlayers[i].count[SPECIAL_PROTON]);spPut(&p,P_SpecialSelected(players+i));}for(i=0;i<ptHigh;i++){pt_record *r=ptRecords+i;if(!r->actor)continue;spPut(&p,ptIndex(r->actor));spPut(&p,r->state);spPut(&p,r->owner);spPut(&p,r->tics);for(j=0;j<4;j++)spPut(&p,ptEligible(r->target[j])?ptIndex(r->target[j]):0);}spPut(&p,(uint32_t)size);memcpy(p,"PT01",4);return size;}
size_t P_SpecialLoad(const unsigned char *data,size_t len){const unsigned char *p;unsigned bytes,n,i,j;P_SpecialNewGame();if(!data||len<8||memcmp(data+len-4,"PT01",4))return 0;p=data+len-8;bytes=spGet(&p);if(bytes>len||bytes<4+MAXPLAYERS*8+8)return 0;p=data+len-bytes;n=spGet(&p);if(n>PT_CAP||bytes!=4+MAXPLAYERS*8+n*32+8)return bytes;for(i=0;i<MAXPLAYERS;i++){unsigned count=spGet(&p),selected=spGet(&p);if(count>PT_CARRY||selected!=SPECIAL_PROTON)goto invalid;spPlayers[i].count[SPECIAL_PROTON]=count;spPlayers[i].selected=selected;}ptHigh=(int)n;for(i=0;i<n;i++){pt_record *r=ptRecords+i;r->actor=ptAt(spGet(&p));r->state=spGet(&p);r->owner=spGet(&p);r->tics=spGet(&p);if(!r->actor||r->actor->type!=MT_MISC20||r->state<PT_PICKUP||r->state>PT_SPENT||r->owner>MAXPLAYERS||(r->state==PT_PICKUP)!=(r->owner==MAXPLAYERS)||r->tics>PT_TICS)goto invalid;for(j=0;j<i;j++)if(ptRecords[j].actor==r->actor)goto invalid;for(j=0;j<4;j++){unsigned ref=spGet(&p);r->target[j]=ptAt(ref);if(ref&&(!ptEligible(r->target[j])||r->state!=PT_CAPTURE))goto invalid;}}for(i=0;i<MAXPLAYERS;i++)if(spPlayers[i].count[SPECIAL_PROTON]+ptUnused(i)>PT_CARRY)goto invalid;
    for(i=0;i<n;i++)if(ptRecords[i].state==PT_CAPTURE)++ptCapturing;
    return bytes;invalid:P_SpecialNewGame();return bytes;}

int P_ProtonTogether(const mobj_t *a,const mobj_t *b){pt_record *r=ptHolding(a);return r&&r==ptHolding(b);}
void P_ProtonVisit(void (*visit)(const mobj_t *,int,void *),void *data){int i;if(!visit)return;for(i=0;i<ptHigh;i++)if(ptRecords[i].actor)visit(ptRecords[i].actor,ptRecords[i].state,data);}
void P_SpecialDeathSnapshot(void){spDeathCount=P_SpecialCount(players+consoleplayer,SPECIAL_PROTON);}
void P_SpecialDeathRestore(int success){if(success&&spDeathCount>=0){int n=spDeathCount;if(n+ptUnused(consoleplayer)>PT_CARRY){int i;for(i=0;i<ptHigh;i++){pt_record *r=ptRecords+i;if(r->actor&&r->owner==(unsigned)consoleplayer&&(r->state==PT_ARMING||r->state==PT_ARMED)){P_RemoveMobj(r->actor);break;}}}spPlayers[consoleplayer].count[SPECIAL_PROTON]=(unsigned char)n;}spDeathCount=-1;}
