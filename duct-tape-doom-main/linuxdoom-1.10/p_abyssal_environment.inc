/* Original HELLFORGE environmental encounter and support policy. All map
 * queries happen at simulation boundaries; no external script is executed. */
#include "p_patrol.h"
#include <limits.h>
int (*P_AbyssalDarkSite)(int32_t,int32_t,int32_t,int)=NULL;
enum { LD_SITE_CAP=256, LD_SITE_TYPES=3, LD_QUERY_CAP=256, LD_HASTE_CAP=512 };
typedef struct { int line,side; } ld_site_t;
static ld_site_t ldSites[LD_SITE_TYPES][LD_SITE_CAP];
static unsigned ldSiteCount[LD_SITE_TYPES],ldSiteCursor[LD_SITE_TYPES],ldSitesReady;
static int ldWallTex[5],ldWaterFlat[4],ldSlimeFlat[15];
static mobj_t *ldWizardTargets[4];
typedef struct {mobj_t *actor; int until;} ld_haste_t;
static ld_haste_t ldHaste[LD_HASTE_CAP];
static unsigned ldHasteCount;
static int ldHasteOrder(const void *a,const void *b){uintptr_t x=(uintptr_t)((const ld_haste_t*)a)->actor,y=(uintptr_t)((const ld_haste_t*)b)->actor;return x<y?-1:x>y?1:0;}
static int ldHasteIndex(const mobj_t *a){unsigned lo=0,hi=ldHasteCount;uintptr_t key=(uintptr_t)a;while(lo<hi){unsigned mid=lo+(hi-lo)/2;uintptr_t x=(uintptr_t)ldHaste[mid].actor;if(x<key)lo=mid+1;else hi=mid;}return lo<ldHasteCount&&ldHaste[lo].actor==a?(int)lo:-1;}

