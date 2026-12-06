/* AB04: two independent encounter profiles, outside native actor layouts.
 * World searches occur at bounded intervals, never from a collision callback. */
enum { HX_PORTAL_TICS=3*TICRATE, HX_FURY_TICS=3*TICRATE, HX_FURY_LIMIT=16,
       HX_SHOTS=32, HX_MARINES=2, HX_BURST_GAP=3, HX_RECOVERY=28, HX_LEGACY_BURST_GAP=4, HX_LEGACY_RECOVERY=53 };
typedef struct { unsigned enabled,chance,health,fury,radius,speed; } hx_hell_config_t;
typedef struct { unsigned enabled,chance,limit,health,rain; } hx_marine_config_t;
typedef struct { mobj_t *actor; unsigned remaining; } hx_fury_t;
typedef struct { mobj_t *actor; unsigned burst,next,cooldown; } hx_marine_t;
typedef struct { mobj_t *actor,*source; unsigned profile; } hx_shot_t;
static hx_hell_config_t hxHellRequested={0,30,400,1,384,125},hxHell;
static hx_marine_config_t hxMarineRequested={0,8,2,240,15},hxMarine;
static struct { mobj_t *actor,*corpse,*portal; unsigned eligible,decision,remaining,spent,scan,dirty;
    int maxHealth; fixed_t x,y,z,originX,originY,originZ; unsigned originValid; } hx;
