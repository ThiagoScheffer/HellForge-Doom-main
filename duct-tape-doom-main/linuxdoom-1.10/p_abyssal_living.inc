/* HELLFORGE Living Darkness native instance controller.
 * AB05 is retained unchanged for the two original external modules. New
 * records are explicit IDs in AB06; no mobj_t layout or state table changes. */
#include <math.h>
#include "r_data.h"
#include "p_weakpoints.h"
/* Environmental candidates and ability state are shared by all new modules. */
static void ldEnvReset(void),ldEnvTick(void),ldEnvForget(mobj_t *a);
static int ldEnvironmental(int id);
static int ldDark(const mobj_t *a),ldRatBody(const mobj_t *a),ldRatRoll(const mobj_t *a);
static void ldEnvCorpse(mobj_t *a);
static int ldEnvFrame(const mobj_t *a,int id,int s,int *frame);
static int ldEnvAttack(mobj_t *a,int id);
static const char *ldEnvSound(const mobj_t *a,int id,int sound);
enum { LD_FIRST=ABYSSAL_BLOOD_GHOST, LD_LAST=ABYSSAL_SMALLRAT,
       LD_MODULES=LD_LAST-LD_FIRST+1, LD_RECORDS=16, LD_DELAY=TICRATE,
       LD_PENDING=1, LD_ACTIVE=2, LD_SPENT=3, LD_REMOVE=4, LD_MELT_TICS=3*TICRATE };
typedef struct { unsigned id,status,delay; mobj_t *anchor,*actor,*killer; } ld_record_t;
static ld_record_t ldRecords[LD_RECORDS];
static unsigned ldRequested[LD_MODULES]={10,6,8,5,12,8,15};
static unsigned ldChance[LD_MODULES],ldMapScanned;
static uint32_t ldRng;
static int ldSlot(int id){return id>=LD_FIRST&&id<=LD_LAST?id-LD_FIRST:-1;}
static uint32_t ldRoll(void){uint32_t x=ldRng;x^=x<<13;x^=x>>17;x^=x<<5;return ldRng=x?x:1;}
void P_AbyssalModuleChance(int id,int chance){int i=ldSlot(id);if(i>=0)ldRequested[i]=abClamp(chance,100);}
static void ldReset(void){memset(ldRecords,0,sizeof ldRecords);memcpy(ldChance,ldRequested,sizeof ldChance);ldMapScanned=0;ldEnvReset();ldRng=abRandom^UINT32_C(0x7bf2179d);if(!ldRng)ldRng=1;}
static ld_record_t *ldFind(const mobj_t *a){unsigned i;if(a)for(i=0;i<LD_RECORDS;++i)if(ldRecords[i].actor==a)return &ldRecords[i];return NULL;}
static int ldId(const mobj_t *a){ld_record_t *r=ldFind(a);return r?(int)r->id:0;}
static int ldHostValid(int id){const abyssal_definition_t *d=P_AbyssalDefinition(id);const mobjinfo_t *i;
    if(!d||!P_AbyssalModuleImplemented(id))return 0;i=&mobjinfo[d->baseType];
    if(i->spawnhealth<=0||i->speed<=0||i->radius<=0||i->height<=0||
       (i->flags&(MF_SOLID|MF_SHOOTABLE|MF_COUNTKILL))!=(MF_SOLID|MF_SHOOTABLE|MF_COUNTKILL)||
       (i->flags&(MF_NOCLIP|MF_NOSECTOR|MF_NOBLOCKMAP|MF_MISSILE|MF_SKULLFLY)))return 0;
    switch(id){
    case ABYSSAL_BLOOD_GHOST:return (i->flags&(MF_FLOAT|MF_NOGRAVITY))==(MF_FLOAT|MF_NOGRAVITY)&&i->spawnstate==S_HEAD_STND&&i->seestate==S_HEAD_RUN1&&i->missilestate==S_HEAD_ATK1&&i->deathstate==S_HEAD_DIE1;
    case ABYSSAL_BLOT:case ABYSSAL_FLESHWIZARD:case ABYSSAL_SLIMEWORM:
    case ABYSSAL_CARRIONNETTE:return !(i->flags&(MF_FLOAT|MF_NOGRAVITY))&&i->spawnstate==S_TROO_STND&&i->seestate==S_TROO_RUN1&&i->missilestate==S_TROO_ATK1&&i->deathstate==S_TROO_DIE1;
    case ABYSSAL_SMALLRAT:
    case ABYSSAL_IMPTRITE:return !(i->flags&(MF_FLOAT|MF_NOGRAVITY))&&i->spawnstate==S_SARG_STND&&i->seestate==S_SARG_RUN1&&i->meleestate==S_SARG_ATK1&&i->deathstate==S_SARG_DIE1;
    default:return 0;}
}
static int ldAllowed(int id){int slot=ldSlot(id);return slot>=0&&abEnabled()&&ldChance[slot]&&P_AbyssalModuleAvailable(id)&&ldHostValid(id);}
static int ldMarineCorpse(const mobj_t *a){return ghPresent(a)&&!a->player&&(a->type==MT_MISC62||a->type==MT_MISC68||a->type==MT_MISC69)&&a->spawnpoint.type==a->info->doomednum;}
static int ldAnchorValid(int id,const mobj_t *a){if(id==ABYSSAL_BLOOD_GHOST)return ldMarineCorpse(a);
    if(id==ABYSSAL_SMALLRAT)return ldRatBody(a);
    return ghPresent(a)&&!a->player&&a->health<=0&&(a->flags&MF_CORPSE)&&!P_AbyssalId(a)&&
       ((id==ABYSSAL_CARRIONNETTE&&a->type==MT_UNDEAD)||(id==ABYSSAL_IMPTRITE&&a->type==MT_TROOP));}
