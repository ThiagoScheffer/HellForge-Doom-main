#include "p_wcf_energy.h"
/* Ghoul: independent map-scoped Legendary encounter, sharing the AB01 services.
 * Native simulation only; all presentation consumers are read-only. */
enum { GH_WAKE=88, GH_RITUAL=63, GH_PORTAL=49, GH_RAISES=12,
       GH_SUMMONS=3, GH_SEARCH=18, GH_VISITS=128, GH_PITCH=96,
       GH_PITCH_LIFE=90*TICRATE, GH_CAST_RAISE=1, GH_CAST_SUMMON=2 };
typedef struct { unsigned enabled,chance,health,abilities,raiseDelay,summonDelay; } gh_config_t;
typedef struct { mobj_t *decoration,*actor,*portal,*fire,*selected[3],*raised[GH_RAISES],*summoned[GH_SUMMONS];
    unsigned decided,awakened,wake,cast,remaining,raiseCooldown,summonCooldown,rituals,summons,raiseCount,search,wantsCast;
    int maxHealth,castHealth; fixed_t portalX,portalY,portalZ,lastX,lastY; unsigned trailDistance,trailValid;
} gh_state_t;
typedef struct { fixed_t x,y,z; unsigned angle,age; } gh_pitch_t;
static gh_config_t ghRequested={0,10,400,56,12*TICRATE,25*TICRATE},ghPolicy;
static gh_state_t gh;
static gh_pitch_t ghPitch[GH_PITCH];
static unsigned ghPitchNext;
static uint32_t ghRandom;
static int ghEnabled(void){return abEnabled()&&ghPolicy.enabled;}
static uint32_t ghRoll(void){uint32_t x=ghRandom;x^=x<<13;x^=x>>17;x^=x<<5;return ghRandom=x?x:1;}
static int ghPresent(const mobj_t *a){return a&&a->thinker.function.acp1==(actionf_p1)P_MobjThinker;}
static int ghDecoration(const mobj_t *a){return ghPresent(a)&&(a->type==MT_MISC73||a->type==MT_MISC78||a->type==MT_MISC74||a->type==MT_MISC70);}
static int ghId(const mobj_t *a){return abPolicy.enabled&&a&&gh.actor==a?ABYSSAL_GHOUL:0;}
static int ghAbilities(const mobj_t *a){return ghId(a)?(int)ghPolicy.abilities:0;}
int P_AbyssalSummoned(const mobj_t *a){unsigned i;if(!abPolicy.enabled||!a)return 0;for(i=0;i<GH_SUMMONS;++i)if(gh.summoned[i]==a)return 1;return 0;}
int P_AbyssalMaxHealth(const mobj_t *a){if(ghId(a))return gh.maxHealth;if(abFind(a))return abyssalDefs[0].health;if(blId(a))return abyssalDefs[2].health;if(hxId(a))return hxMaxHealth(a);if(amId(a))return amMaxHealth(a);return a&&a->info?a->info->spawnhealth:0;}
int P_AbyssalVisualProfile(const mobj_t *a){if(!a||!abPolicy.enabled)return 0;if(ghId(a)||gh.fire==a)return 2;if(gh.portal==a)return 3;if(hxProfile(a))return hxProfile(a);return abFind(a)?1:blId(a)?4:P_AbyssalBloodProjectile(a)?5:0;}
void P_AbyssalGhoulFire(mobj_t *a,mobj_t *fire){if(ghId(a)&&fire&&fire->type==MT_FIRE)gh.fire=fire;}
void P_AbyssalGhoulConfigure(int enabled,int chanceTenths,int healthPercent,int abilities,int raiseSeconds,int summonSeconds){
    ghRequested.enabled=!!enabled;ghRequested.chance=abClamp(chanceTenths,1000);
    ghRequested.health=abClamp(healthPercent,600);if(ghRequested.health<100)ghRequested.health=100;
    ghRequested.abilities=(unsigned)abilities&56u;
    ghRequested.raiseDelay=abClamp(raiseSeconds,30)*TICRATE;if(ghRequested.raiseDelay<6*TICRATE)ghRequested.raiseDelay=6*TICRATE;
    ghRequested.summonDelay=abClamp(summonSeconds,60)*TICRATE;if(ghRequested.summonDelay<15*TICRATE)ghRequested.summonDelay=15*TICRATE;
}
static void ghReset(void){memset(&gh,0,sizeof gh);memset(ghPitch,0,sizeof ghPitch);ghPitchNext=0;ghPolicy=ghRequested;ghPolicy.enabled=ghPolicy.enabled&&abPolicy.enabled;ghRandom=abRandom^0x53d7a93bu;if(!ghRandom)ghRandom=1;}
void P_AbyssalMapReady(void){thinker_t *t;unsigned n=0;hxMapReady();amMapReady();if(!ghEnabled()||gh.decided)return;gh.decided=1;
    if(!ghPolicy.chance||ghRoll()%1000u>=ghPolicy.chance)return;
    for(t=thinkercap.next;t!=&thinkercap;t=t->next)if(t->function.acp1==(actionf_p1)P_MobjThinker&&ghDecoration((mobj_t*)t)){
        ++n;if(ghRoll()%n==0)gh.decoration=(mobj_t*)t;
    }
}
static int ghHealState(const mobj_t *a){return a&&(a->state==&states[S_VILE_HEAL1]||a->state==&states[S_VILE_HEAL2]||a->state==&states[S_VILE_HEAL3]);}
static int ghRunState(const mobj_t *a){int i;for(i=S_VILE_RUN1;i<=S_VILE_RUN12;++i)if(a->state==&states[i])return 1;return 0;}
static int ghHolding(const mobj_t *a){return ghId(a)&&gh.cast&&abLive(a)&&ghHealState(a)&&a->health>=gh.castHealth;}
static void ghClearCast(void){gh.cast=gh.remaining=0;gh.castHealth=0;memset(gh.selected,0,sizeof gh.selected);}
static void ghCancelCast(void){mobj_t *a=gh.actor,*portal=gh.portal;unsigned kind=gh.cast;ghClearCast();
    if(kind==GH_CAST_SUMMON){gh.portal=NULL;if(ghPresent(portal))P_RemoveMobj(portal);gh.summonCooldown=ghPolicy.summonDelay;}
    else if(kind==GH_CAST_RAISE)gh.raiseCooldown=ghPolicy.raiseDelay;
    if(abLive(a)&&ghHealState(a))P_SetMobjState(a,S_VILE_RUN1);
}
static void ghForget(mobj_t *a){unsigned i;if(gh.decoration==a){gh.decoration=NULL;gh.wake=0;}if(gh.actor==a){gh.actor=NULL;ghClearCast();gh.trailValid=0;}
    if(gh.portal==a)gh.portal=NULL;if(gh.fire==a)gh.fire=NULL;
    if(gh.actor&&gh.actor->target==a){gh.actor->target=NULL;gh.actor->threshold=0;}
    for(i=0;i<3;++i)if(gh.selected[i]==a)gh.selected[i]=NULL;
    for(i=0;i<GH_RAISES;++i)if(gh.raised[i]==a)gh.raised[i]=NULL;
    for(i=0;i<GH_SUMMONS;++i)if(gh.summoned[i]==a)gh.summoned[i]=NULL;
}
static void ghDied(mobj_t *a){if(gh.actor==a){ghClearCast();gh.trailValid=0;}if(gh.decoration==a){gh.decoration=NULL;gh.wake=0;}}
static int ghVisuals(void){return ghEnabled()&&(gh.wake||abLive(gh.actor)||ghPresent(gh.portal)||ghPresent(gh.fire));}
static void ghVisit(abyssal_visual_visit_t visit,void *data){unsigned i;if(!ghVisuals())return;
    if(gh.wake&&ghDecoration(gh.decoration))visit(gh.decoration,AB_VIS_GHOUL_WAKE,gh.wake,data);
    if(abLive(gh.actor)){visit(gh.actor,AB_VIS_GHOUL,gh.remaining,data);if(gh.cast==GH_CAST_RAISE)for(i=0;i<3;++i)if(ghPresent(gh.selected[i]))visit(gh.selected[i],AB_VIS_RITUAL,gh.remaining,data);}
    if(ghPresent(gh.portal))visit(gh.portal,AB_VIS_PORTAL,gh.remaining,data);
    if(ghPresent(gh.fire))visit(gh.fire,AB_VIS_CRIMSON_FIRE,0,data);
}
static int ghDistance(const mobj_t *a,const mobj_t *b,unsigned range){int64_t dx=((int64_t)a->x-b->x)/FRACUNIT,dy=((int64_t)a->y-b->y)/FRACUNIT;return dx*dx+dy*dy<=(int64_t)range*range;}
int P_AbyssalCanRaise(const mobj_t *a){return ghPresent(a)&&a->health<=0&&(a->flags&MF_CORPSE)&&a->tics==-1&&(a->flags&MF_COUNTKILL)&&!(a->flags&(MF_ARENA|MF_ARENAOLD))&&a->info&&a->info->raisestate>S_NULL&&a->info->raisestate<NUMSTATES&&!P_AbyssalId(a)&&!P_AbyssalSummoned(a)&&!P_HazardAcidCorpse(a)&&!P_WcfEnergyDissolving(a);}
/* Called by ordinary Arch-vile after its original proximity/clearance test, or by
 * Ghoul after full-height revalidation. Keep the original restoration lifecycle. */