static hx_fury_t hxFury[HX_FURY_LIMIT];static hx_marine_t hxMarines[HX_MARINES];static hx_shot_t hxShots[HX_SHOTS];
static unsigned hxRain,hxRainTics,hxMarineDecision,hxMarineUsed,hxMarineScan,hxFuryScan;
static uint32_t hxRng;
static int hxEnabled(void){return abEnabled()&&(hxHell.enabled||hxMarine.enabled);}
static uint32_t hxRoll(void){uint32_t x=hxRng;x^=x<<13;x^=x>>17;x^=x<<5;return hxRng=x?x:1;}
void P_AbyssalHellConfigure(int enabled,int chanceTenths,int healthPercent,int fury,int radius,int speedPercent){
    hxHellRequested=(hx_hell_config_t){!!enabled,abClamp(chanceTenths,1000),abClamp(healthPercent,600),!!fury,abClamp(radius,640),abClamp(speedPercent,175)};
    if(hxHellRequested.health<100)hxHellRequested.health=100;if(hxHellRequested.radius<128)hxHellRequested.radius=128;if(hxHellRequested.speed<100)hxHellRequested.speed=100;
}
void P_AbyssalMarineConfigure(int enabled,int chance,int limit,int health,int rainPercent){
    hxMarineRequested=(hx_marine_config_t){!!enabled,abClamp(chance,100),abClamp(limit,2),abClamp(health,400),abClamp(rainPercent,60)};
    if(!hxMarineRequested.limit)hxMarineRequested.limit=1;if(hxMarineRequested.health<60)hxMarineRequested.health=60;if(hxMarineRequested.rain<5)hxMarineRequested.rain=5;
}
static void hxReset(void){memset(&hx,0,sizeof hx);memset(hxFury,0,sizeof hxFury);memset(hxMarines,0,sizeof hxMarines);memset(hxShots,0,sizeof hxShots);
    hxHell=hxHellRequested;hxMarine=hxMarineRequested;hxHell.enabled&=abPolicy.enabled;hxMarine.enabled&=abPolicy.enabled;
    hxRain=hxRainTics=hxMarineDecision=hxMarineUsed=hxMarineScan=hxFuryScan=0;hxRng=abRandom^0x6c8e9cf5u;if(!hxRng)hxRng=1;
}
static int hxNightRequired(void){return abEnabled()&&hxHell.enabled;}
int P_AbyssalRainRequired(void){return abEnabled()&&hxMarine.enabled;}
void P_AbyssalRain(int percent){hxRain=P_AbyssalRainRequired()?abClamp(percent,100):0;}
static hx_marine_t *hxMarineFor(const mobj_t *a){unsigned i;if(!a||!abPolicy.enabled||!hxMarine.enabled)return NULL;for(i=0;i<HX_MARINES;++i)if(hxMarines[i].actor==a)return &hxMarines[i];return NULL;}
static int hxId(const mobj_t *a){return a&&abPolicy.enabled&&hxHell.enabled&&hx.actor==a?ABYSSAL_HELL_REVENANT:hxMarineFor(a)?ABYSSAL_DEMON_MARINE:0;}
static int hxAbilities(const mobj_t *a){int id=hxId(a);return id==ABYSSAL_HELL_REVENANT?(ABYSSAL_INFERNAL_SHOT|(hxHell.fury?ABYSSAL_FURY:0)):id==ABYSSAL_DEMON_MARINE?ABYSSAL_MARINE_PLASMA:0;}
static int hxMaxHealth(const mobj_t *a){return hxId(a)==ABYSSAL_HELL_REVENANT?hx.maxHealth:(int)hxMarine.health;}
int P_AbyssalReplacement(const mobj_t *a){return hxMarineFor(a)!=NULL;}
static hx_fury_t *hxFuryFor(const mobj_t *a){unsigned i;if(!a||!hxHell.enabled||!hxHell.fury||!abPolicy.enabled)return NULL;for(i=0;i<HX_FURY_LIMIT;++i)if(hxFury[i].actor==a)return &hxFury[i];return NULL;}
int P_AbyssalFurious(const mobj_t *a){return hxFuryFor(a)!=NULL;}
static int hxMove(const mobj_t *a){return P_AbyssalReplacement(a)?125:P_AbyssalFurious(a)?(int)hxHell.speed:100;}
static int hxOrdinary(const mobj_t *a){return abLive(a)&&!a->player&&(a->flags&MF_COUNTKILL)&&!(a->flags&(MF_ARENA|MF_ARENAOLD))&&!P_AbyssalId(a)&&!P_AbyssalSummoned(a)&&a->type!=MT_CYBORG&&a->type!=MT_SPIDER&&a->type!=MT_BRUISER&&a->type!=MT_VILE&&a->type!=MT_KEEN&&a->type!=MT_FATSO&&a->type!=MT_BABY;}
static mobj_t *hxPlayer(void){mobj_t *p=players[consoleplayer].mo;return abLive(p)&&!P_Unseen(p)?p:NULL;}
void P_AbyssalFuryTarget(mobj_t *a){mobj_t *p;if(!P_AbyssalFurious(a)||!(p=hxPlayer()))return;a->target=p;a->threshold=BASETHRESHOLD;a->reactiontime=0;}
/* Only native attack state chains are accelerated. Pain, death, resurrection,
 * projectile and ordinary walk frame timings are untouched. */