static int ldReserved(const mobj_t *a){unsigned i;if(!a)return 0;for(i=0;i<LD_RECORDS;++i)if(ldRecords[i].anchor==a)return 1;return 0;}
static unsigned ldCount(int id,int active){unsigned i,n=0;for(i=0;i<LD_RECORDS;++i)if(ldRecords[i].id==(unsigned)id&&(!active||ldRecords[i].status==LD_PENDING||(ldRecords[i].status==LD_ACTIVE&&abLive(ldRecords[i].actor))))++n;return n;}
static int ldQueue(int id,mobj_t *anchor,mobj_t *killer){unsigned i;const abyssal_definition_t *d=P_AbyssalDefinition(id);int slot=ldSlot(id);
    if(!ldAllowed(id)||!d||ldReserved(anchor)||ldLegacyReserved(anchor)||!ldAnchorValid(id,anchor)||ldCount(id,0)>=(unsigned)d->mapLimit||ldCount(id,1)>=(unsigned)d->activeLimit)return 0;
    if(id==ABYSSAL_SMALLRAT?!ldRatRoll(anchor):ldRoll()%100>=ldChance[slot])return 0;
    for(i=0;i<LD_RECORDS;++i)if(!ldRecords[i].id){ldRecords[i]=(ld_record_t){(unsigned)id,LD_PENDING,LD_DELAY,anchor,NULL,killer};return 1;}return 0;}
static void ldMapReady(void){thinker_t *t;if(ldMapScanned)return;ldMapScanned=1;if(!ldAllowed(ABYSSAL_BLOOD_GHOST))return;
    for(t=thinkercap.next;t!=&thinkercap;t=t->next){if(t->function.acp1!=(actionf_p1)P_MobjThinker)continue;
        if(ldMarineCorpse((mobj_t*)t))ldQueue(ABYSSAL_BLOOD_GHOST,(mobj_t*)t,NULL);
        if(ldCount(ABYSSAL_BLOOD_GHOST,0)>=2)break;}}