static mobj_t *ldQueryActors[LD_QUERY_CAP];
static unsigned ldQueryCount;
static const int ldSiteIds[]={ABYSSAL_BLOT,ABYSSAL_FLESHWIZARD,ABYSSAL_SLIMEWORM};
static int ldEnvironmental(int id){return id==ABYSSAL_BLOT||id==ABYSSAL_FLESHWIZARD||id==ABYSSAL_SLIMEWORM;}
static void ldEnvReset(void){
    memset(ldSiteCount,0,sizeof ldSiteCount);memset(ldSiteCursor,0,sizeof ldSiteCursor);ldSitesReady=0;
    memset(ldWizardTargets,0,sizeof ldWizardTargets);memset(ldHaste,0,sizeof ldHaste);ldHasteCount=ldQueryCount=0;
}
static void ldEnvForget(mobj_t *a){unsigned i;
    for(i=0;i<4;++i)if(ldWizardTargets[i]==a)ldWizardTargets[i]=NULL;
    for(i=0;i<ldHasteCount;++i)if(ldHaste[i].actor==a){memmove(&ldHaste[i],&ldHaste[i+1],(--ldHasteCount-i)*sizeof ldHaste[0]);break;}
}
static int ldDark(const mobj_t *a){return ghPresent(a)&&P_AbyssalDarkSite&&P_AbyssalDarkSite(a->x,a->y,a->floorz,blNight)>0;}
static int ldDecorCorpse(const mobj_t *a){
    return ghPresent(a)&&!a->player&&a->info&&a->spawnpoint.type==a->info->doomednum&&
        (a->type==MT_MISC61||a->type==MT_MISC62||a->type==MT_MISC63||a->type==MT_MISC64||a->type==MT_MISC66||a->type==MT_MISC67||a->type==MT_MISC68||a->type==MT_MISC69);
}
static int ldRatBody(const mobj_t *a){return ldDecorCorpse(a)||(ghPresent(a)&&!a->player&&!P_AbyssalId(a)&&a->health<=0&&(a->flags&MF_CORPSE)&&!(a->flags&MF_NOBLOOD));}
static int ldRatRoll(const mobj_t *a){
    /* Stable roll for a corpse, not a repeated proximity roll. A map-placed
       anchor uses its spawnpoint, so physical corpse motion cannot reroll it. */
    uint32_t h=(uint32_t)(gameepisode*131u+gamemap*977u)^(uint32_t)a->type*UINT32_C(0x9e3779b9);
    h^=(uint32_t)(a->spawnpoint.type?a->spawnpoint.x:a->x)*UINT32_C(0x85ebca6b);
    h^=(uint32_t)(a->spawnpoint.type?a->spawnpoint.y:a->y)*UINT32_C(0xc2b2ae35);
    h^=h>>16;h*=UINT32_C(0x7feb352d);h^=h>>15;h*=UINT32_C(0x846ca68b);h^=h>>16;
    return h%100<ldChance[ldSlot(ABYSSAL_SMALLRAT)];
}
static void ldEnvCorpse(mobj_t *a){if(ldAllowed(ABYSSAL_SMALLRAT)&&ldRatBody(a)&&ldDark(a))ldQueue(ABYSSAL_SMALLRAT,a,NULL);}
static boolean ldCollect(mobj_t *a){if(ldQueryCount>=LD_QUERY_CAP)return false;ldQueryActors[ldQueryCount++]=a;return true;}
static unsigned ldLocal(const mobj_t *a,int range){
    int x,y,xl,xh,yl,yh;int64_t reach=(int64_t)range*FRACUNIT;
    ldQueryCount=0;if(!a||!blocklinks||bmapwidth<=0||bmapheight<=0||(int64_t)bmapwidth*bmapheight>INT_MAX)return 0;
    xl=(int)(((int64_t)a->x-bmaporgx-reach)>>MAPBLOCKSHIFT);xh=(int)(((int64_t)a->x-bmaporgx+reach)>>MAPBLOCKSHIFT);
    yl=(int)(((int64_t)a->y-bmaporgy-reach)>>MAPBLOCKSHIFT);yh=(int)(((int64_t)a->y-bmaporgy+reach)>>MAPBLOCKSHIFT);
    if(xl<0)xl=0;if(yl<0)yl=0;if(xh>=bmapwidth)xh=bmapwidth-1;if(yh>=bmapheight)yh=bmapheight-1;
    for(y=yl;y<=yh&&ldQueryCount<LD_QUERY_CAP;++y)for(x=xl;x<=xh&&ldQueryCount<LD_QUERY_CAP;++x)P_BlockThingsIterator(x,y,ldCollect);
    return ldQueryCount;
}
static int64_t ldDistance2(const mobj_t *a,const mobj_t *b){int64_t dx=((int64_t)a->x-b->x)/FRACUNIT,dy=((int64_t)a->y-b->y)/FRACUNIT;return dx*dx+dy*dy;}
static int ldMonster(const mobj_t *a){return abLive(a)&&!a->player&&a->info&&((a->info->flags&MF_COUNTKILL)||P_AbyssalId(a))&&!(a->flags&(MF_ARENA|MF_ARENAOLD|MF_MISSILE));}
static mobj_t *ldLiving(int id){unsigned i;for(i=0;i<LD_RECORDS;++i)if(ldRecords[i].id==(unsigned)id&&ldRecords[i].status==LD_ACTIVE&&abLive(ldRecords[i].actor)&&!ldRecords[i].delay)return ldRecords[i].actor;return NULL;}
static int ldBuffTarget(const mobj_t *a,const mobj_t *caster){return a!=caster&&ldMonster(a)&&ldId(a)!=ABYSSAL_SMALLRAT&&ldId(a)!=ABYSSAL_SLIMEWORM;}
/* The immediate range test also covers dense maps beyond the grace cache.
 * Grace applies for two seconds after the last half-second refresh, and is
 * invalidated immediately when its single source is dead/removed. */