int P_AbyssalStateTics(const mobj_t *a,int state,int tics){int n,k;if(P_AbyssalReplacement(a)&&state>=S_SPOS_ATK1&&state<=S_SPOS_ATK3)return state==S_SPOS_ATK2?10:8;if(tics<=1||!P_AbyssalFurious(a)||!a->info)return tics;
    n=a->info->missilestate;for(k=0;k<32&&n>S_NULL&&n<NUMSTATES&&n!=a->info->seestate&&n!=a->info->spawnstate;++k){if(n==state){int value=(int)(((int64_t)tics*(k?65:75)+99)/100);return value>0?value:1;}int next=states[n].nextstate;if(next==n)break;n=next;}
    return tics;
}
static int hxOriginal(const mobj_t *a,int type){return a&&a->type==type&&(a->spawnpoint.type==mobjinfo[type].doomednum||(type==MT_UNDEAD&&ED_IsOriginal(a)))&&!(a->flags&(MF_ARENA|MF_ARENAOLD))&&!ED_IsAdditional(a);}
static unsigned hxDeferred(int type){return ED_DeferredType(type);}
static void hxMapReady(void){thinker_t *t;if(!hxEnabled()||!hxHell.enabled)return;
    hx.eligible=hxDeferred(MT_UNDEAD)>0;
    for(t=thinkercap.next;t!=&thinkercap&&!hx.eligible;t=t->next)if(t->function.acp1==(actionf_p1)P_MobjThinker&&hxOriginal((mobj_t*)t,MT_UNDEAD))hx.eligible=1;
    hx.dirty=1;
}
static int hxComplete(void){thinker_t *t;if(!hx.eligible||hxDeferred(MT_UNDEAD))return 0;
    for(t=thinkercap.next;t!=&thinkercap;t=t->next)if(t->function.acp1==(actionf_p1)P_MobjThinker){mobj_t *a=(mobj_t*)t;if(a->type==MT_UNDEAD&&abLive(a)&&!P_AbyssalId(a))return 0;}return 1;
}
static void hxCancel(void){mobj_t *p=hx.portal;hx.portal=NULL;hx.remaining=0;if(ghPresent(p))P_RemoveMobj(p);}
static void hxDied(mobj_t *a){hx_marine_t *m=hxMarineFor(a);hx_fury_t *f=hxFuryFor(a);if(m)m->burst=m->next=m->cooldown=0;if(f)memset(f,0,sizeof *f);
    if(hxHell.enabled&&a->type==MT_UNDEAD&&!P_AbyssalId(a)&&!(a->flags&MF_CORPSE)){hx.dirty=1;hx.corpse=a;hx.originX=a->x;hx.originY=a->y;hx.originZ=a->floorz;hx.originValid=1;}
}
static void hxForget(mobj_t *a){unsigned i;if(!hxEnabled())return;if(hx.actor==a)hx.actor=NULL;if(hx.corpse==a){hx.corpse=NULL;hx.dirty=1;}if(hx.portal==a)hx.portal=NULL;
    for(i=0;i<HX_MARINES;++i){if(hxMarines[i].actor==a)memset(&hxMarines[i],0,sizeof hxMarines[i]);else if(hxMarines[i].actor&&hxMarines[i].actor->target==a){hxMarines[i].actor->target=NULL;hxMarines[i].burst=hxMarines[i].next=0;}}
    for(i=0;i<HX_FURY_LIMIT;++i)if(hxFury[i].actor==a)memset(&hxFury[i],0,sizeof hxFury[i]);
    for(i=0;i<HX_SHOTS;++i){if(hxShots[i].actor==a)memset(&hxShots[i],0,sizeof hxShots[i]);else if(hxShots[i].source==a){hxShots[i].source=NULL;if(hxShots[i].actor&&hxShots[i].actor->target==a)hxShots[i].actor->target=NULL;}}
    if(hx.actor&&hx.actor->target==a)hx.actor->target=NULL;
}
static void hxRefreshFury(void){mobj_t *a=hx.actor,*p=hxPlayer();unsigned visits=0,count=0;int bx,by,ring,x,y,maxRing;
    if(!hxHell.fury||!abLive(a)||!p)return;bx=(int)(((int64_t)a->x-bmaporgx)>>MAPBLOCKSHIFT);by=(int)(((int64_t)a->y-bmaporgy)>>MAPBLOCKSHIFT);maxRing=(hxHell.radius+127)/128;
    for(ring=0;ring<=maxRing&&visits<128&&count<HX_FURY_LIMIT;++ring)for(y=by-ring;y<=by+ring&&visits<128&&count<HX_FURY_LIMIT;++y)for(x=bx-ring;x<=bx+ring&&visits<128&&count<HX_FURY_LIMIT;++x){mobj_t *b;if(x<0||y<0||x>=bmapwidth||y>=bmapheight||(abs(x-bx)!=ring&&abs(y-by)!=ring))continue;
        for(b=blocklinks[(size_t)y*bmapwidth+x];b&&visits<128&&count<HX_FURY_LIMIT;b=b->bnext){hx_fury_t *f;unsigned i;++visits;if(!hxOrdinary(b)||!ghDistance(a,b,hxHell.radius)||!P_CheckSight(a,b))continue;
            f=hxFuryFor(b);if(!f)for(i=0;i<HX_FURY_LIMIT;++i)if(!hxFury[i].actor){f=&hxFury[i];break;}if(!f)continue;f->actor=b;f->remaining=HX_FURY_TICS;++count;P_AbyssalFuryTarget(b);}}
}
static void hxHellTick(void){unsigned i;int check=0;if(!hxHell.enabled)return;
    for(i=0;i<HX_FURY_LIMIT;++i)if(hxFury[i].actor&&(!hxOrdinary(hxFury[i].actor)||!--hxFury[i].remaining))memset(&hxFury[i],0,sizeof hxFury[i]);
    if(abLive(hx.actor)){if(hxFuryScan)--hxFuryScan;else{hxFuryScan=17;hxRefreshFury();}return;}
    if(hx.spent||!hx.eligible)return;
    if(hx.scan)--hx.scan;else{hx.scan=TICRATE-1;check=1;}if(hx.dirty){hx.dirty=0;check=1;}
    if(hx.remaining){if(!blNight||!hx.originValid||(hx.corpse&&hx.corpse->health>0)||(check&&!hxComplete())){hxCancel();return;}
        if(!hx.portal&&hx.remaining>8)hx.portal=P_SpawnMobj(hx.x,hx.y,hx.z,MT_TFOG);
        if(!--hx.remaining){mobj_t *a=NULL;if(hxComplete())a=ghSpawnAt(MT_UNDEAD,hx.x,hx.y,hx.z,hx.corpse,NULL);hxCancel();hx.spent=1;
            if(a){int64_t health=(int64_t)mobjinfo[MT_UNDEAD].spawnhealth*hxHell.health/100;hx.maxHealth=(int)(health>INT32_MAX?INT32_MAX:health);hx.actor=a;a->health=hx.maxHealth;a->target=hxPlayer();if(hx.corpse)a->angle=hx.corpse->angle;if(a->target)P_SetMobjState(a,(statenum_t)a->info->seestate);} }return;}
    if(!check||!hxComplete())return;
    if(!hx.decision)hx.decision=hxRoll()%1000u<hxHell.chance?1:2;
    if(hx.decision!=1||!blNight||!hx.originValid||(hx.corpse&&hx.corpse->health>0)||!hxPlayer())return;
    if(hx.corpse){if(!ghChoosePosition(MT_UNDEAD,hx.corpse,NULL,&hx.x,&hx.y,&hx.z)){hx.spent=1;return;}}
    else {hx.x=hx.originX;hx.y=hx.originY;if(!ghProbeAt(MT_UNDEAD,hx.x,hx.y,NULL,NULL,&hx.z)||llabs((int64_t)hx.z-hx.originZ)>64*FRACUNIT){hx.spent=1;return;}}
    hx.portal=P_SpawnMobj(hx.x,hx.y,hx.z,MT_TFOG);hx.remaining=HX_PORTAL_TICS;S_StartSound(hx.portal,sfx_telept);
}
static int hxCanMarine(mobj_t *a,mobj_t *p){return hxOriginal(a,MT_SHOTGUY)&&abLive(a)&&!P_AbyssalId(a)&&!a->target&&!a->threshold&&a->health==a->info->spawnhealth&&
    (a->state==&states[a->info->spawnstate]||a->state==&states[S_SPOS_STND2])&&!P_CheckSight(p,a);}