void P_AbyssalDeathOutcome(mobj_t *a,mobj_t *killer,int gibbed){if(!a||!abEnabled()||P_AbyssalId(a)||a->player)return;
    if(a->type==MT_UNDEAD&&amOriginal(a,MT_UNDEAD))ldQueue(ABYSSAL_CARRIONNETTE,a,killer);
    else if(gibbed&&a->type==MT_TROOP&&amOriginal(a,MT_TROOP))ldQueue(ABYSSAL_IMPTRITE,a,killer);
    ldEnvCorpse(a);}
static void ldForget(mobj_t *a){unsigned i;if(!a)return;ldEnvForget(a);for(i=0;i<LD_RECORDS;++i){ld_record_t *r=&ldRecords[i];
    if(r->actor==a){r->actor=NULL;r->status=LD_SPENT;r->delay=0;}if(r->anchor==a){r->anchor=NULL;if(r->status==LD_PENDING){r->status=LD_SPENT;r->delay=0;}}
    if(r->killer==a){r->killer=NULL;if(r->id==ABYSSAL_SLIMEWORM||r->id==ABYSSAL_SMALLRAT)r->delay=0;}if(r->actor&&r->actor->target==a){r->actor->target=NULL;r->actor->threshold=0;}}}
static int ldNear(const mobj_t *a,const mobj_t *b,int range){int64_t x,y;if(!a||!b)return 0;x=((int64_t)a->x-b->x)/FRACUNIT;y=((int64_t)a->y-b->y)/FRACUNIT;return x*x+y*y<=(int64_t)range*range;}
static mobj_t *ldPlayer(void){mobj_t *p=players[consoleplayer].mo;return abLive(p)?p:NULL;}
static void ldDimensions(int id,fixed_t *radius,fixed_t *height){switch(id){
    case ABYSSAL_BLOOD_GHOST:*radius=16*FRACUNIT;*height=56*FRACUNIT;break;
    case ABYSSAL_CARRIONNETTE:*radius=16*FRACUNIT;*height=64*FRACUNIT;break;
    case ABYSSAL_IMPTRITE:*radius=20*FRACUNIT;*height=24*FRACUNIT;break;
    case ABYSSAL_BLOT:*radius=16*FRACUNIT;*height=32*FRACUNIT;break;
    case ABYSSAL_FLESHWIZARD:*radius=20*FRACUNIT;*height=64*FRACUNIT;break;
    case ABYSSAL_SLIMEWORM:*radius=20*FRACUNIT;*height=48*FRACUNIT;break;
    case ABYSSAL_SMALLRAT:*radius=8*FRACUNIT;*height=12*FRACUNIT;break;}}
/* The prospective actor is not linked into the map. Check candidate geometry
 * before allocating a thinker, and recheck actual placement once it exists. */
static int ldProbe(int id,fixed_t x,fixed_t y,mobj_t *anchor,fixed_t *z){const abyssal_definition_t *d=P_AbyssalDefinition(id);mobj_t probe={0};
    if(!d||!ldHostValid(id))return 0;probe.type=(mobjtype_t)d->baseType;probe.info=&mobjinfo[d->baseType];probe.x=x;probe.y=y;probe.radius=probe.info->radius;probe.height=probe.info->height;ldDimensions(id,&probe.radius,&probe.height);
    if((int64_t)x+probe.radius>INT32_MAX||(int64_t)x-probe.radius<INT32_MIN||(int64_t)y+probe.radius>INT32_MAX||(int64_t)y-probe.radius<INT32_MIN)return 0;
    probe.flags=probe.info->flags&~(MF_COUNTKILL|MF_PICKUP);probe.subsector=R_PointInSubsector(x,y);if(!probe.subsector||!probe.subsector->sector)return 0;
    probe.floorz=probe.z=probe.subsector->sector->floorheight;probe.ceilingz=probe.subsector->sector->ceilingheight;
    if(!P_CheckPosition(&probe,x,y)||(int64_t)tmceilingz-tmfloorz<probe.height)return 0;
    probe.floorz=probe.z=tmfloorz;probe.ceilingz=tmceilingz;
    if(id==ABYSSAL_BLOOD_GHOST&&(int64_t)probe.ceilingz-probe.z>=probe.height+8*FRACUNIT)probe.z+=8*FRACUNIT;
    if(anchor&&(!P_CheckSight(anchor,&probe)||llabs((int64_t)probe.floorz-anchor->floorz)>64*FRACUNIT))return 0;
    *z=probe.z;return 1;}