int P_AbyssalSupportSpeed(const mobj_t *a){mobj_t *blot=ldLiving(ABYSSAL_BLOT);int i;
    if(!blot||!ldBuffTarget(a,blot))return 1;if(ldNear(a,blot,384))return 2;
    i=ldHasteIndex(a);return i>=0&&leveltime<ldHaste[i].until?2:1;
}
int P_AbyssalSupportDamage(const mobj_t *a,int damage){mobj_t *wizard=ldLiving(ABYSSAL_FLESHWIZARD);unsigned i;
    if(!wizard||!ldBuffTarget(a,wizard)||damage<=0||damage>INT_MAX/2)return damage;
    for(i=0;i<4;++i)if(ldWizardTargets[i]==a)return damage*2;return damage;
}
static void ldRefreshSupport(void){mobj_t *blot=ldLiving(ABYSSAL_BLOT),*wizard=ldLiving(ABYSSAL_FLESHWIZARD);unsigned i,j,n;
    for(i=0,j=0;i<ldHasteCount;++i)if(blot&&leveltime<ldHaste[i].until)ldHaste[j++]=ldHaste[i];ldHasteCount=j;
    if(blot){n=ldLocal(blot,384);for(i=0;i<n;++i){mobj_t *a=ldQueryActors[i];int freeSlot=-1;
        if(!ldBuffTarget(a,blot)||!ldNear(a,blot,384))continue;
        for(j=0;j<ldHasteCount;++j)if(ldHaste[j].actor==a){freeSlot=(int)j;break;}
        if(freeSlot<0&&ldHasteCount<LD_HASTE_CAP)freeSlot=(int)ldHasteCount++;
        if(freeSlot>=0){ldHaste[freeSlot].actor=a;ldHaste[freeSlot].until=leveltime+2*TICRATE;}}qsort(ldHaste,ldHasteCount,sizeof ldHaste[0],ldHasteOrder);}
    memset(ldWizardTargets,0,sizeof ldWizardTargets);
    if(wizard){int64_t d[4]={INT64_MAX,INT64_MAX,INT64_MAX,INT64_MAX};n=ldLocal(wizard,512);
        for(i=0;i<n;++i){mobj_t *a=ldQueryActors[i];int64_t dist;if(!ldBuffTarget(a,wizard))continue;dist=ldDistance2(a,wizard);
            if(dist>512LL*512)continue;for(j=0;j<4;++j)if(dist<d[j]){unsigned k;for(k=3;k>j;--k){d[k]=d[k-1];ldWizardTargets[k]=ldWizardTargets[k-1];}d[j]=dist;ldWizardTargets[j]=a;break;}}}
}
static int ldInTable(int value,const int *table,unsigned n){unsigned i;for(i=0;i<n;++i)if(table[i]>=0&&value==table[i])return 1;return 0;}
static void ldLookupSites(void){
    static const char *const walls[]={"BODY_1","BODY_2","W102_2","WALL50_1","WALL50_2"};
    static const char *const water[]={"FWATER1","FWATER2","FWATER3","FWATER4"};
    static const char *const slime[]={"NUKAGE1","NUKAGE2","NUKAGE3","SLIME01","SLIME02","SLIME03","SLIME04","SLIME05","SLIME06","SLIME07","SLIME08","MUD","MUD1","MUD2","MUD3"};
    unsigned i;for(i=0;i<5;++i)ldWallTex[i]=R_CheckTextureNumForName((char*)walls[i]);
    for(i=0;i<4;++i)ldWaterFlat[i]=R_CheckFlatNumForName((char*)water[i]);
    for(i=0;i<15;++i)ldSlimeFlat[i]=R_CheckFlatNumForName((char*)slime[i]);
}
static sector_t *ldSideSector(const line_t *line,int side){return side?line->backsector:line->frontsector;}
static int ldSiteMatch(const line_t *line,int side,unsigned kind){
    sector_t *sec=ldSideSector(line,side),*other=ldSideSector(line,1-side);const side_t *s;
    if(!sec||line->sidenum[side]<0||line->sidenum[side]>=numsides)return 0;
    s=&sides[line->sidenum[side]];
    if(kind==1)return ldInTable(sec->floorpic,ldWaterFlat,4);
    if(kind==2)return ldInTable(sec->floorpic,ldSlimeFlat,15);
    /* Only actual wall faces, not a passable masked middle texture. */
    if(!other||(line->flags&ML_BLOCKING)||(int64_t)other->ceilingheight-other->floorheight<=0)
        return s->midtexture>0&&ldInTable(s->midtexture,ldWallTex,5);
    return (s->bottomtexture>0&&(int64_t)other->floorheight-sec->floorheight>=32*FRACUNIT&&ldInTable(s->bottomtexture,ldWallTex,5))||
           (s->toptexture>0&&(int64_t)sec->ceilingheight-other->ceilingheight>=32*FRACUNIT&&ldInTable(s->toptexture,ldWallTex,5));
}
static void ldBuildSites(void){int i,j;unsigned k;ldSitesReady=1;ldLookupSites();
    for(i=0;i<numlines;++i)for(j=0;j<2;++j)for(k=0;k<LD_SITE_TYPES;++k)
        if(ldSiteCount[k]<LD_SITE_CAP&&ldAllowed(ldSiteIds[k])&&ldSiteMatch(&lines[i],j,k))ldSites[k][ldSiteCount[k]++]=(ld_site_t){i,j};
}
static int ldSitePoint(ld_site_t site,unsigned kind,fixed_t *x,fixed_t *y,fixed_t *z,angle_t *angle){
    static const int offset[]={24,40,56};line_t *line;sector_t *sec;unsigned j;double dx,dy,len,mx,my,sign;
    if(site.line<0||site.line>=numlines)return 0;line=&lines[site.line];sec=ldSideSector(line,site.side);
    if(!ldSiteMatch(line,site.side,kind)||!line->v1||!line->v2)return 0;
    dx=(double)line->v2->x-line->v1->x;dy=(double)line->v2->y-line->v1->y;len=hypot(dx,dy);if(len<FRACUNIT)return 0;
    mx=((double)line->v1->x+line->v2->x)*.5;my=((double)line->v1->y+line->v2->y)*.5;sign=site.side?-1.:1.;
    for(j=0;j<sizeof offset/sizeof offset[0];++j){double nx=mx+sign*dy/len*offset[j]*FRACUNIT,ny=my-sign*dx/len*offset[j]*FRACUNIT;subsector_t *sub;
        if(nx<INT32_MIN||nx>INT32_MAX||ny<INT32_MIN||ny>INT32_MAX)continue;*x=(fixed_t)nx;*y=(fixed_t)ny;
        sub=R_PointInSubsector(*x,*y);if(!sub||sub->sector!=sec||!ldProbe(ldSiteIds[kind],*x,*y,NULL,z))continue;
        if(kind!=2&&(!P_AbyssalDarkSite||P_AbyssalDarkSite(*x,*y,*z,blNight)<=0))continue;
        *angle=R_PointToAngle2(0,0,(fixed_t)(sign*dy/len*FRACUNIT),(fixed_t)(-sign*dx/len*FRACUNIT));return 1;}
    return 0;
}
static void ldEnvironmentalSpawn(void){unsigned k,j,i;fixed_t x,y,z;angle_t angle;
    if(!ldSitesReady)ldBuildSites();
    for(k=0;k<LD_SITE_TYPES;++k){int id=ldSiteIds[k];unsigned n=ldSiteCount[k];
        if(!n||!ldAllowed(id)||ldCount(id,0)||(k==1&&!blNight))continue;
        for(j=0;j<8&&j<n;++j){ld_site_t site=ldSites[k][ldSiteCursor[k]++%n];ld_record_t *r=NULL;
            if(!ldSitePoint(site,k,&x,&y,&z,&angle))continue;
            for(i=0;i<LD_RECORDS;++i)if(!ldRecords[i].id){r=&ldRecords[i];break;}if(!r)break;
            /* One map roll only, persisted as a spent record even on failure. */
            *r=(ld_record_t){(unsigned)id,LD_SPENT,0,NULL,NULL,NULL};
            if(ldRoll()%100<ldChance[ldSlot(id)]){mobj_t *a=ldSpawnAt(r,x,y,z);if(a){a->angle=angle;r->delay=TICRATE;}}
            break;}}
}
int P_AbyssalModuleEmergence(const mobj_t *a){ld_record_t *r=ldFind(a);return r&&r->status==LD_ACTIVE&&abLive(a)&&ldEnvironmental(r->id)&&!r->killer?(int)r->delay:0;}
static int ldFood(const mobj_t *body){return ghPresent(body)&&!P_AbyssalId(body)&&!ldReserved(body)&&!ldLegacyReserved(body)&&P_WeakpointFoodEligible((mobj_t*)body,1);}
static mobj_t *ldNearestFood(mobj_t *a,int range,int rat){unsigned i,n=ldLocal(a,range);mobj_t *best=NULL;int64_t near=(int64_t)range*range+1;
    for(i=0;i<n;++i){mobj_t *b=ldQueryActors[i];int64_t dist;if(b==a||!(rat?ldRatBody(b)&&!ldReserved(b)&&!ldLegacyReserved(b):ldFood(b)))continue;
        dist=ldDistance2(a,b);if(dist>=near||!P_CheckSight(a,b))continue;best=b;near=dist;}
    return best;
}
static void ldWormTarget(mobj_t *a){unsigned i,n=ldLocal(a,512);mobj_t *best=NULL;int64_t near=512LL*512+1;
    for(i=0;i<n;++i){mobj_t *b=ldQueryActors[i];int64_t d;if(b==a||(!ldMonster(b)&&!(abLive(b)&&b->player))||ldId(b)==ABYSSAL_SLIMEWORM||P_Unseen(b))continue;
        d=ldDistance2(a,b);if(d>=near||(b!=a->target&&!P_SmartAIVisualRange(a,b))||!P_CheckSight(a,b))continue;best=b;near=d;}
    if(best){a->target=best;a->threshold=BASETHRESHOLD;}
}
/* Corpse movement uses the no-special patrol collision path. No teleports,
 * no actor removal inside a blockmap iterator, and resurrection wins. */