/* Conservative visibility policy: never transform a monster in geometric LOS.
 * Original slot and actor address stay intact; ED bookkeeping is unchanged. */
static void hxReplaceMarine(void){thinker_t *t;mobj_t *p=hxPlayer(),*best=NULL;unsigned n=0,i;if(!p)return;
    for(t=thinkercap.next;t!=&thinkercap;t=t->next)if(t->function.acp1==(actionf_p1)P_MobjThinker){mobj_t *a=(mobj_t*)t;if(hxCanMarine(a,p)){++n;if(hxRoll()%n==0)best=a;}}
    if(!best)return;for(i=0;i<HX_MARINES;++i)if(!hxMarines[i].actor){hxMarines[i].actor=best;best->health=hxMarine.health;P_AbyssalMarineArt(best,(int)(best->state-states));++hxMarineUsed;return;}
}
int P_AbyssalMarineCanAttack(const mobj_t *a){hx_marine_t *m=hxMarineFor(a);return !m||!m->cooldown;}
void P_AbyssalMarineArt(mobj_t *a,int state){int frame=-1;if(!P_AbyssalReplacement(a))return;
    if(state==S_SPOS_STND||state==S_SPOS_STND2)frame=0;
    else if(state>=S_SPOS_RUN1&&state<=S_SPOS_RUN8)frame=(state-S_SPOS_RUN1)/2;
    else if(state>=S_SPOS_ATK1&&state<=S_SPOS_ATK3)frame=state==S_SPOS_ATK2?5|FF_FULLBRIGHT:4;
    else if(state>=S_SPOS_PAIN&&state<=S_SPOS_PAIN2)frame=6;
    else if(state>=S_SPOS_DIE1&&state<=S_SPOS_DIE5)frame=7+(state-S_SPOS_DIE1)*6/4;
    else if(state>=S_SPOS_XDIE1&&state<=S_SPOS_XDIE9)frame=14+state-S_SPOS_XDIE1;
    if(frame>=0&&sprites&&SPR_PLAY<numsprites&&(frame&FF_FRAMEMASK)<sprites[SPR_PLAY].numframes){a->sprite=SPR_PLAY;a->frame=frame;}
}
int P_AbyssalMarineAttack(mobj_t *a){hx_marine_t *m=hxMarineFor(a);if(!m)return 0;if(m->cooldown||!abLive(a->target)||P_Unseen(a->target)||!P_CheckSight(a,a->target))return 1;
    a->threshold=BASETHRESHOLD*2;a->reactiontime=0;
    m->burst=2;m->next=HX_BURST_GAP;m->cooldown=HX_RECOVERY;if(P_MonsterFireLaunchAllowed(a,MT_ARACHPLAZ,0,0,0,0,0,0))P_SpawnMissile(a,a->target,MT_ARACHPLAZ);return 1;}
