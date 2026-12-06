/* Common nocturnal variant. Native state is kept outside mobj_t/player_t.
 * AB03 appends a checked little-endian footer to the unchanged AB02 payload.
 * Collision callbacks never perform nested spatial queries or spawn actors. */
enum { BL_RELEASES=8, BL_DELAY=70, BL_SHOTS=16, BL_STATUS=64,
       BL_COOLDOWN=88, BL_BURN=3*TICRATE, BL_SHOT_LIFE=5*TICRATE,
       BL_DEPOSITS=64, BL_DEPOSIT_LIFE=30*TICRATE };
typedef struct { unsigned enabled,chance,limit,speed,abilities; } bl_config_t;
typedef struct { mobj_t *corpse,*actor; unsigned used,pending,cooldown; } bl_release_t;
typedef struct { mobj_t *actor,*source; unsigned age,hit,impact; } bl_shot_t;
typedef struct { mobj_t *victim,*source; unsigned remaining,next,serial; } bl_status_t;
typedef struct { fixed_t x,y,z; unsigned angle,age,used; } bl_deposit_t;
static bl_config_t blRequested={0,20,4,150,192},blPolicy;
static bl_release_t blRelease[BL_RELEASES];
static bl_shot_t blShots[BL_SHOTS];
static bl_status_t blStatus[BL_STATUS];
static bl_deposit_t blDeposits[BL_DEPOSITS];
static unsigned blNight,blSerial,blDepositNext,blReservations;
static unsigned blPlayerImpact[MAXPLAYERS],blClockMillis,blClockMode,blRestoreClock;
static uint32_t blRandom;
static mobj_t *blLaunching;
static int blEnabled(void){return abEnabled()&&blPolicy.enabled;}
static uint32_t blRoll(void){uint32_t x=blRandom;x^=x<<13;x^=x>>17;x^=x<<5;return blRandom=x?x:1;}
void P_AbyssalBloodyConfigure(int enabled,int chance,int limit,int speedPercent,int abilities){
    blRequested.enabled=!!enabled;blRequested.chance=abClamp(chance,100);
    blRequested.limit=abClamp(limit,BL_RELEASES);if(!blRequested.limit)blRequested.limit=1;
    blRequested.speed=abClamp(speedPercent,200);if(blRequested.speed<100)blRequested.speed=100;
    blRequested.abilities=(unsigned)abilities&(ABYSSAL_CORRUPTED_SHOT|ABYSSAL_CORRUPTED_BURN);
}
static void blReset(void){
    memset(blRelease,0,sizeof blRelease);memset(blShots,0,sizeof blShots);memset(blStatus,0,sizeof blStatus);memset(blDeposits,0,sizeof blDeposits);
    blPolicy=blRequested;blPolicy.enabled=blPolicy.enabled&&abPolicy.enabled;
    blNight=blSerial=blDepositNext=blReservations=0;blClockMillis=blClockMode=blRestoreClock=0;memset(blPlayerImpact,0,sizeof blPlayerImpact);blLaunching=NULL;
    blRandom=abRandom^0x8ac39f47u;if(!blRandom)blRandom=1;
}
void P_AbyssalNight(int night){blNight=P_AbyssalNightRequired()&&!!night;}
int P_AbyssalNightRequired(void){return blEnabled()||hxNightRequired()||P_AbyssalAzazelNightRequired()||P_AbyssalModuleAvailable(ABYSSAL_BLOT)||P_AbyssalModuleAvailable(ABYSSAL_FLESHWIZARD)||P_AbyssalModuleAvailable(ABYSSAL_SMALLRAT);}
void P_AbyssalEnvironment(int night,unsigned millis,int mode){P_AbyssalNight(night);blClockMillis=millis<86400000u?millis:0;blClockMode=mode==1?1u:0u;}
int P_AbyssalRestoredClock(unsigned *millis){if(!blRestoreClock||!millis)return 0;blRestoreClock=0;*millis=blClockMillis;return 1;}
static bl_release_t *blFind(const mobj_t *a){unsigned i;if(!a||!blPolicy.enabled)return NULL;for(i=0;i<BL_RELEASES;++i)if(blRelease[i].actor==a)return &blRelease[i];return NULL;}
static int blId(const mobj_t *a){return blFind(a)?ABYSSAL_BLOODY_LOST_SOUL:0;}
static int blAbilities(const mobj_t *a){return blFind(a)?(int)blPolicy.abilities:0;}
int P_AbyssalMovePercent(const mobj_t *a){return (amId(a)?amMovePercent(a):blEnabled()&&blFind(a)?(int)blPolicy.speed:hxMove(a))*P_AbyssalSupportSpeed(a);}
static unsigned blActive(void){unsigned n=0,i;for(i=0;i<BL_RELEASES;++i)if(blRelease[i].pending||abLive(blRelease[i].actor))++n;return n;}
static void blCancel(bl_release_t *r){if(r->used){memset(r,0,sizeof *r);--blReservations;}}
static bl_shot_t *blShot(const mobj_t *a){unsigned i;if(!a||!blPolicy.enabled)return NULL;for(i=0;i<BL_SHOTS;++i)if(blShots[i].actor==a)return &blShots[i];return NULL;}
int P_AbyssalBloodProjectile(const mobj_t *a){return blShot(a)!=NULL;}
static bl_status_t *blStatusFor(const mobj_t *a){unsigned i;if(!a||!blPolicy.enabled)return NULL;for(i=0;i<BL_STATUS;++i)if(blStatus[i].victim==a)return &blStatus[i];return NULL;}
int P_AbyssalCorrupted(const mobj_t *a){bl_status_t *s=blStatusFor(a);return s?(int)s->remaining:0;}
unsigned P_AbyssalCorruptionSerial(const mobj_t *a){unsigned i;if(!a||!blEnabled())return 0;for(i=0;i<MAXPLAYERS;++i)if(players[i].mo==a)return blPlayerImpact[i];return 0;}
static void blClearStatus(const mobj_t *a){bl_status_t *s=blStatusFor(a);if(s)memset(s,0,sizeof *s);}
static int blTarget(const mobj_t *a){return abLive(a)&&(abMonster(a)||P_AbyssalId(a))&&!blId(a);}
static int blProtected(const mobj_t *a){return a->player&&((a->player->cheats&CF_GODMODE)||a->player->powers[pw_invulnerability]);}
static void blBurn(mobj_t *v,mobj_t *source){unsigned i;bl_status_t *s;if(!(blPolicy.abilities&ABYSSAL_CORRUPTED_BURN)||!blTarget(v)||blProtected(v))return;
    s=blStatusFor(v);if(!s)for(i=0;i<BL_STATUS;++i)if(!blStatus[i].victim){s=&blStatus[i];break;}if(!s)return;
    /* Latest supernatural burn replaces the previous profile, never stacks.
       Refresh preserves the next tick so repeated hits cannot postpone damage. */
    for(i=0;i<AB_BURNS;++i)if(abBurn[i].victim==v)abDropBurn(&abBurn[i]);
    if(!s->victim)s->next=TICRATE;
    s->victim=v;s->source=source;s->remaining=BL_BURN;s->serial=blSerial;
}
static void blDeposit(const mobj_t *a){bl_deposit_t *d;if(!a||!a->subsector||!a->subsector->sector||llabs((int64_t)a->z-a->floorz)>24*FRACUNIT)return;
    d=&blDeposits[blDepositNext++%BL_DEPOSITS];*d=(bl_deposit_t){a->x,a->y,a->floorz,a->angle,0,1};
}
void P_AbyssalVisitCorruption(abyssal_pitch_visit_t visit,void *data){unsigned i;if(!visit||!blEnabled())return;for(i=0;i<BL_DEPOSITS;++i){const bl_deposit_t *d=&blDeposits[i];if(d->used)visit(d->x,d->y,d->z,(int)d->age,d->angle,data);}}
static void blForget(mobj_t *a){unsigned i;if(!blPolicy.enabled||!a)return;
    for(i=0;i<BL_RELEASES;++i){bl_release_t *r=&blRelease[i];if(r->corpse==a){if(r->pending){blCancel(r);continue;}r->corpse=NULL;}if(r->actor==a){r->actor=NULL;r->cooldown=0;}if(r->actor&&r->actor->target==a){r->actor->target=NULL;r->actor->threshold=0;}}
    for(i=0;i<BL_SHOTS;++i){bl_shot_t *s=&blShots[i];if(s->actor==a)memset(s,0,sizeof *s);else if(s->source==a){s->source=NULL;if(s->actor&&s->actor->target==a)s->actor->target=NULL;}}
    for(i=0;i<BL_STATUS;++i){bl_status_t *s=&blStatus[i];if(s->victim==a)memset(s,0,sizeof *s);else if(s->source==a)s->source=NULL;}
}
static void blDied(mobj_t *a){unsigned i;if(!blEnabled())return;blClearStatus(a);if(blFind(a)){blDeposit(a);return;}
    if(a->type!=MT_FATSO||(a->flags&MF_CORPSE)||!blNight||!blPolicy.chance||blReservations>=BL_RELEASES||blActive()>=blPolicy.limit)return;
    for(i=0;i<BL_RELEASES;++i)if(blRelease[i].corpse==a)return;
    if(blRoll()%100u>=blPolicy.chance)return;
    for(i=0;i<BL_RELEASES;++i)if(!blRelease[i].used){blRelease[i]=(bl_release_t){a,NULL,1,BL_DELAY,0};++blReservations;return;}
}
static int blVisuals(void){unsigned i;if(!blEnabled())return 0;if(blReservations)return 1;for(i=0;i<BL_SHOTS;++i)if(blShots[i].actor)return 1;for(i=0;i<BL_STATUS;++i)if(blStatus[i].victim)return 1;return 0;}
static void blVisit(abyssal_visual_visit_t visit,void *data){unsigned i;if(!blVisuals())return;
    for(i=0;i<BL_RELEASES;++i){const bl_release_t *r=&blRelease[i];if(r->pending&&r->corpse)visit(r->corpse,AB_VIS_BLOODY_WAKE,r->pending,data);if(abLive(r->actor))visit(r->actor,AB_VIS_BLOODY,r->cooldown,data);}
    for(i=0;i<BL_SHOTS;++i)if(ghPresent(blShots[i].actor))visit(blShots[i].actor,AB_VIS_BLOOD_SHOT,(int)blShots[i].age,data);
    for(i=0;i<BL_STATUS;++i)if(blStatus[i].victim)visit(blStatus[i].victim,AB_VIS_CORRUPTED,(int)blStatus[i].remaining,data);
}
/* Attack uses native missile launch; register BEFORE its first half-step. */
int P_AbyssalBloodAttack(mobj_t *a){unsigned i;bl_release_t *r=blFind(a);mobj_t *v;const mobjinfo_t *info=&mobjinfo[MT_HEADSHOT];
    if(!blEnabled()||!r||!abLive(a)||r->cooldown||!(blPolicy.abilities&ABYSSAL_CORRUPTED_SHOT)||(a->flags&MF_SKULLFLY))return 0;
    v=a->target;if(!abLive(v)||!ghDistance(a,v,640)||ghDistance(a,v,64)||!P_CheckSight(a,v))return 0;
    if((info->flags&(MF_MISSILE|MF_NOGRAVITY))!=(MF_MISSILE|MF_NOGRAVITY)||(info->flags&(MF_SOLID|MF_SHOOTABLE|MF_NOCLIP|MF_NOSECTOR))||info->height<=0||info->radius<=0||info->spawnstate<=S_NULL||info->spawnstate>=NUMSTATES||info->deathstate<=S_NULL||info->deathstate>=NUMSTATES)return 0;
    for(i=0;i<BL_SHOTS;++i)if(!blShots[i].actor)break;if(i==BL_SHOTS)return 0;
    r->cooldown=BL_COOLDOWN;if(P_MonsterFireLaunchAllowed(a,MT_HEADSHOT,0,0,0,0,0,18*FRACUNIT)){blLaunching=a;P_SpawnMissile(a,v,MT_HEADSHOT);blLaunching=NULL;}return 1;
}
int P_AbyssalRegisterBloodShot(mobj_t *a,mobj_t *shot){unsigned i;if(!blEnabled()||!a||a!=blLaunching||!shot||shot->type!=MT_HEADSHOT)return 0;
    for(i=0;i<BL_SHOTS;++i)if(!blShots[i].actor){blShots[i]=(bl_shot_t){shot,a,0,0,0};return 1;}return 0;
}
int P_AbyssalBloodHit(mobj_t *shot,mobj_t *v){bl_shot_t *s=blShot(shot);int before;if(!s)return 0;if(s->hit)return 1;s->hit=1;
    if(!blEnabled()||!abLive(v)||v==s->source||blId(v))return 1;
    before=v->health;P_DamageMobj(v,shot,s->source,8+(int)(blRoll()%9u));
    if(v->health<before&&abLive(v)){
        unsigned i;if(++blSerial==0)++blSerial;for(i=0;i<MAXPLAYERS;++i)if(players[i].mo==v)blPlayerImpact[i]=blSerial;
        blBurn(v,s->source);
    }return 1;
}
void P_AbyssalBloodImpact(mobj_t *shot){bl_shot_t *s=blShot(shot);if(!s||s->impact)return;s->impact=1;blDeposit(shot);}
static void blTick(void){unsigned i;if(!blEnabled())return;
    for(i=0;i<BL_RELEASES;++i){bl_release_t *r=&blRelease[i];if(r->pending){ab_release_t common={0};
        if(!blNight||!r->corpse||r->corpse->health>0||!(r->corpse->flags&MF_CORPSE)){blCancel(r);continue;}
        if(!--r->pending){common.corpse=r->corpse;common.id=ABYSSAL_BLOODY_LOST_SOUL;if(abSpawn(&common)){r->actor=common.actor;r->cooldown=BL_COOLDOWN/2;}else blCancel(r);}continue;
    }if(r->cooldown)--r->cooldown;}
    for(i=0;i<BL_SHOTS;++i){bl_shot_t *s=&blShots[i];if(!s->actor)continue;if(!ghPresent(s->actor)){memset(s,0,sizeof *s);continue;}if(++s->age>=BL_SHOT_LIFE){mobj_t *a=s->actor;P_RemoveMobj(a);}}
    for(i=0;i<BL_STATUS;++i){bl_status_t *s=&blStatus[i];mobj_t *v=s->victim;if(!v)continue;if(!blTarget(v)){memset(s,0,sizeof *s);continue;}if(s->remaining)--s->remaining;if(s->next)--s->next;
        if(!s->next){s->next=TICRATE;P_DamageMobjAbyssal(v,s->source,2);}if(s->victim&&!s->remaining)memset(s,0,sizeof *s);}
    for(i=0;i<BL_DEPOSITS;++i)if(blDeposits[i].used&&++blDeposits[i].age>=BL_DEPOSIT_LIFE)blDeposits[i].used=0;
}
/* AB03: 12 header words, 5 per release, 5 per projectile and 5 per status.
   Cosmetic deposits are not serialized, like the existing Ghoul pitch trails. */