static void ldWormFeed(ld_record_t *r){mobj_t *a=r->actor,*body=r->killer;double dx,dy,len;fixed_t nx,ny;
    if(!ldFood(body)||!ldNear(a,body,192)||!P_CheckSight(a,body)){r->killer=NULL;r->delay=0;return;}
    if(!P_WeakpointFoodPath||!P_WeakpointFoodPath(a,body)){r->killer=NULL;r->delay=0;return;}
    if(ldNear(a,body,96)&&!ldNear(a,body,32)){
        dx=(double)a->x-body->x;dy=(double)a->y-body->y;len=hypot(dx,dy);
        if(len>0){double step=fmin(2.*FRACUNIT,body->radius*.5);nx=body->x+(fixed_t)(dx/len*step);ny=body->y+(fixed_t)(dy/len*step);
            if(P_TryPatrolMove(body,nx,ny)){body->z=body->floorz;body->momx=body->momy=body->momz=0;}}}
    if(ldNear(a,body,32)&&llabs((int64_t)a->floorz-body->floorz)<=8*FRACUNIT){
        if(++r->delay>=2*TICRATE){int max=P_AbyssalDefinition(r->id)->health;r->killer=NULL;r->delay=0;P_RemoveMobj(body);a->health=a->health>max-25?max:a->health+25;}}
    else r->delay=0;
}
/* Delay doubles as a feeding timer for worm and rat; only the first second
 * after an environmental spawn is emergence (killer is NULL during it). */