static mobj_t *ldSpawnAt(ld_record_t *r,fixed_t x,fixed_t y,fixed_t z){
    const abyssal_definition_t *d=P_AbyssalDefinition(r->id);mobj_t *a;
    if(!d)return NULL;
    a=P_SpawnMobj(x,y,z,(mobjtype_t)d->baseType);if(!a)return NULL;
    ldDimensions(r->id,&a->radius,&a->height);
    a->flags&=~(MF_COUNTKILL|MF_PICKUP|MF_SKULLFLY|MF_MISSILE|MF_NOCLIP);
    if(!P_TryMove(a,x,y)||a->z<a->floorz||(int64_t)a->z+a->height>a->ceilingz){P_RemoveMobj(a);return NULL;}
    a->health=d->health;a->reactiontime=0;a->angle=r->anchor?r->anchor->angle:0;
    a->target=r->id==ABYSSAL_SMALLRAT?NULL:abLive(r->killer)?r->killer:ldPlayer();
    r->actor=a;r->status=LD_ACTIVE;r->delay=ldEnvironmental(r->id)?TICRATE:0;
    if(a->target||r->id==ABYSSAL_SMALLRAT)P_SetMobjState(a,(statenum_t)a->info->seestate);
    S_StartSound(a,a->info->seesound);
    if(r->id==ABYSSAL_CARRIONNETTE&&r->anchor){
        mobj_t *body=r->anchor;r->anchor=NULL;
        if(ldAnchorValid(ABYSSAL_CARRIONNETTE,body))P_RemoveMobj(body);
    }
    return a;
}
static mobj_t *ldSpawn(ld_record_t *r){static const int offsets[9][2]={{0,0},{1,0},{0,1},{-1,0},{0,-1},{1,1},{-1,1},{1,-1},{-1,-1}};
    const abyssal_definition_t *d=P_AbyssalDefinition(r->id);unsigned i;fixed_t radius=mobjinfo[d->baseType].radius,height=mobjinfo[d->baseType].height;ldDimensions(r->id,&radius,&height);
    for(i=0;i<9;++i){fixed_t z;int64_t step=(int64_t)radius+r->anchor->radius+8*FRACUNIT;
        int64_t x=(int64_t)r->anchor->x+offsets[i][0]*step,y=(int64_t)r->anchor->y+offsets[i][1]*step;
        if(x<INT32_MIN||x>INT32_MAX||y<INT32_MIN||y>INT32_MAX||!ldProbe(r->id,(fixed_t)x,(fixed_t)y,r->anchor,&z))continue;
        if(r->id==ABYSSAL_SMALLRAT&&(!P_AbyssalDarkSite||P_AbyssalDarkSite((fixed_t)x,(fixed_t)y,z,blNight)<=0))continue;
        {mobj_t *a=ldSpawnAt(r,(fixed_t)x,(fixed_t)y,z);if(a)return a;}
    }return NULL;}
static void ldTick(void){unsigned i;for(i=0;i<LD_RECORDS;++i){ld_record_t *r=&ldRecords[i];if(r->status!=LD_PENDING)continue;
    if(!ldAllowed(r->id)||!ldAnchorValid(r->id,r->anchor)){r->status=LD_SPENT;r->delay=0;continue;}
    if((r->id==ABYSSAL_BLOOD_GHOST||r->id==ABYSSAL_SMALLRAT)&&!ldNear(r->anchor,ldPlayer(),512))continue;
    if(r->id==ABYSSAL_SMALLRAT&&!ldDark(r->anchor))continue;
    if(r->delay&&!--r->delay){if(!ldSpawn(r))r->status=LD_SPENT;r->killer=NULL;}}ldEnvTick();}