int P_AbyssalRaiseCorpse(mobj_t *a){mobjinfo_t *info=a->info;int raised;
    S_StartSound(a,sfx_slop);raised=P_SetMobjState(a,info->raisestate);
    if(!raised)return 0;
    a->height*=4;a->flags=info->flags;P_WeakpointForget(a);P_HellfireForget(a);P_WcfArcForgetBody(a);a->health=info->spawnhealth;ED_OriginalRevived(a);a->target=NULL;
    if(R_GoreForget)R_GoreForget(a,GORE_ACTOR_RENEWED);return 1;
}
static int ghAlreadyRaised(const mobj_t *a){unsigned i;for(i=0;i<gh.raiseCount;++i)if(gh.raised[i]==a)return 1;return 0;}
static int ghRaiseCandidate(mobj_t *a,mobj_t *b){return P_AbyssalCanRaise(b)&&!ghAlreadyRaised(b)&&ghDistance(a,b,384)&&P_CheckSight(a,b);}
static int ghCorpseFits(mobj_t *b){fixed_t oldHeight=b->height;int oldFlags=b->flags,ok;
    if(oldHeight<=0||oldHeight>INT32_MAX/4||b->info->height<=0)return 0;
    b->height=oldHeight*4;b->flags=(b->info->flags&~(MF_PICKUP|MF_SKULLFLY|MF_MISSILE|MF_NOCLIP));
    ok=P_CheckPosition(b,b->x,b->y)&&(int64_t)tmceilingz-tmfloorz>=b->height&&b->z>=tmfloorz&&(int64_t)b->z+b->height<=tmceilingz;
    b->height=oldHeight;b->flags=oldFlags;return ok;
}
int P_AbyssalRaiseCorpseIfClear(mobj_t *actor) {
    return P_AbyssalCanRaise(actor)&&ghCorpseFits(actor)&&P_AbyssalRaiseCorpse(actor);
}
static unsigned ghFindCorpses(mobj_t *a){unsigned count=0,visited=0;int ring,x,y;int bx=(int)(((int64_t)a->x-bmaporgx)>>MAPBLOCKSHIFT),by=(int)(((int64_t)a->y-bmaporgy)>>MAPBLOCKSHIFT);
    memset(gh.selected,0,sizeof gh.selected);
    for(ring=0;ring<=3&&visited<GH_VISITS&&count<3;++ring)for(y=by-ring;y<=by+ring&&visited<GH_VISITS&&count<3;++y)for(x=bx-ring;x<=bx+ring&&visited<GH_VISITS&&count<3;++x){mobj_t *b;if(x<0||y<0||x>=bmapwidth||y>=bmapheight||(abs(x-bx)!=ring&&abs(y-by)!=ring))continue;
        for(b=blocklinks[(size_t)y*bmapwidth+x];b&&visited<GH_VISITS&&count<3;b=b->bnext){++visited;if(ghRaiseCandidate(a,b)&&ghCorpseFits(b))gh.selected[count++]=b;}}
    return count;
}
/* Fixed prospective actor, not linked into the map or saved; no damaging/pickup
 * flags. Native position and sight tests include SOLID support and blockers. */