static void ldEnvTick(void){unsigned i,n;int pulse=leveltime%(TICRATE/2)==0;
    if(leveltime%TICRATE==0&&(ldAllowed(ABYSSAL_BLOT)||ldAllowed(ABYSSAL_FLESHWIZARD)||ldAllowed(ABYSSAL_SLIMEWORM)))ldEnvironmentalSpawn();
    if(leveltime%TICRATE==0&&ldAllowed(ABYSSAL_SMALLRAT)&&ldCount(ABYSSAL_SMALLRAT,0)<4){mobj_t *p=ldPlayer();
        n=ldLocal(p,512);for(i=0;i<n;++i){mobj_t *body=ldQueryActors[i];if(ldRatBody(body)&&ldNear(p,body,512)&&ldDark(body))ldQueue(ABYSSAL_SMALLRAT,body,NULL);}}
    for(i=0;i<LD_RECORDS;++i){ld_record_t *r=&ldRecords[i];mobj_t *a=r->actor;if(r->status!=LD_ACTIVE||!abLive(a))continue;
        if(ldEnvironmental(r->id)&&r->delay&&!r->killer){--r->delay;continue;}
        if(r->id==ABYSSAL_SLIMEWORM){if(pulse)ldWormTarget(a);
            if(!r->killer&&leveltime%TICRATE==0)r->killer=ldNearestFood(a,192,0);
            if(r->killer)ldWormFeed(r);}
        if(r->id==ABYSSAL_SMALLRAT){
            if(r->anchor&&ldRatBody(r->anchor)&&ldNear(a,r->anchor,32)&&!r->delay&&!r->killer)r->killer=r->anchor;
            if(!r->killer&&leveltime%TICRATE==0)r->killer=ldNearestFood(a,192,1);
            if(r->killer&&(!ldRatBody(r->killer)||!ldNear(a,r->killer,192)||!P_CheckSight(a,r->killer))){r->killer=NULL;r->delay=0;}
            if(r->killer&&ldNear(a,r->killer,24)){if(++r->delay>=2*TICRATE){r->delay=0;}}
            else r->delay=0;
        }}
    if(pulse)ldRefreshSupport();
}
int P_AbyssalModuleChase(mobj_t *a){ld_record_t *r=ldFind(a);if(!r||!abLive(a))return 0;
    if(ldEnvironmental(r->id)&&r->delay&&!r->killer){a->momx=a->momy=0;return 1;}
    if(r->id!=ABYSSAL_SMALLRAT)return 0;
    /* Defensive bite if already threatened; otherwise native collision-aware
       retreat, approach the corpse, or idle without player acquisition. */
    if(abLive(a->target)&&(!ldNear(a,a->target,192)||!P_CheckSight(a,a->target)))a->target=NULL;
    if(abLive(a->target)){if(P_CheckMeleeRange(a)){P_SetMobjState(a,(statenum_t)a->info->meleestate);return 1;}
        if(P_WeakpointFoodRetreat)P_WeakpointFoodRetreat(a,a->target);return 1;}
    if(r->killer&&ldRatBody(r->killer)&&!ldNear(a,r->killer,24)&&P_WeakpointFoodMove){a->target=r->killer;P_WeakpointFoodMove(a);a->target=NULL;}
    else if(r->killer&&ldRatBody(r->killer))a->angle=R_PointToAngle2(a->x,a->y,r->killer->x,r->killer->y);
    return 1;
}
static int ldEnvAttack(mobj_t *a,int id){switch(id){
    case ABYSSAL_BLOT:if(P_CheckMeleeRange(a)){S_StartSound(a,sfx_claw);P_DamageMobj(a->target,a,a,20);}return 1;
    case ABYSSAL_FLESHWIZARD:amFire(a,MT_BRUISERSHOT,0);return 1;
    case ABYSSAL_SLIMEWORM:if(P_CheckMeleeRange(a)){S_StartSound(a,sfx_claw);P_DamageMobjAcid(a->target,a,P_AbyssalSupportDamage(a,15));}else {amFire(a,MT_TROOPSHOT,-5);amFire(a,MT_TROOPSHOT,0);amFire(a,MT_TROOPSHOT,5);}return 1;
    case ABYSSAL_SMALLRAT:if(P_CheckMeleeRange(a)){S_StartSound(a,sfx_claw);P_DamageMobj(a->target,a,a,1);}return 1;
    default:return 0;}}