/* Deferred until after every save footer has restored actor indices. Called
 * before the next simulation's thinkers, even if Abyssal is disabled. */
/* Death visuals are handled outside the thinker traversal: never unlink a
 * corpse while a damage, blockmap or state-action callback is using it. */
int P_AbyssalGhostMeltAge(const mobj_t *a){ld_record_t *r=ldFind(a);return r&&r->id==ABYSSAL_BLOOD_GHOST&&r->status==LD_ACTIVE&&a->health<=0?(int)r->delay:-1;}
static void ldDeathCleanup(void){unsigned i;
    for(i=0;i<LD_RECORDS;++i){ld_record_t *r=&ldRecords[i];mobj_t *a=r->actor;
        if(r->status!=LD_ACTIVE||!ghPresent(a)||a->health>0||!(a->flags&MF_CORPSE))continue;
        if(r->id==ABYSSAL_IMPTRITE&&a->state&&(a->state==&states[S_SARG_DIE5]||a->state==&states[S_SARG_DIE6]||a->tics==-1)){
            /* IMHDH0 is never drawn: use the stock non-solid blood pile. */
            mobj_t *pile=P_SpawnMobj(a->x,a->y,ONFLOORZ,MT_MISC71);
            if(pile){pile->health=0;pile->flags&=~(MF_SOLID|MF_SHOOTABLE|MF_COUNTKILL|MF_SPECIAL);P_RemoveMobj(a);}
        }else if(r->id==ABYSSAL_BLOT&&a->tics==-1){P_RemoveMobj(a);
        }else if(r->id==ABYSSAL_BLOOD_GHOST){
            if(r->delay<LD_MELT_TICS)++r->delay;
        }
    }
}
void P_AbyssalModuleCleanup(void){unsigned i;
    /* Migrate an AB06 save made before corpse removal moved to emergence. */
    for(i=0;i<LD_RECORDS;++i){ld_record_t *r=&ldRecords[i];
        if(r->id==ABYSSAL_CARRIONNETTE&&r->status==LD_ACTIVE&&r->anchor&&ghPresent(r->actor)&&P_AbyssalModuleAvailable(r->id)){
            mobj_t *body=r->anchor;r->anchor=NULL;
            if(ldAnchorValid(ABYSSAL_CARRIONNETTE,body))P_RemoveMobj(body);
        }}
    ldDeathCleanup();for(i=0;i<LD_RECORDS;++i)if(ldRecords[i].status==LD_REMOVE){mobj_t *a=ldRecords[i].actor;if(ghPresent(a))P_RemoveMobj(a);ldRecords[i].actor=NULL;ldRecords[i].status=LD_SPENT;}
    for(i=0;i<AM_SHOTS;++i)if(amShots[i].actor&&ldSlot(amShots[i].id)>=0&&!P_AbyssalModuleAvailable(amShots[i].id)){mobj_t *a=amShots[i].actor;if(ghPresent(a))P_RemoveMobj(a);memset(&amShots[i],0,sizeof amShots[i]);}}
static int ldAttack(mobj_t *a){ld_record_t *r=ldFind(a);if(!r)return 0;if(r->status!=LD_ACTIVE||!abLive(a)||P_AbyssalModuleEmergence(a)>0||!abLive(a->target)||P_HellfireBlind(a)||P_Unseen(a->target)||!P_CheckSight(a,a->target))return 1;
    a->angle=R_PointToAngle2(a->x,a->y,a->target->x,a->target->y);
    if(ldEnvAttack(a,r->id))return 1;
    if(P_CheckMeleeRange(a)){
        if(r->id==ABYSSAL_IMPTRITE)P_DamageMobjAcid(a->target,a,P_AbyssalSupportDamage(a,6));
        else P_DamageMobj(a->target,a,a,r->id==ABYSSAL_CARRIONNETTE?40:15);
        return 1;}
    if(r->id==ABYSSAL_BLOOD_GHOST)amFire(a,MT_HEADSHOT,0);
    else if(r->id==ABYSSAL_CARRIONNETTE)amFire(a,MT_TROOPSHOT,0);
    return 1;}