static mobj_t ghProbe;
static int ghProbeAt(mobjtype_t type,fixed_t x,fixed_t y,mobj_t *source,mobj_t *viewer,fixed_t *z){const mobjinfo_t *info=&mobjinfo[type];
    if((info->flags&(MF_SOLID|MF_SHOOTABLE))!=(MF_SOLID|MF_SHOOTABLE)||(info->flags&(MF_NOCLIP|MF_NOSECTOR|MF_NOBLOCKMAP|MF_FLOAT|MF_NOGRAVITY|MF_MISSILE|MF_SKULLFLY))||info->height<=0||info->radius<=0||info->spawnhealth<=0||info->spawnstate<=S_NULL||info->spawnstate>=NUMSTATES||info->seestate<=S_NULL||info->seestate>=NUMSTATES)return 0;
    if((int64_t)x+info->radius>INT32_MAX||(int64_t)x-info->radius<INT32_MIN||(int64_t)y+info->radius>INT32_MAX||(int64_t)y-info->radius<INT32_MIN)return 0;
    memset(&ghProbe,0,sizeof ghProbe);ghProbe.type=type;ghProbe.info=&mobjinfo[type];ghProbe.x=x;ghProbe.y=y;ghProbe.height=info->height;ghProbe.radius=info->radius;ghProbe.flags=info->flags&~(MF_PICKUP|MF_COUNTKILL);ghProbe.subsector=R_PointInSubsector(x,y);if(!ghProbe.subsector||!ghProbe.subsector->sector)return 0;
    ghProbe.z=ghProbe.floorz=ghProbe.subsector->sector->floorheight;ghProbe.ceilingz=ghProbe.subsector->sector->ceilingheight;
    if(!P_CheckPosition(&ghProbe,x,y)||(int64_t)tmceilingz-tmfloorz<info->height)return 0;
    ghProbe.z=ghProbe.floorz=tmfloorz;ghProbe.ceilingz=tmceilingz;
    if(source&&(!P_CheckSight(source,&ghProbe)||llabs((int64_t)ghProbe.z-source->floorz)>64*FRACUNIT))return 0;
    if(viewer&&!P_CheckSight(viewer,&ghProbe))return 0;
    *z=ghProbe.z;return 1;
}
static int ghChoosePosition(mobjtype_t type,mobj_t *source,mobj_t *viewer,fixed_t *x,fixed_t *y,fixed_t *z){static const int directions[8][2]={{1,0},{-1,0},{0,1},{0,-1},{1,1},{-1,1},{-1,-1},{1,-1}};unsigned i;
    int64_t step=(int64_t)source->radius+mobjinfo[type].radius+12*FRACUNIT;if(step<64*FRACUNIT)step=64*FRACUNIT;if(step>160*FRACUNIT)return 0;
    for(i=0;i<8;++i){int64_t xx=(int64_t)source->x+step*directions[i][0],yy=(int64_t)source->y+step*directions[i][1];if(xx<INT32_MIN||xx>INT32_MAX||yy<INT32_MIN||yy>INT32_MAX)continue;
        if(ghProbeAt(type,(fixed_t)xx,(fixed_t)yy,source,viewer,z)){*x=(fixed_t)xx;*y=(fixed_t)yy;return 1;}}
    return 0;
}
static mobj_t *ghSpawnAt(mobjtype_t type,fixed_t x,fixed_t y,fixed_t z,mobj_t *source,mobj_t *viewer){mobj_t *a;fixed_t floor;
    if(!ghProbeAt(type,x,y,source,viewer,&floor)||llabs((int64_t)floor-z)>24*FRACUNIT)return NULL;
    a=P_SpawnMobj(x,y,floor,type);a->flags&=~(MF_PICKUP|MF_SKULLFLY|MF_MISSILE);
    if(!P_TryMove(a,x,y)||a->z<a->floorz||(int64_t)a->z+a->height>a->ceilingz){P_RemoveMobj(a);return NULL;}a->reactiontime=0;return a;
}
static void ghBeginCast(unsigned kind){mobj_t *a=gh.actor;gh.cast=kind;gh.remaining=kind==GH_CAST_RAISE?GH_RITUAL:GH_PORTAL;gh.castHealth=a->health;
    P_FluidRemove(a);a->momx=a->momy=0;P_SetMobjState(a,S_VILE_HEAL1);S_StartSound(a,sfx_vilatk);
}
int P_AbyssalGhoulChase(mobj_t *a){if(!ghEnabled()||!ghId(a))return 0;if(ghHolding(a))return 1;gh.wantsCast=1;return 0;}
static unsigned ghLiveSummons(void){unsigned i,n=0;for(i=0;i<GH_SUMMONS;++i)if(abLive(gh.summoned[i]))++n;return n;}
static void ghFinishCast(void){mobj_t *a=gh.actor;unsigned i,n=0,kind=gh.cast;
    if(kind==GH_CAST_RAISE){for(i=0;i<3&&gh.raiseCount<GH_RAISES;++i){mobj_t *b=gh.selected[i];if(ghRaiseCandidate(a,b)&&P_AbyssalRaiseCorpseIfClear(b)){gh.raised[gh.raiseCount++]=b;++n;}}
        if(n)++gh.rituals;gh.raiseCooldown=ghPolicy.raiseDelay;
    }else if(kind==GH_CAST_SUMMON){mobj_t *b=NULL;if(gh.summons<GH_SUMMONS&&ghLiveSummons()<2)b=ghSpawnAt(MT_BRUISER,gh.portalX,gh.portalY,gh.portalZ,a,NULL);
        if(b){gh.summoned[gh.summons++]=b;b->target=abLive(a->target)?a->target:NULL;b->angle=a->angle;if(b->target)P_SetMobjState(b,(statenum_t)b->info->seestate);S_StartSound(b,sfx_telept);}gh.summonCooldown=ghPolicy.summonDelay;
    }
    ghClearCast();if(abLive(a)&&ghHealState(a))P_SetMobjState(a,S_VILE_RUN1);
}
static void ghTrailTick(mobj_t *a){unsigned i;for(i=0;i<GH_PITCH;++i)if(ghPitch[i].age&&ghPitch[i].age<=GH_PITCH_LIFE)++ghPitch[i].age;
    if(!abLive(a)||!(ghPolicy.abilities&ABYSSAL_PITCH_TRAIL)||a->z!=a->floorz){gh.trailValid=0;gh.trailDistance=0;return;}
    if(gh.trailValid){int64_t dx=llabs((int64_t)a->x-gh.lastX),dy=llabs((int64_t)a->y-gh.lastY);int64_t d=dx+dy-(dx<dy?dx:dy)/2;
        if(d>96*FRACUNIT)gh.trailDistance=0;else {gh.trailDistance+=(unsigned)d;if(gh.trailDistance>=28*FRACUNIT){gh_pitch_t *p=&ghPitch[ghPitchNext++%GH_PITCH];*p=(gh_pitch_t){a->x,a->y,a->floorz,a->angle,1};gh.trailDistance%=28*FRACUNIT;}}}
    gh.lastX=a->x;gh.lastY=a->y;gh.trailValid=1;
}
void P_AbyssalVisitPitch(abyssal_pitch_visit_t visit,void *data){unsigned i;if(!ghEnabled()||!visit)return;for(i=0;i<GH_PITCH;++i){const gh_pitch_t *p=&ghPitch[i];if(p->age&&p->age<=GH_PITCH_LIFE)visit(p->x,p->y,p->z,(int)p->age-1,p->angle,data);}}
static void ghTick(void){mobj_t *a=gh.actor;if(!ghEnabled())return;
    if(a||ghPitchNext)ghTrailTick(a);
    if(!gh.awakened&&ghDecoration(gh.decoration)){
        mobj_t *c=gh.decoration,*player=players[consoleplayer].mo;fixed_t x,y,z;
        if(!gh.wake){if(abLive(player)&&ghDistance(player,c,192)&&P_CheckSight(player,c))gh.wake=GH_WAKE;return;}
        if(!--gh.wake){gh.awakened=1;if(abLive(player)&&ghChoosePosition(MT_VILE,c,player,&x,&y,&z)){
            a=ghSpawnAt(MT_VILE,x,y,z,c,player);if(a){int64_t h=(int64_t)a->info->spawnhealth*ghPolicy.health/100;gh.actor=a;gh.maxHealth=(int)(h>INT32_MAX?INT32_MAX:h);a->health=gh.maxHealth;a->target=player;a->angle=c->angle;gh.raiseCooldown=2*TICRATE;gh.summonCooldown=4*TICRATE;P_SetMobjState(a,(statenum_t)a->info->seestate);}}}return;
    }
    if(!abLive(a)){if(ghPresent(gh.portal)){mobj_t *p=gh.portal;gh.portal=NULL;P_RemoveMobj(p);}return;}
    if(gh.raiseCooldown)--gh.raiseCooldown;if(gh.summonCooldown)--gh.summonCooldown;
    if(gh.cast){if(!ghHolding(a)||(gh.cast==GH_CAST_SUMMON&&!ghPresent(gh.portal))){ghCancelCast();return;}
        a->momx=a->momy=0;P_FluidRemove(a);
        if(!--gh.remaining){ghFinishCast();return;}
        if(gh.remaining%10==0)P_SetMobjState(a,(statenum_t)(S_VILE_HEAL1+(gh.remaining/10)%3));return;
    }
    if(gh.search){--gh.search;return;}if(!gh.wantsCast||!ghRunState(a)||!abLive(a->target))return;
    gh.search=GH_SEARCH;gh.wantsCast=0;
    if((ghPolicy.abilities&ABYSSAL_MASS_RESURRECTION)&&!gh.raiseCooldown&&gh.rituals<4&&gh.raiseCount<GH_RAISES&&ghFindCorpses(a)){ghBeginCast(GH_CAST_RAISE);return;}
    if((ghPolicy.abilities&ABYSSAL_PORTAL_SUMMONING)&&!gh.summonCooldown&&gh.summons<GH_SUMMONS&&ghLiveSummons()<2&&!ghPresent(gh.portal)&&P_CheckSight(a,a->target)&&ghChoosePosition(MT_BRUISER,a,NULL,&gh.portalX,&gh.portalY,&gh.portalZ)){
        gh.portal=P_SpawnMobj(gh.portalX,gh.portalY,gh.portalZ,MT_TFOG);S_StartSound(gh.portal,sfx_telept);ghBeginCast(GH_CAST_SUMMON);}
}