int P_AbyssalModuleAcidHit(mobj_t *shot,mobj_t *victim,int damage){unsigned i;
    if(!shot||shot->type!=MT_TROOPSHOT||!victim)return 0;for(i=0;i<AM_SHOTS;++i)if(amShots[i].actor==shot&&amShots[i].id==ABYSSAL_SLIMEWORM){
        P_DamageMobjAcid(victim,shot->target,P_AbyssalSupportDamage(shot->target,damage));return 1;}return 0;}
static int ldEnvFrame(const mobj_t *a,int id,int s,int *frame){
    int run=(s>=S_TROO_RUN1&&s<=S_TROO_RUN8)?(s-S_TROO_RUN1)/2:0;
    int attack=s>=S_TROO_ATK1&&s<=S_TROO_ATK3?s-S_TROO_ATK1:-1;
    int pain=s>=S_TROO_PAIN&&s<=S_TROO_PAIN2,death=s>=S_TROO_DIE1&&s<=S_TROO_DIE5?s-S_TROO_DIE1:4;
    switch(id){
        case ABYSSAL_BLOT:/* Use the nonempty full silhouette; the six transparent eye rotations are not used. */
            *frame=a->health>0?22:2+death;return 1;
        case ABYSSAL_FLESHWIZARD:*frame=a->health<=0?6+(death*6/4):pain?5:attack>=0?2+attack:1+run%2;return 1;
        case ABYSSAL_SLIMEWORM:*frame=a->health<=0?8+death*5/4:pain?7:attack>=0?4+attack:run;return 1;
        case ABYSSAL_SMALLRAT:if(a->health<=0)*frame=s==S_SARG_DIE6?6:s>=S_SARG_DIE3?5:4;else if(s>=S_SARG_ATK1&&s<=S_SARG_ATK3)*frame=1;else if(s>=S_SARG_RUN1&&s<=S_SARG_RUN8)*frame=(s-S_SARG_RUN1)%6/2;else *frame=0;return 1;
        default:return 0;}}