static const char *ldSound(const mobj_t *a,int sound){const char *const *roles=NULL;const static char *const ghost[]={"abyssal/blood_ghost/sight","abyssal/blood_ghost/active","abyssal/blood_ghost/pain","abyssal/blood_ghost/death","abyssal/blood_ghost/attack"};
    const static char *const carrion[]={"abyssal/carrionnette/sight","abyssal/carrionnette/active","abyssal/carrionnette/pain",NULL,"abyssal/carrionnette/attack"};
    const static char *const trite[]={"abyssal/imptrite/sight","abyssal/imptrite/active","abyssal/imptrite/pain","abyssal/imptrite/death","abyssal/imptrite/attack"};
    switch(ldId(a)){case ABYSSAL_BLOOD_GHOST:roles=ghost;break;case ABYSSAL_CARRIONNETTE:roles=carrion;break;case ABYSSAL_IMPTRITE:roles=trite;break;default:return ldEnvSound(a,ldId(a),sound);}
    if(!a->info||!sound)return NULL;if(sound==a->info->seesound)return roles[0];if(sound==a->info->activesound)return roles[1];if(sound==a->info->painsound)return roles[2];if(sound==a->info->deathsound)return roles[3];if(sound==a->info->attacksound||sound==sfx_claw)return roles[4];return NULL;}
static int ldFrame(const mobj_t *a,int *frame){int id=ldId(a),s;unsigned i;if(!a||!frame)return 0;
    if(id&&a->state){s=(int)(a->state-states);
        if(id==ABYSSAL_BLOOD_GHOST){if(s>=S_HEAD_ATK1&&s<=S_HEAD_ATK3)*frame=2+s-S_HEAD_ATK1;else if(s>=S_HEAD_PAIN&&s<=S_HEAD_PAIN3)*frame=5;else if(s>=S_HEAD_DIE1&&s<=S_HEAD_DIE6){static const int f[]={5,6,8,10,12,14};*frame=f[s-S_HEAD_DIE1];if(s>=S_HEAD_DIE3&&s<=S_HEAD_DIE5&&a->tics<=4)++*frame;}else *frame=a->health>0?(leveltime/6)%2:14;}
        else if(id==ABYSSAL_CARRIONNETTE){if(s>=S_TROO_RUN1&&s<=S_TROO_RUN8)*frame=(s-S_TROO_RUN1)/2;else if(s>=S_TROO_ATK1&&s<=S_TROO_ATK3)*frame=4+s-S_TROO_ATK1;else if(s>=S_TROO_PAIN&&s<=S_TROO_PAIN2)*frame=9;else if(s>=S_TROO_DIE1&&s<=S_TROO_DIE5){static const int f[]={10,11,13,15,16};*frame=f[s-S_TROO_DIE1];}else *frame=a->health>0?0:16;}
        else if(id==ABYSSAL_IMPTRITE){if(s>=S_SARG_RUN1&&s<=S_SARG_RUN8)*frame=(s-S_SARG_RUN1)%6/2;else if(s>=S_SARG_ATK1&&s<=S_SARG_ATK3)*frame=s==S_SARG_ATK3?4:3;else if(s>=S_SARG_PAIN&&s<=S_SARG_PAIN2)*frame=3;else if(s>=S_SARG_DIE1&&s<=S_SARG_DIE6)*frame=5+(s-S_SARG_DIE1)/2;else *frame=a->health>0?3:6;if(a->health<=0&&*frame==7)*frame=6;}
        else if(!ldEnvFrame(a,id,s,frame))return 0;return id;}
    for(i=0;i<AM_SHOTS;++i)if(amShots[i].actor==a&&ldSlot(amShots[i].id)>=0){unsigned f=(unsigned)a->frame&FF_FRAMEMASK;*frame=(a->flags&MF_MISSILE)?32+(int)(f%2):34+(int)(f%3);return (int)amShots[i].id;}return 0;}