/* AB02 wraps the intact AB01 block, then a fixed-width little-endian Ghoul
 * payload. Old AB01 saves load with Ghoul disabled for that saved map. */
enum { GH_WORDS=47, GH_BYTES=GH_WORDS*4+8, AB02_BYTES=AB_BYTES+GH_BYTES };
static size_t abSave02(unsigned char *out){unsigned i;unsigned char *p;uint32_t words[GH_WORDS]={0};if(!abPolicy.enabled)return 0;if(!out)return AB02_BYTES;
    abSaveLegacy(out);p=out+AB_BYTES;
    words[0]=2;words[1]=ghPolicy.enabled;words[2]=ghPolicy.chance;words[3]=ghPolicy.health;words[4]=ghPolicy.abilities;words[5]=ghPolicy.raiseDelay;words[6]=ghPolicy.summonDelay;words[7]=ghRandom;
    words[8]=abActorIndex(gh.decoration);words[9]=abActorIndex(gh.actor);words[10]=abActorIndex(gh.portal);words[11]=abActorIndex(gh.fire);
    words[12]=gh.decided;words[13]=gh.awakened;words[14]=gh.wake;words[15]=gh.cast;words[16]=gh.remaining;words[17]=gh.raiseCooldown;words[18]=gh.summonCooldown;words[19]=gh.rituals;words[20]=gh.summons;words[21]=gh.raiseCount;words[22]=gh.maxHealth;words[23]=gh.castHealth;words[24]=gh.portalX;words[25]=gh.portalY;words[26]=gh.portalZ;
    for(i=0;i<3;++i)words[27+i]=abActorIndex(gh.selected[i]);for(i=0;i<GH_RAISES;++i)words[30+i]=abActorIndex(gh.raised[i]);
    /* Three stable summon slots, including dead actors until removal. */
    words[42]=abActorIndex(gh.summoned[0]);words[43]=abActorIndex(gh.summoned[1]);words[44]=abActorIndex(gh.summoned[2]);words[45]=gh.search;words[46]=gh.wantsCast;
    for(i=0;i<GH_WORDS;++i)abPut(&p,words[i]);abPut(&p,AB02_BYTES);memcpy(p,"AB02",4);return AB02_BYTES;
}
static size_t abLoad02(const unsigned char *data,size_t length){const unsigned char *p;uint32_t w[GH_WORDS];unsigned i,j;gh_state_t next={0};gh_config_t cfg;
    if(!data||length<8||memcmp(data+length-4,"AB02",4)){size_t n=abLoadLegacy(data,length);ghPolicy.enabled=0;gh.decided=1;return n;}
    P_AbyssalReset();p=data+length-8;if(abGet(&p)!=AB02_BYTES||length<AB02_BYTES)return 0;
    if(abLoadLegacy(data,length-GH_BYTES)!=AB_BYTES||!abLoadedValid||!abPolicy.enabled){ghPolicy.enabled=0;return AB02_BYTES;}
    p=data+length-GH_BYTES;for(i=0;i<GH_WORDS;++i)w[i]=abGet(&p);
    cfg=(gh_config_t){w[1],w[2],w[3],w[4],w[5],w[6]};
    if(w[0]!=2||cfg.enabled>1||cfg.chance>1000||cfg.health<100||cfg.health>600||(cfg.abilities&~56u)||cfg.raiseDelay<6*TICRATE||cfg.raiseDelay>30*TICRATE||cfg.summonDelay<15*TICRATE||cfg.summonDelay>60*TICRATE||!w[7]||w[12]>1||w[13]>1||w[14]>GH_WAKE||w[15]>2||w[16]>(w[15]==GH_CAST_SUMMON?GH_PORTAL:GH_RITUAL)||w[17]>cfg.raiseDelay||w[18]>cfg.summonDelay||w[19]>4||w[20]>GH_SUMMONS||w[21]>GH_RAISES||w[22]>INT32_MAX||w[23]>INT32_MAX||w[45]>GH_SEARCH||w[46]>1)goto bad;
    next.decoration=abActorAt(w[8]);next.actor=abActorAt(w[9]);next.portal=abActorAt(w[10]);next.fire=abActorAt(w[11]);
    if((w[8]&&!ghDecoration(next.decoration))||(w[9]&&(!next.actor||next.actor->type!=MT_VILE))||(w[10]&&(!next.portal||next.portal->type!=MT_TFOG))||(w[11]&&(!next.fire||next.fire->type!=MT_FIRE)))goto bad;
    next.decided=w[12];next.awakened=w[13];next.wake=w[14];next.cast=w[15];next.remaining=w[16];next.raiseCooldown=w[17];next.summonCooldown=w[18];next.rituals=w[19];next.summons=w[20];next.raiseCount=w[21];next.maxHealth=(int)w[22];next.castHealth=(int)w[23];next.portalX=(int32_t)w[24];next.portalY=(int32_t)w[25];next.portalZ=(int32_t)w[26];next.search=w[45];next.wantsCast=w[46];
    if((next.actor&&(!next.awakened||!next.maxHealth))||(next.wake&&(!next.decoration||next.awakened))||((next.actor||next.decoration||next.awakened||next.wake)&&!next.decided)||(!cfg.enabled&&(next.actor||next.decoration||next.portal||next.fire||next.cast||next.summons||next.raiseCount))||(!next.cast&&(next.remaining||next.castHealth))||(next.cast&&(!abLive(next.actor)||!next.remaining||!next.castHealth||!ghHealState(next.actor)))||(next.cast==GH_CAST_SUMMON&&!next.portal))goto bad;
    for(i=0;i<3;++i){next.selected[i]=abActorAt(w[27+i]);if(w[27+i]&&(!next.selected[i]||next.cast!=GH_CAST_RAISE||next.selected[i]==next.actor||P_AbyssalId(next.selected[i])))goto bad;for(j=0;j<i;++j)if(next.selected[i]&&next.selected[i]==next.selected[j])goto bad;}
    for(i=0;i<GH_RAISES;++i){next.raised[i]=abActorAt(w[30+i]);if(w[30+i]&&(!next.raised[i]||i>=next.raiseCount||next.raised[i]==next.actor))goto bad;for(j=0;j<i;++j)if(next.raised[i]&&next.raised[i]==next.raised[j])goto bad;}
    for(i=0;i<GH_SUMMONS;++i){next.summoned[i]=abActorAt(w[42+i]);if(w[42+i]&&(!next.summoned[i]||next.summoned[i]->type!=MT_BRUISER||i>=next.summons))goto bad;for(j=0;j<i;++j)if(next.summoned[i]&&next.summoned[i]==next.summoned[j])goto bad;}
    for(i=0;i<GH_SUMMONS;++i)if(next.summoned[i]) {
        for(j=0;j<3;++j)if(next.selected[j]==next.summoned[i])goto bad;
        for(j=0;j<GH_RAISES;++j)if(next.raised[j]==next.summoned[i])goto bad;
    }
    gh=next;ghPolicy=cfg;ghRandom=w[7];return AB02_BYTES;
bad:
    /* Keep successfully restored AB01 state; malformed Ghoul payload is discarded. */
    ghPolicy.enabled=0;gh.decided=1;return AB02_BYTES;
}