static const char *ldEnvSound(const mobj_t *a,int id,int sound){
    static const char *const roles[][5]={{NULL,NULL,NULL,"abyssal/blot/death","abyssal/blot/attack"},
        {"abyssal/fleshwizard/sight","abyssal/fleshwizard/active","abyssal/fleshwizard/pain","abyssal/fleshwizard/death",NULL},
        {"abyssal/slimeworm/sight",NULL,"abyssal/slimeworm/pain","abyssal/slimeworm/death","abyssal/slimeworm/attack"},
        {"abyssal/smallrat/sight",NULL,"abyssal/smallrat/pain","abyssal/smallrat/death","abyssal/smallrat/attack"}};
    int slot=id==ABYSSAL_BLOT?0:id==ABYSSAL_FLESHWIZARD?1:id==ABYSSAL_SLIMEWORM?2:id==ABYSSAL_SMALLRAT?3:-1;
    if(slot<0||!a||!a->info||!sound)return NULL;
    if(sound==a->info->seesound)return roles[slot][0];if(sound==a->info->activesound)return roles[slot][1];if(sound==a->info->painsound)return roles[slot][2];if(sound==a->info->deathsound)return roles[slot][3];if(sound==sfx_claw||sound==a->info->attacksound)return roles[slot][4];return NULL;
}