/* AB06 variable-length explicit IDs. Retain all spent anchor records so
 * reloading cannot reroll corpses; validate everything before publishing. */
enum { LD_HEADER=5, LD_WORDS=6, LD_SHOT_WORDS=3, LD_FOOTER=12 };
size_t P_AbyssalSave(unsigned char *out){size_t base=amLegacySave(out),bytes;unsigned i,n=0,shots=0;unsigned char *p;if(!base)return 0;
    for(i=0;i<LD_RECORDS;++i)if(ldRecords[i].id)++n;for(i=0;i<AM_SHOTS;++i)if(amShots[i].actor&&ldSlot(amShots[i].id)>=0)++shots;
    if(!n&&!shots)return base;bytes=4*(LD_HEADER+LD_MODULES+n*LD_WORDS+shots*LD_SHOT_WORDS)+LD_FOOTER;if(!out)return base+bytes;p=out+base;
    abPut(&p,6);abPut(&p,(uint32_t)base);abPut(&p,ldRng);abPut(&p,n);abPut(&p,shots);for(i=0;i<LD_MODULES;++i)abPut(&p,ldChance[i]);
    for(i=0;i<LD_RECORDS;++i)if(ldRecords[i].id){ld_record_t *r=&ldRecords[i];abPut(&p,r->id);abPut(&p,r->status);abPut(&p,r->delay);abPut(&p,abActorIndex(r->anchor));abPut(&p,abActorIndex(r->actor));abPut(&p,abActorIndex(r->killer));}
    for(i=0;i<AM_SHOTS;++i)if(amShots[i].actor&&ldSlot(amShots[i].id)>=0){abPut(&p,abActorIndex(amShots[i].actor));abPut(&p,amShots[i].id);abPut(&p,amShots[i].profile);}
    abPut(&p,(uint32_t)bytes);abPut(&p,(uint32_t)(base+bytes));memcpy(p,"AB06",4);return base+bytes;}