int P_AbyssalHellAttack(mobj_t *a){if(hxId(a)!=ABYSSAL_HELL_REVENANT)return 0;if(abLive(a->target)&&!P_Unseen(a->target)&&P_CheckSight(a,a->target)&&P_MonsterFireLaunchAllowed(a,MT_FATSHOT,0,0,0,0,0,0))P_SpawnMissile(a,a->target,MT_FATSHOT);return 1;}
void P_AbyssalRegisterVariantShot(mobj_t *source,mobj_t *shot){unsigned i;int id=hxId(source);amRegisterShot(source,shot);if(!shot||!((id==ABYSSAL_HELL_REVENANT&&shot->type==MT_FATSHOT)||(id==ABYSSAL_DEMON_MARINE&&shot->type==MT_ARACHPLAZ)))return;
    for(i=0;i<HX_SHOTS;++i)if(!hxShots[i].actor){hxShots[i]=(hx_shot_t){shot,source,id==ABYSSAL_HELL_REVENANT?8:9};return;}}
static void hxMarineTick(void){unsigned i;if(!hxMarine.enabled)return;
    for(i=0;i<HX_MARINES;++i){hx_marine_t *m=&hxMarines[i];mobj_t *a=m->actor;if(!abLive(a))continue;if(m->cooldown)--m->cooldown;
        if(m->burst){if(a->state!=&states[S_SPOS_ATK2]||!abLive(a->target)||P_Unseen(a->target)||!P_CheckSight(a,a->target)){m->burst=m->next=0;continue;}if(m->next&&!--m->next){--m->burst;if(m->burst)m->next=HX_BURST_GAP;if(P_MonsterFireLaunchAllowed(a,MT_ARACHPLAZ,0,0,0,0,0,0))P_SpawnMissile(a,a->target,MT_ARACHPLAZ);}}}
    if(hxRain<hxMarine.rain){hxRainTics=0;return;}if(hxRainTics<3*TICRATE)++hxRainTics;if(hxRainTics<3*TICRATE||hxMarineUsed>=hxMarine.limit||hxMarineDecision==2)return;
    if(!hxMarineDecision){hxMarineDecision=hxRoll()%100u<hxMarine.chance?1:2;if(hxMarineDecision==2)return;}
    if(hxMarineScan){--hxMarineScan;return;}hxMarineScan=TICRATE-1;hxReplaceMarine();
}
static void hxTick(void){if(!hxEnabled())return;hxHellTick();hxMarineTick();}
static int hxProfile(const mobj_t *a){unsigned i;int id;if(!a||!hxEnabled())return 0;id=hxId(a);if(id==ABYSSAL_HELL_REVENANT)return 6;if(id==ABYSSAL_DEMON_MARINE)return 7;if(a==hx.portal)return 10;for(i=0;i<HX_SHOTS;++i)if(hxShots[i].actor==a)return hxShots[i].profile;return 0;}
static int hxVisuals(void){unsigned i;if(!hxEnabled())return 0;if(abLive(hx.actor)||ghPresent(hx.portal))return 1;for(i=0;i<HX_MARINES;++i)if(abLive(hxMarines[i].actor))return 1;for(i=0;i<HX_FURY_LIMIT;++i)if(hxFury[i].actor)return 1;for(i=0;i<HX_SHOTS;++i)if(hxShots[i].actor)return 1;return 0;}
static void hxVisit(abyssal_visual_visit_t visit,void *data){unsigned i;if(!hxVisuals())return;if(abLive(hx.actor))visit(hx.actor,AB_VIS_HELL,0,data);if(ghPresent(hx.portal))visit(hx.portal,AB_VIS_HELL_PORTAL,hx.remaining,data);
    for(i=0;i<HX_FURY_LIMIT;++i)if(abLive(hxFury[i].actor))visit(hxFury[i].actor,AB_VIS_FURY,hxFury[i].remaining,data);
    for(i=0;i<HX_MARINES;++i)if(abLive(hxMarines[i].actor))visit(hxMarines[i].actor,AB_VIS_MARINE,hxMarines[i].burst,data);
    for(i=0;i<HX_SHOTS;++i)if(ghPresent(hxShots[i].actor))visit(hxShots[i].actor,hxShots[i].profile==8?AB_VIS_HELL_SHOT:AB_VIS_MARINE_SHOT,0,data);}