enum { BL_WORDS=12+5*BL_RELEASES+5*BL_SHOTS+5*BL_STATUS, BL_BYTES=4*BL_WORDS+8, AB03_BYTES=AB02_BYTES+BL_BYTES };
static size_t abSave03(unsigned char *out){unsigned i;unsigned char *p;if(!abPolicy.enabled)return 0;if(!blPolicy.enabled)return abSave02(out);if(!out)return AB03_BYTES;
    abSave02(out);p=out+AB02_BYTES;abPut(&p,3);abPut(&p,blPolicy.enabled);abPut(&p,blPolicy.chance);abPut(&p,blPolicy.limit);abPut(&p,blPolicy.speed);abPut(&p,blPolicy.abilities);abPut(&p,blRandom);abPut(&p,blNight);abPut(&p,blSerial);abPut(&p,blReservations);abPut(&p,blClockMillis);abPut(&p,blClockMode);
    for(i=0;i<BL_RELEASES;++i){bl_release_t *r=&blRelease[i];abPut(&p,r->used);abPut(&p,abActorIndex(r->corpse));abPut(&p,abActorIndex(r->actor));abPut(&p,r->pending);abPut(&p,r->cooldown);}
    for(i=0;i<BL_SHOTS;++i){bl_shot_t *s=&blShots[i];abPut(&p,abActorIndex(s->actor));abPut(&p,abActorIndex(s->source));abPut(&p,s->age);abPut(&p,s->hit);abPut(&p,s->impact);}
    for(i=0;i<BL_STATUS;++i){bl_status_t *s=&blStatus[i];abPut(&p,abActorIndex(s->victim));abPut(&p,abActorIndex(s->source));abPut(&p,s->remaining);abPut(&p,s->next);abPut(&p,s->serial);}
    abPut(&p,AB03_BYTES);memcpy(p,"AB03",4);return AB03_BYTES;
}
static int blSavedSource(const mobj_t *a,const bl_release_t *r){unsigned j;if(!a)return 1;for(j=0;j<BL_RELEASES;++j)if(r[j].actor==a)return 1;return 0;}
static size_t abLoad03(const unsigned char *data,size_t length){const unsigned char *p;uint32_t version,rng,night,serial,count,clockMillis,clockMode;bl_config_t cfg;unsigned i,j,n=0,active=0;
    bl_release_t r[BL_RELEASES]={0};bl_shot_t shots[BL_SHOTS]={0};bl_status_t status[BL_STATUS]={0};
    if(!data||length<8||memcmp(data+length-4,"AB03",4)){size_t bytes=abLoad02(data,length);blPolicy.enabled=0;return bytes;}
    P_AbyssalReset();p=data+length-8;if(abGet(&p)!=AB03_BYTES||length<AB03_BYTES)return 0;
    if(abLoad02(data,length-BL_BYTES)!=AB02_BYTES||!abLoadedValid||!abPolicy.enabled)goto bad;
    p=data+length-BL_BYTES;version=abGet(&p);cfg.enabled=abGet(&p);cfg.chance=abGet(&p);cfg.limit=abGet(&p);cfg.speed=abGet(&p);cfg.abilities=abGet(&p);rng=abGet(&p);night=abGet(&p);serial=abGet(&p);count=abGet(&p);clockMillis=abGet(&p);clockMode=abGet(&p);
    if(version!=3||cfg.enabled!=1||cfg.chance>100||!cfg.limit||cfg.limit>BL_RELEASES||cfg.speed<100||cfg.speed>200||(cfg.abilities&~192u)||!rng||night>1||count>BL_RELEASES||clockMillis>=86400000u||clockMode>1)goto bad;
    for(i=0;i<BL_RELEASES;++i){uint32_t c,a;r[i].used=abGet(&p);c=abGet(&p);a=abGet(&p);r[i].pending=abGet(&p);r[i].cooldown=abGet(&p);r[i].corpse=abActorAt(c);r[i].actor=abActorAt(a);
        if(r[i].used>1||r[i].pending>BL_DELAY||r[i].cooldown>BL_COOLDOWN||(!r[i].used&&(c||a||r[i].pending||r[i].cooldown))||(c&&(!r[i].corpse||r[i].corpse->type!=MT_FATSO))||(a&&(!r[i].actor||r[i].actor->type!=MT_SKULL||abFind(r[i].actor)))||(r[i].pending&&(!c||a||r[i].corpse->health>0||!(r[i].corpse->flags&MF_CORPSE)))||(r[i].cooldown&&!a))goto bad;
        for(j=0;j<i;++j)if((a&&r[i].actor==r[j].actor)||(c&&r[i].corpse==r[j].corpse))goto bad;n+=r[i].used;active+=r[i].pending||abLive(r[i].actor);
    }if(n!=count||active>cfg.limit)goto bad;
    for(i=0;i<BL_SHOTS;++i){uint32_t a=abGet(&p),s=abGet(&p);shots[i].age=abGet(&p);shots[i].hit=abGet(&p);shots[i].impact=abGet(&p);shots[i].actor=abActorAt(a);shots[i].source=abActorAt(s);
        if(shots[i].age>=BL_SHOT_LIFE||shots[i].hit>1||shots[i].impact>1||(!a&&(s||shots[i].age||shots[i].hit||shots[i].impact))||(a&&(!shots[i].actor||shots[i].actor->type!=MT_HEADSHOT))||(s&&(!shots[i].source||!blSavedSource(shots[i].source,r)))||(a&&shots[i].actor->target!=shots[i].source))goto bad;
        for(j=0;j<i;++j)if(a&&shots[i].actor==shots[j].actor)goto bad;
    }
    for(i=0;i<BL_STATUS;++i){uint32_t v=abGet(&p),s=abGet(&p);status[i].remaining=abGet(&p);status[i].next=abGet(&p);status[i].serial=abGet(&p);status[i].victim=abActorAt(v);status[i].source=abActorAt(s);
        if((!v&&(s||status[i].remaining||status[i].next||status[i].serial))||(v&&(!abLive(status[i].victim)||!status[i].remaining||status[i].remaining>BL_BURN||!status[i].next||status[i].next>TICRATE||!status[i].serial||!blSavedSource(status[i].source,r)))||(s&&!status[i].source))goto bad;
        for(j=0;j<i;++j)if(v&&status[i].victim==status[j].victim)goto bad;
        for(j=0;j<BL_RELEASES;++j)if(v&&status[i].victim==r[j].actor)goto bad;
        for(j=0;j<AB_BURNS;++j)if(v&&status[i].victim==abBurn[j].victim)goto bad;
    }
    for(i=0;i<AB_RELEASES;++i)for(j=0;j<BL_RELEASES;++j)if(abRelease[i].prey&&abRelease[i].prey==r[j].actor)goto bad;
    blPolicy=cfg;blRandom=rng;blNight=night;blClockMillis=clockMillis;blClockMode=clockMode;blRestoreClock=clockMode;blSerial=serial;blReservations=count;memcpy(blRelease,r,sizeof r);memcpy(blShots,shots,sizeof shots);memcpy(blStatus,status,sizeof status);return AB03_BYTES;
bad:blPolicy.enabled=0;return AB03_BYTES;
}