size_t P_AbyssalLoad(const unsigned char *data,size_t length){const unsigned char *p,*start,*end;uint32_t total,base,rng,n;unsigned i,j,shots,chance[LD_MODULES],counts[LD_MODULES]={0};ld_record_t records[LD_RECORDS]={{0}};am_shot_t newShots[AM_SHOTS]={{0}};
    if(!data||length<8||memcmp(data+length-4,"AB06",4))return amLegacyLoad(data,length);
    if(length<LD_FOOTER)return 0;
    {uint32_t bytes;p=data+length-LD_FOOTER;bytes=abGet(&p);total=abGet(&p);
     if(total>length||bytes>=total||bytes<4*(LD_HEADER+LD_MODULES)+LD_FOOTER)return 0;
     start=data+length-bytes;end=data+length-LD_FOOTER;p=start;
     if(abGet(&p)!=6)return total;base=abGet(&p);rng=abGet(&p);n=abGet(&p);shots=abGet(&p);
     if(!rng||base!=total-bytes||n>LD_RECORDS||shots>AM_SHOTS||bytes!=4*(LD_HEADER+LD_MODULES+n*LD_WORDS+shots*LD_SHOT_WORDS)+LD_FOOTER)return total;
     if(amLegacyLoad(data,length-bytes)!=base||!abLoadedValid)return total;}
    for(i=0;i<LD_MODULES;++i){chance[i]=abGet(&p);if(chance[i]>100)return total;}
    for(i=0;i<n;++i){ld_record_t *r=&records[i];uint32_t a,b,k;const abyssal_definition_t *d;int slot;
        r->id=abGet(&p);r->status=abGet(&p);r->delay=abGet(&p);a=abGet(&p);b=abGet(&p);k=abGet(&p);r->anchor=abActorAt(a);r->actor=abActorAt(b);r->killer=abActorAt(k);slot=ldSlot(r->id);d=P_AbyssalDefinition(r->id);
        if(slot<0||!d||!P_AbyssalModuleImplemented(r->id)||++counts[slot]>(unsigned)d->mapLimit||r->status<LD_PENDING||r->status>LD_REMOVE||r->delay>(r->id==ABYSSAL_BLOOD_GHOST&&r->status==LD_ACTIVE&&r->actor&&r->actor->health<=0?LD_MELT_TICS:(r->status==LD_ACTIVE?3*TICRATE:LD_DELAY))||(a&&!r->anchor)||(b&&!r->actor)||(k&&!r->killer)||
          (b&&(r->actor->type!=d->baseType||P_AbyssalId(r->actor)||(r->actor->flags&MF_COUNTKILL)))||(r->status==LD_PENDING&&(!a||b||!r->delay))||((r->status==LD_ACTIVE||r->status==LD_REMOVE)&&!b)||(r->status==LD_SPENT&&b))return total;
        for(j=0;j<i;++j)if((a&&records[j].anchor==r->anchor)||(b&&records[j].actor==r->actor))return total;
        if(!P_AbyssalModuleAvailable(r->id)||!ldHostValid(r->id)||!abEnabled()){r->status=b?LD_REMOVE:LD_SPENT;r->delay=0;r->killer=NULL;}}
    if(p>end||(size_t)(end-p)!=4*LD_SHOT_WORDS*shots)return total;
    for(i=0;i<shots;++i){uint32_t a=abGet(&p);newShots[i].actor=abActorAt(a);newShots[i].id=abGet(&p);newShots[i].profile=abGet(&p);
        if(!a||!newShots[i].actor||ldSlot(newShots[i].id)<0||!P_AbyssalModuleImplemented(newShots[i].id)||newShots[i].profile>1||(newShots[i].actor->type!=MT_HEADSHOT&&newShots[i].actor->type!=MT_TROOPSHOT&&newShots[i].actor->type!=MT_BRUISERSHOT))return total;
        for(j=0;j<i;++j)if(newShots[i].actor==newShots[j].actor)return total;for(j=0;j<AM_SHOTS;++j)if(newShots[i].actor==amShots[j].actor)return total;}
    {unsigned free=0;for(i=0;i<AM_SHOTS;++i)if(!amShots[i].actor)++free;if(shots>free)return total;}
    memcpy(ldRecords,records,sizeof records);memcpy(ldChance,chance,sizeof chance);ldRng=rng;ldMapScanned=1;
    for(i=0;i<shots;++i){int s=amFreeShot();amShots[s]=newShots[i];}return total;
}

#include "p_abyssal_environment.inc"

void P_AbyssalVisitModuleLights(abyssal_visual_visit_t visit,void *data){
    unsigned i;if(!visit||!abEnabled())return;
    for(i=0;i<AM_COUNT;++i){const am_record_t *r=&amRecords[i];
        if(r->active&&abLive(r->actor)&&P_AbyssalModuleAvailable(ABYSSAL_ABADDON+i))visit(r->actor,ABYSSAL_ABADDON+i,0,data);}
    for(i=0;i<LD_RECORDS;++i){const ld_record_t *r=&ldRecords[i];
        if(r->status==LD_ACTIVE&&abLive(r->actor)&&P_AbyssalModuleAvailable(r->id)&&
           (r->id==ABYSSAL_BLOT||r->id==ABYSSAL_FLESHWIZARD||r->id==ABYSSAL_BLOOD_GHOST))visit(r->actor,r->id,0,data);}
    for(i=0;i<AM_SHOTS;++i){const am_shot_t *r=&amShots[i];
        if(r->id==ABYSSAL_ABADDON&&r->actor&&ghPresent(r->actor)&&P_AbyssalModuleAvailable(r->id))visit(r->actor,r->id,1,data);}
}