/* The AB04 suffix is independently framed; AB02 or AB03 may precede it.
 * No native structure sizes or stable IDs are changed. */
enum { HX_HEADER=40, HX_WORDS=HX_HEADER+4*HX_MARINES+2*HX_FURY_LIMIT+3*HX_SHOTS, HX_BYTES=4*HX_WORDS+8 };
static size_t amBaseSave(unsigned char *out){size_t base=abSave03(out);unsigned i;unsigned char *p;if(!base||(!hxHell.enabled&&!hxMarine.enabled))return base;if(!out)return base+HX_BYTES;
    p=out+base;
    abPut(&p,4);abPut(&p,(uint32_t)base);abPut(&p,hxHell.enabled);abPut(&p,hxHell.chance);abPut(&p,hxHell.health);abPut(&p,hxHell.fury);abPut(&p,hxHell.radius);abPut(&p,hxHell.speed);
    abPut(&p,hxMarine.enabled);abPut(&p,hxMarine.chance);abPut(&p,hxMarine.limit);abPut(&p,hxMarine.health);abPut(&p,hxMarine.rain);
    abPut(&p,hxRng);abPut(&p,hx.eligible);abPut(&p,hx.decision);abPut(&p,hx.remaining);abPut(&p,hx.spent);abPut(&p,hx.scan);abPut(&p,hx.dirty);abPut(&p,(uint32_t)hx.maxHealth);
    abPut(&p,abActorIndex(hx.actor));abPut(&p,abActorIndex(hx.corpse));abPut(&p,abActorIndex(hx.portal));abPut(&p,(uint32_t)hx.x);abPut(&p,(uint32_t)hx.y);abPut(&p,(uint32_t)hx.z);
    abPut(&p,hxRain);abPut(&p,hxRainTics);abPut(&p,hxMarineDecision);abPut(&p,hxMarineUsed);abPut(&p,hxMarineScan);abPut(&p,hxFuryScan);abPut(&p,blClockMillis);abPut(&p,blClockMode);abPut(&p,blNight);abPut(&p,hx.originValid);abPut(&p,(uint32_t)hx.originX);abPut(&p,(uint32_t)hx.originY);abPut(&p,(uint32_t)hx.originZ);
    for(i=0;i<HX_MARINES;++i){abPut(&p,abActorIndex(hxMarines[i].actor));abPut(&p,hxMarines[i].burst);abPut(&p,hxMarines[i].next);abPut(&p,hxMarines[i].cooldown);}
    for(i=0;i<HX_FURY_LIMIT;++i){abPut(&p,abActorIndex(hxFury[i].actor));abPut(&p,hxFury[i].remaining);}
    for(i=0;i<HX_SHOTS;++i){abPut(&p,abActorIndex(hxShots[i].actor));abPut(&p,abActorIndex(hxShots[i].source));abPut(&p,hxShots[i].profile);}
    abPut(&p,(uint32_t)(base+HX_BYTES));memcpy(p,"AB04",4);return base+HX_BYTES;
}
static size_t amBaseLoad(const unsigned char *data,size_t length){const unsigned char *p;uint32_t w[HX_HEADER],total,base;unsigned i,j,n=0;hx_marine_t marines[HX_MARINES]={0};hx_fury_t fury[HX_FURY_LIMIT]={0};hx_shot_t shots[HX_SHOTS]={0};mobj_t *actor,*corpse,*portal;
    if(!data||length<8||memcmp(data+length-4,"AB04",4)){size_t old=abLoad03(data,length);hxHell.enabled=hxMarine.enabled=0;return old;}
    P_AbyssalReset();if(length<HX_BYTES+AB02_BYTES)return 0;p=data+length-8;total=abGet(&p);if(total>length||(total!=AB02_BYTES+HX_BYTES&&total!=AB03_BYTES+HX_BYTES))return 0;
    base=total-HX_BYTES;if(abLoad03(data,length-HX_BYTES)!=base||!abLoadedValid||!abPolicy.enabled)goto bad;
    p=data+length-HX_BYTES;for(i=0;i<HX_HEADER;++i)w[i]=abGet(&p);
    if(w[0]!=4||w[1]!=base||w[2]>1||w[3]>1000||w[4]<100||w[4]>600||w[5]>1||w[6]<128||w[6]>640||w[7]<100||w[7]>175||w[8]>1||w[9]>100||!w[10]||w[10]>2||w[11]<60||w[11]>400||w[12]<5||w[12]>60||(!w[2]&&!w[8])||!w[13]||w[14]>1||w[15]>2||w[16]>HX_PORTAL_TICS||w[17]>1||w[18]>=TICRATE||w[19]>1||w[20]>INT32_MAX||w[27]>100||w[28]>3*TICRATE||w[29]>2||w[30]>w[10]||w[31]>=TICRATE||w[32]>17||w[33]>=86400000u||w[34]>1||w[35]>1||w[36]>1)goto bad;
    actor=abActorAt(w[21]);corpse=abActorAt(w[22]);portal=abActorAt(w[23]);
    if((w[21]&&(!actor||actor->type!=MT_UNDEAD||!w[20]||!w[17]||P_AbyssalId(actor)))||(w[22]&&(!corpse||corpse->type!=MT_UNDEAD||corpse==actor))||(w[23]&&(!portal||portal->type!=MT_TFOG||!w[16]))||(w[16]&&(!w[36]||w[17]||w[15]!=1||actor))||(!w[2]&&(w[14]||w[15]||w[16]||w[17]||w[21]||w[22]||w[23])))goto bad;
    for(i=0;i<HX_MARINES;++i){unsigned a=abGet(&p);marines[i].actor=abActorAt(a);marines[i].burst=abGet(&p);marines[i].next=abGet(&p);marines[i].cooldown=abGet(&p);
        if((a&&(!marines[i].actor||marines[i].actor->type!=MT_SHOTGUY||P_AbyssalId(marines[i].actor)||!(marines[i].actor->flags&MF_COUNTKILL)))||marines[i].burst>2||marines[i].next>HX_LEGACY_BURST_GAP||marines[i].cooldown>HX_LEGACY_RECOVERY||(!a&&(marines[i].burst||marines[i].next||marines[i].cooldown))||(marines[i].burst&&!marines[i].next)||(!marines[i].burst&&marines[i].next))goto bad;
        /* Accept old AB04 timers, then normalize them to the faster cadence. */
        if(marines[i].next>HX_BURST_GAP)marines[i].next=HX_BURST_GAP;
        if(marines[i].cooldown>HX_RECOVERY)marines[i].cooldown=HX_RECOVERY;
        for(j=0;j<i;++j)if(a&&marines[j].actor==marines[i].actor)goto bad;n+=!!a;}
    if(n>w[30]||(!w[8]&&w[30]))goto bad;
    for(i=0;i<HX_FURY_LIMIT;++i){unsigned a=abGet(&p);fury[i].actor=abActorAt(a);fury[i].remaining=abGet(&p);if((a&&(!abLive(fury[i].actor)||!fury[i].remaining||!w[2]||!w[5]||fury[i].actor==actor))||(!a&&fury[i].remaining)||fury[i].remaining>HX_FURY_TICS)goto bad;for(j=0;j<i;++j)if(a&&fury[j].actor==fury[i].actor)goto bad;}
    for(i=0;i<HX_SHOTS;++i){unsigned a=abGet(&p),s=abGet(&p);shots[i].actor=abActorAt(a);shots[i].source=abActorAt(s);shots[i].profile=abGet(&p);
        if((!a&&(s||shots[i].profile))||(a&&(!shots[i].actor||(shots[i].profile!=8&&shots[i].profile!=9)||shots[i].actor->type!=(shots[i].profile==8?MT_FATSHOT:MT_ARACHPLAZ)))||(s&&(!shots[i].source||shots[i].actor->target!=shots[i].source)))goto bad;
        if(s){int valid=shots[i].profile==8?shots[i].source==actor:0;for(j=0;j<HX_MARINES;++j)if(shots[i].profile==9&&shots[i].source==marines[j].actor)valid=1;if(!valid)goto bad;}for(j=0;j<i;++j)if(a&&shots[j].actor==shots[i].actor)goto bad;}
    hxHell=(hx_hell_config_t){w[2],w[3],w[4],w[5],w[6],w[7]};hxMarine=(hx_marine_config_t){w[8],w[9],w[10],w[11],w[12]};hxRng=w[13];hx.eligible=w[14];hx.decision=w[15];hx.remaining=w[16];hx.spent=w[17];hx.scan=w[18];hx.dirty=w[19];hx.maxHealth=(int)w[20];hx.actor=actor;hx.corpse=corpse;hx.portal=portal;hx.x=(int32_t)w[24];hx.y=(int32_t)w[25];hx.z=(int32_t)w[26];hxRain=w[27];hxRainTics=w[28];hxMarineDecision=w[29];hxMarineUsed=w[30];hxMarineScan=w[31];hxFuryScan=w[32];blClockMillis=w[33];blClockMode=w[34];blRestoreClock=blClockMode==1;blNight=w[35];hx.originValid=w[36];hx.originX=(int32_t)w[37];hx.originY=(int32_t)w[38];hx.originZ=(int32_t)w[39];
    memcpy(hxMarines,marines,sizeof marines);memcpy(hxFury,fury,sizeof fury);memcpy(hxShots,shots,sizeof shots);return total;
bad: hxHell.enabled=hxMarine.enabled=0;return total;
}
