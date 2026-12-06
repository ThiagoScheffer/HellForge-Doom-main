/* Optional single-player monster firing coordination. Included by p_enemy.c.
 * No geometry queries, thinker walks, allocations, actor/save layout changes,
 * or random calls. The predictor models actor interception, not world LOS. */
#define MFIRE_GROUPS 8192u
#define MFIRE_WAYS 4u
#define MFIRE_WINDOW 4u
#define MFIRE_SHOOTERS 2u
#define MFIRE_CELL_LIMIT 256u
#define MFIRE_ACTOR_LIMIT 1024u
#define MFIRE_TIC_CELLS 8192u
#define MFIRE_TIC_ACTORS 16384u
#define MFIRE_MAX_STEPS 1024

typedef struct {
    uint32_t key, window;
    uintptr_t admitted[MFIRE_SHOOTERS], previous[MFIRE_SHOOTERS];
    unsigned char valid, contended, previousContended;
} mfire_group_t;
typedef struct {
    uintptr_t actor, target;
    uint32_t until;
} mfire_retry_t;
static mfire_group_t mfireGroups[2][MFIRE_GROUPS];
static mfire_retry_t mfireRetries[MFIRE_GROUPS];
static unsigned mfireCells, mfireActors, mfireQueries, mfireRepositionAttempts;
static uint32_t mfireRepositionTic;
static uint32_t mfireBudgetTic;
static int impAvoidance;

void P_MonsterFireReset(void)
{
    memset(mfireGroups,0,sizeof mfireGroups);
    memset(mfireRetries,0,sizeof mfireRetries);
    mfireCells=mfireActors=mfireQueries=mfireRepositionAttempts=0;
    mfireBudgetTic=mfireRepositionTic=UINT32_MAX;
}
void P_SetImpFireballAvoidance(int enabled)
{
    enabled=!!enabled;
    if(enabled!=impAvoidance)P_MonsterFireReset();
    impAvoidance=enabled;
}
int P_ImpFireballAvoidanceEnabled(void)
{
    return impAvoidance&&!netgame&&!lan_session&&!deathmatch&&
        !demoplayback&&!demorecording&&!arcade_active;
}
static int mfireEligible(mobj_t *a)
{
    return P_ImpFireballAvoidanceEnabled()&&a&&a->info&&!a->player&&
        a->health>0&&!(a->flags&(MF_CORPSE|MF_MISSILE|MF_SKULLFLY))&&
        a->target&&a->target->player&&a->target->health>0&&
        (a->target->flags&MF_SHOOTABLE)&&!P_WeakpointFrenzied(a)&&
        !P_AbyssalFurious(a);
}
/* Only native ranged attacks and known projectile variants. Summoners,
 * melee, charges, Arch-vile direct fire and progression are not projectiles. */
static int mfireRanged(mobj_t *a)
{
    /* Only these stock hosts can have a different native ranged policy. */
    if(a->type==MT_SKULL||a->type==MT_TROOP||a->type==MT_HEAD||a->type==MT_BRUISER||a->type==MT_UNDEAD||a->type==MT_SHOTGUY)
    switch(P_AbyssalId(a)) {
        case ABYSSAL_BLOODY_LOST_SOUL: case ABYSSAL_HELL_REVENANT:
        case ABYSSAL_DEMON_MARINE: case ABYSSAL_ABADDON: case ABYSSAL_AZAZEL:
        case ABYSSAL_BLOOD_GHOST: case ABYSSAL_CARRIONNETTE:
        case ABYSSAL_FLESHWIZARD: case ABYSSAL_SLIMEWORM: return 1;
        case ABYSSAL_NONE: break;
        default: return 0;
    }
    switch(a->type) {
        case MT_POSSESSED: case MT_SHOTGUY: case MT_CHAINGUY: case MT_WOLFSS:
        case MT_TROOP: case MT_HEAD: case MT_BRUISER: case MT_KNIGHT:
        case MT_UNDEAD: case MT_FATSO: case MT_BABY: case MT_CYBORG:
        case MT_SPIDER: return 1;
        default: return 0;
    }
}
static unsigned mfireHash(uint32_t key)
{
    key^=key>>16; key*=UINT32_C(0x7feb352d); key^=key>>15;
    return key&(MFIRE_GROUPS-1u);
}
/* 256 MU XY cells, 128 MU Z bands. All coordinates fit in 8/8/9 bits.
 * Single-player target only; species deliberately not part of this key. */
static uint32_t mfireGroupKey(const mobj_t *a)
{
    uint32_t x=((uint32_t)a->x^UINT32_C(0x80000000))>>24;
    uint32_t y=((uint32_t)a->y^UINT32_C(0x80000000))>>24;
    uint32_t z=((uint32_t)a->z^UINT32_C(0x80000000))>>23;
    return x|(y<<8)|(z<<16);
}
/* A group admits at most two distinct attackers per four-tic window.
 * Separate start/launch tables avoid reservations counting twice. Repeated
 * actions of an admitted shooter preserve native bursts. A contended group
 * gives newcomers the first half of the next window; this is bounded bias,
 * not a strict fairness guarantee. Keys never dereference actor identities. */
static int mfireGroupBody(mobj_t *a,int launch,int commit)
{
    uint32_t now=(uint32_t)leveltime, window=now/MFIRE_WINDOW, key;
    unsigned base,i,j; uintptr_t id;
    mfire_group_t *g=NULL,*vacant=NULL;
    if(!mfireEligible(a)||!mfireRanged(a))return 1;
    key=mfireGroupKey(a); base=mfireHash(key); id=(uintptr_t)a;
    for(i=0;i<MFIRE_WAYS;++i) {
        mfire_group_t *e=&mfireGroups[!!launch][(base+i)&(MFIRE_GROUPS-1u)];
        if(e->valid&&e->key==key){g=e;break;}
        if(!vacant&&(!e->valid||(uint32_t)(window-e->window)>1u))vacant=e;
    }
    if(!g) {
        if(!vacant){HFPerf_Count(HFCount_MonsterFireGroupOverflow);return 1;}
        if(!commit)return 1;
        g=vacant; memset(g,0,sizeof *g);g->valid=1;g->key=key;g->window=window;
    }
    if(g->window!=window) {
        if((uint32_t)(window-g->window)==1u) {
            memcpy(g->previous,g->admitted,sizeof g->previous);
            g->previousContended=g->contended;
        } else {memset(g->previous,0,sizeof g->previous);g->previousContended=0;}
        memset(g->admitted,0,sizeof g->admitted);g->contended=0;g->window=window;
    }
    for(j=0;j<MFIRE_SHOOTERS;++j)if(g->admitted[j]==id){
        if(commit)HFPerf_Count(HFCount_MonsterFireReuse);return 1;
    }
    if(g->previousContended&&now%MFIRE_WINDOW<MFIRE_WINDOW/2u){
        for(j=0;j<MFIRE_SHOOTERS;++j)if(g->previous[j]==id)goto wait;
    }
    for(j=0;j<MFIRE_SHOOTERS;++j)if(!g->admitted[j]){
        if(commit)g->admitted[j]=id;return 1;
    }
wait:
    g->contended=1;
    HFPerf_Count(launch?HFCount_MonsterFireLaunchDeferred:HFCount_MonsterFireStartDeferred);
    return 0;
}
static int mfireGroup(mobj_t *a,int launch,int commit)
{
    if(!P_ImpFireballAvoidanceEnabled())return 1;
    uint64_t token=HFPerf_BeginDetail(HFPerf_MonsterFire);
    int permitted=mfireGroupBody(a,launch,commit);
    HFPerf_End(token);return permitted;
}
static mfire_retry_t *mfireRetry(mobj_t *a)
{
    uintptr_t id=(uintptr_t)a;
    return &mfireRetries[mfireHash((uint32_t)(id>>4))];
}
static void mfireRememberBlocked(mobj_t *a)
{
    mfire_retry_t *r=mfireRetry(a);
    r->actor=(uintptr_t)a;r->target=(uintptr_t)a->target;r->until=(uint32_t)leveltime+2u;
}
/* This is a two-tic retry delay, not a cached geometric verdict. Every
 * actual launch revalidates current actor geometry. */
static int mfireStartReady(mobj_t *a)
{
    mfire_retry_t *r;uint32_t left;
    if(!mfireEligible(a)||!mfireRanged(a))return 1;
    r=mfireRetry(a);left=r->until-(uint32_t)leveltime;
    if(r->actor==(uintptr_t)a&&r->target==(uintptr_t)a->target&&left&&left<=2u){
        HFPerf_Count(HFCount_MonsterFireRetry);return 0;
    }
    return mfireGroup(a,0,0);
}
int P_MonsterFireDischargeAllowed(mobj_t *a){return mfireGroup(a,1,1);}
/* Forget only the small actor retry record. Group identities expire in four
 * tics and are never dereferenced, even if an allocator reuses an address. */
void P_MonsterFireForget(mobj_t *a)
{
    if(impAvoidance&&a){mfire_retry_t *r=mfireRetry(a);if(r->actor==(uintptr_t)a)memset(r,0,sizeof *r);}
}

typedef struct {
    int64_t x,y,z,dx,dy,dz;
    int count,rank;
} mfire_line_t;
typedef struct {
    mobj_t *source,*target;
    mfire_line_t lines[3];
    int nlines, cutoff, earliest, blocked, incomplete;
    int rocket;
    int64_t radius,height,extent;
    unsigned cells,visited;
} mfire_query_t;
static mfire_query_t *mfireQuery;
static int64_t mfireMin(int64_t a,int64_t b){return a<b?a:b;}
static int64_t mfireMax(int64_t a,int64_t b){return a>b?a:b;}
static int mfireClip(double origin,double velocity,double lo,double hi,double *first,double *last)
{
    double a,b,t;
    if(!velocity)return origin>=lo&&origin<=hi;
    a=(lo-origin)/velocity;b=(hi-origin)/velocity;
    if(a>b){t=a;a=b;b=t;}
    if(a>*first)*first=a;if(b<*last)*last=b;
    return *first<=*last;
}
/* One family per native horizontal substep, plus the spawn half-step.
 * The native split is POSITIVE-axis only; /2 and >>1 are intentionally
 * different for negative odd components. Z advances after both XY checks. */
static void mfirePath(mfire_query_t *q,int64_t x,int64_t y,int64_t z,
    fixed_t mx,fixed_t my,fixed_t mz,fixed_t travelx,fixed_t travely,int steps,int tracer)
{
    int64_t tx=travelx,ty=travely;
    x+=mx>>1;y+=my>>1;z+=mz>>1;
    q->lines[0]=(mfire_line_t){x,y,z,0,0,0,1,0};q->nlines=1;
    if(tracer){x+=travelx;y+=travely;} /* A_SkelMissile's extra XY advance */
    if(tx>MAXMOVE/2||ty>MAXMOVE/2){
        int64_t hx=tx/2,hy=ty/2;
        tx=hx+(tx>>1);ty=hy+(ty>>1);
        q->lines[q->nlines++]=(mfire_line_t){x+hx,y+hy,z,tx,ty,mz,steps,1};
    }
    q->lines[q->nlines++]=(mfire_line_t){x+tx,y+ty,z,tx,ty,mz,steps,2};
}
static int mfireSample(const mfire_query_t *q,const mfire_line_t *l,const mobj_t *a,int n)
{
    int64_t x=l->x+l->dx*n,y=l->y+l->dy*n,z=l->z+l->dz*n;
    int64_t r=q->radius+a->radius;
    if(a->radius<=0||a->height<=0||x<INT_MIN||x>INT_MAX||y<INT_MIN||y>INT_MAX||z<INT_MIN||z>INT_MAX)return 0;
    if(x<=(int64_t)a->x-r||x>=(int64_t)a->x+r||y<=(int64_t)a->y-r||y>=(int64_t)a->y+r||
       z>(int64_t)a->z+a->height||z+q->height<a->z)return 0;
    /* Match the native blockmap search, including large-radius actors whose
     * origin is outside an individual movement sample's candidate blocks. */
    int64_t bx=((int64_t)a->x-bmaporgx)>>MAPBLOCKSHIFT,by=((int64_t)a->y-bmaporgy)>>MAPBLOCKSHIFT;
    return bx>=0&&bx<bmapwidth&&by>=0&&by<bmapheight&&bx>=((x-q->extent-bmaporgx)>>MAPBLOCKSHIFT)&&bx<=((x+q->extent-bmaporgx)>>MAPBLOCKSHIFT)&&
           by>=((y-q->extent-bmaporgy)>>MAPBLOCKSHIFT)&&by<=((y+q->extent-bmaporgy)>>MAPBLOCKSHIFT);
}
static int mfireFirst(const mfire_query_t *q,const mobj_t *a,int limit)
{
    int best=limit+1,i;
    if(a->radius<=0||a->height<=0||a->flags&MF_NOBLOCKMAP)return -1;
    for(i=0;i<q->nlines;++i){
        const mfire_line_t *l=&q->lines[i];double first=0,last=l->count-1;
        double r=(double)q->radius+a->radius;int n,end;
        if(l->rank>=best||l->rank>limit)continue;
        if(last>(limit-l->rank)/2)last=(limit-l->rank)/2;
        if(last>(best-1-l->rank)/2)last=(best-1-l->rank)/2;
        /* Clip to both actor AABB and native blockmap eligibility. */
        int64_t bx=((int64_t)a->x-bmaporgx)>>MAPBLOCKSHIFT,by=((int64_t)a->y-bmaporgy)>>MAPBLOCKSHIFT;
        int64_t blox=(int64_t)bmaporgx+bx*MAPBLOCKSIZE,bloy=(int64_t)bmaporgy+by*MAPBLOCKSIZE;
        if(!mfireClip(l->x,l->dx,(double)a->x-r,(double)a->x+r,&first,&last)||
           !mfireClip(l->y,l->dy,(double)a->y-r,(double)a->y+r,&first,&last)||
           !mfireClip(l->z,l->dz,(double)a->z-q->height,(double)a->z+a->height,&first,&last)||
           !mfireClip(l->x,l->dx,blox-q->extent,blox+MAPBLOCKSIZE-1+q->extent,&first,&last)||
           !mfireClip(l->y,l->dy,bloy-q->extent,bloy+MAPBLOCKSIZE-1+q->extent,&first,&last))continue;
        n=(int)ceil(first);end=(int)floor(last);
        /* At most one integer can be excluded by a strict entering edge. */
        for(int k=0;k<2&&n<=end;++k,++n)if(mfireSample(q,l,a,n)){
            int rank=l->rank+2*n;if(rank<best)best=rank;break;
        }
    }
    return best<=limit?best:-1;
}
static int mfireRocketUseful(const mfire_query_t *q,int rank)
{
    if(!q->rocket)return 0;
    for(int i=0;i<q->nlines;++i){const mfire_line_t *l=&q->lines[i];
        if(rank>=l->rank&&(rank-l->rank)%2==0&&(rank-l->rank)/2<l->count){
            int n=(rank-l->rank)/2;
            int64_t dx=llabs(l->x+l->dx*n-q->target->x),dy=llabs(l->y+l->dy*n-q->target->y);
            if(mfireMax(dx,dy)<=128LL*FRACUNIT+q->target->radius)return 1;
        }
    }
    return 0;
}
static int mfireSameSpecies(mobj_t *source,mobj_t *victim)
{
    return victim&&victim!=source&&victim->health>0&&!victim->player&&
        P_AbyssalModuleSpeciesMatch(source,victim,source->type==victim->type||
            (source->type==MT_KNIGHT&&victim->type==MT_BRUISER)||
            (source->type==MT_BRUISER&&victim->type==MT_KNIGHT))&&
        !P_WeakpointImpSpeciesRisk(source,victim);
}
/* Reuse the existing native aim result for hitscan. This intentionally
 * suppresses player-directed shots aimed at a living ally even though
 * hitscan damage is not subject to projectile species immunity. Never
 * suppress intentional infighting, fuzzy aim, or tactical suppression fire. */
static int mfireHitscanBlocked(mobj_t *a,mobj_t *aimed)
{
    if(!mfireEligible(a)||deh_species_infighting||a->target->flags&MF_SHADOW||
       (a->type==MT_SPIDER&&P_TacticsEnabled())||!mfireSameSpecies(a,aimed))return 0;
    HFPerf_Count(HFCount_MonsterFireBlockedHitscan);mfireRememberBlocked(a);return 1;
}
static boolean mfireCandidate(mobj_t *a)
{
    mfire_query_t *q=mfireQuery;int rank,same;
    if(q->visited>=MFIRE_ACTOR_LIMIT||mfireActors>=MFIRE_TIC_ACTORS){q->incomplete=1;return false;}
    ++q->visited;++mfireActors;
    if(a==q->source||a==q->target||!(a->flags&(MF_SOLID|MF_SHOOTABLE)))return true;
    rank=mfireFirst(q,a,q->earliest);if(rank<0)return true;
    same=mfireSameSpecies(q->source,a)&&!mfireRocketUseful(q,rank);
    if(rank<q->earliest){q->earliest=rank;q->blocked=same;}
    else if(!same)q->blocked=0; /* ambiguous tie: preserve infighting */
    return true;
}
/* Per-row union of the narrow, radius-expanded trajectory families. This
 * visits each block once, in flight direction, and clips to the earliest
 * known collision so distant rows/cells can be skipped without losing ties. */
static int mfireRow(const mfire_query_t *q,int by,int *lo,int *hi)
{
    int found=0;
    int64_t y0=(int64_t)bmaporgy+(int64_t)by*MAPBLOCKSIZE-q->extent;
    int64_t y1=y0+MAPBLOCKSIZE-1+2*q->extent;
    for(int i=0;i<q->nlines;++i){
        const mfire_line_t *l=&q->lines[i];double first=0,last=l->count-1;
        if(l->rank>q->earliest)continue;
        if(last>(q->earliest-l->rank)/2)last=(q->earliest-l->rank)/2;
        if(!mfireClip(l->y,l->dy,y0,y1,&first,&last))continue;
        double x0=l->x+l->dx*first,x1=l->x+l->dx*last;
        int64_t a=(int64_t)floor(fmin(x0,x1)-q->extent-bmaporgx)>>MAPBLOCKSHIFT;
        int64_t b=(int64_t)ceil(fmax(x0,x1)+q->extent-bmaporgx)>>MAPBLOCKSHIFT;
        if(a<0)a=0;if(b>=bmapwidth)b=bmapwidth-1;if(a>b)continue;
        if(!found||a<*lo)*lo=(int)a;if(!found||b>*hi)*hi=(int)b;found=1;
    }
    return found;
}
static int mfireScan(mfire_query_t *q)
{
    int64_t y0=INT64_MAX,y1=INT64_MIN;int by,step,end;
    for(int i=0;i<q->nlines;++i){const mfire_line_t *l=&q->lines[i];
        int64_t y=l->y+l->dy*(l->count-1);
        y0=mfireMin(y0,mfireMin(l->y,y));y1=mfireMax(y1,mfireMax(l->y,y));}
    y0=(y0-q->extent-bmaporgy)>>MAPBLOCKSHIFT;y1=(y1+q->extent-bmaporgy)>>MAPBLOCKSHIFT;
    if(y0<0)y0=0;if(y1>=bmapheight)y1=bmapheight-1;if(y0>y1)return 0;
    const mfire_line_t *last=&q->lines[q->nlines-1];
    step=last->dy<0?-1:1;by=step>0?(int)y0:(int)y1;end=step>0?(int)y1:(int)y0;
    mfireQuery=q;
    for(;;by+=step){int lo=0,hi=0;
        if(mfireRow(q,by,&lo,&hi)){
            int xs=last->dx<0?-1:1,bx=xs>0?lo:hi,xe=xs>0?hi:lo;
            for(;;bx+=xs){
                if(q->cells>=MFIRE_CELL_LIMIT||mfireCells>=MFIRE_TIC_CELLS){q->incomplete=1;break;}
                int previous=q->earliest;
                ++q->cells;++mfireCells;P_BlockThingsIterator(bx,by,mfireCandidate);
                if(q->incomplete||bx==xe)break;
                /* A closer hit may shrink the remaining corridor. */
                if(q->earliest!=previous){int a=0,b=0;if(!mfireRow(q,by,&a,&b)||(xs>0?bx>=b:bx<=a))break;xe=xs>0?b:a;}
            }
        }
        if(q->incomplete||by==end)break;
        /* Straight monotonic travel: once beyond the current collision's
         * expanded row, no later row can contain an earlier sample. */
        if(!mfireRow(q,by+step,&lo,&hi))break;
    }
    mfireQuery=NULL;
    HFPerf_CountMany(HFCount_MonsterFireCells,q->cells);
    HFPerf_CountMany(HFCount_MonsterFireCandidates,q->visited);
    if(q->incomplete)HFPerf_Count(HFCount_MonsterFireBudget);
    return !q->incomplete&&q->blocked&&q->earliest<q->cutoff;
}
/* Predict only current actor occupancy. World geometry, movement, homing,
 * special aim and unusual projectiles are not simulated here. */
static int mfireBlocked(mobj_t *a,int type,int zoffset,angle_t postYaw,int directed,angle_t yaw,fixed_t slope,fixed_t speedOverride)
{
    mfire_query_t q={0};mobjinfo_t *info;int steps,limit;fixed_t mx,my,mz,tx,ty,speed;angle_t an;
    int64_t dx,dy,dz,dist,originZ;
    if(!mfireEligible(a)||deh_species_infighting||!a->target||
       (a->target->flags&MF_SHADOW)||P_WeakpointAttackOffset(a)||
       !blocklinks||bmapwidth<=0||bmapheight<=0||mfireQuery)return 0;
    /* Tactics can substitute a locked/leading target inside the spawn core.
     * Do not predict against the wrong target or call mutating aim helpers. */
    if((P_TacticsEnabled()&&(a->type==MT_FATSO||a->type==MT_CYBORG))||
       (P_AggressiveEnabled()&&a->type==MT_FATSO))return 0;
    if(type<0||type>=NUMMOBJTYPES)return 0;
    info=&mobjinfo[type];speed=speedOverride?speedOverride:info->speed;
    if((info->flags&(MF_MISSILE|MF_NOGRAVITY))!=(MF_MISSILE|MF_NOGRAVITY)||
       (info->flags&(MF_NOCLIP|MF_FLOAT|MF_SKULLFLY))||speed<=0||speed>MAXMOVE||
       info->radius<=0||info->height<=0||info->radius>MAXRADIUS){
        HFPerf_Count(HFCount_MonsterFireUnsupported);return 0;
    }
    if(mfireBudgetTic!=(uint32_t)leveltime){mfireBudgetTic=(uint32_t)leveltime;mfireCells=mfireActors=mfireQueries=0;}
    if(mfireCells>=MFIRE_TIC_CELLS||mfireActors>=MFIRE_TIC_ACTORS||mfireQueries>=2048u){HFPerf_Count(HFCount_MonsterFireBudget);return 0;}
    ++mfireQueries;
    dx=(int64_t)a->target->x-a->x;dy=(int64_t)a->target->y-a->y;
    originZ=(int64_t)a->z+zoffset;dz=(int64_t)a->target->z-originZ;
    if(llabs(dx)+llabs(dy)>INT_MAX||dz<INT_MIN||dz>INT_MAX||originZ<INT_MIN||originZ>INT_MAX)return 0;
    dist=P_AproxDistance((fixed_t)dx,(fixed_t)dy);steps=(int)(dist/speed);if(steps<1)steps=1;
    if(steps>MFIRE_MAX_STEPS){HFPerf_Count(HFCount_MonsterFireBudget);return 0;}
    an=directed?yaw:R_PointToAngle2(a->x,a->y,a->target->x,a->target->y);
    mx=FixedMul(speed,finecosine[an>>ANGLETOFINESHIFT]);my=FixedMul(speed,finesine[an>>ANGLETOFINESHIFT]);
    mz=directed?FixedMul(info->speed,slope):(fixed_t)(dz/steps);
    tx=postYaw?FixedMul(info->speed,finecosine[(an+postYaw)>>ANGLETOFINESHIFT]):mx;
    ty=postYaw?FixedMul(info->speed,finesine[(an+postYaw)>>ANGLETOFINESHIFT]):my;
    if((!mx&&!my)||(!tx&&!ty)){HFPerf_Count(HFCount_MonsterFireUnsupported);return 0;}
    q.source=a;q.target=a->target;q.radius=info->radius;q.height=info->height;
    q.extent=(int64_t)MAXRADIUS+q.radius;q.rocket=type==MT_ROCKET;
    mfirePath(&q,a->x,a->y,originZ+32LL*FRACUNIT,mx,my,mz,tx,ty,steps+4,type==MT_TRACER);
    limit=2*(steps+4);q.cutoff=mfireFirst(&q,q.target,limit);
    /* Homing/spread may intentionally miss the target's present position.
     * Only consider near-launch interception in that case. */
    if(q.cutoff<0){if(!postYaw&&!directed&&type!=MT_TRACER)return 0;q.cutoff=7;}
    if(type==MT_TRACER||(a->type==MT_BRUISER&&P_AbyssalId(a)==ABYSSAL_AZAZEL))q.cutoff=q.cutoff<7?q.cutoff:7;
    if(q.cutoff<=0)return 0;
    q.earliest=q.cutoff;
    HFPerf_Count(HFCount_MonsterFireQueries);
    return mfireScan(&q);
}
static int mfireProfiledBlocked(mobj_t *a,int type,int zoffset,angle_t postYaw,int directed,angle_t yaw,fixed_t slope,fixed_t speedOverride)
{
    if(!P_ImpFireballAvoidanceEnabled())return 0;
    uint64_t token=HFPerf_Begin(HFPerf_MonsterFire);
    int blocked=mfireBlocked(a,type,zoffset,postYaw,directed,yaw,slope,speedOverride);
    HFPerf_End(token);return blocked;
}
/* Actual projectile call sites opt in explicitly; P_SpawnMissile retains its
 * non-null contract for map controllers and unrelated engine callers. */
int P_MonsterFireLaunchAllowed(mobj_t *a,int type,int zoffset,uint32_t postYaw,int directed,uint32_t yaw,int32_t slope,int32_t speedOverride)
{
    if(!P_ImpFireballAvoidanceEnabled())return 1;
    if(!mfireGroup(a,1,0))return 0;
    if(!mfireProfiledBlocked(a,type,zoffset,postYaw,directed,yaw,slope,speedOverride))return mfireGroup(a,1,1);
    HFPerf_Count(HFCount_MonsterFireBlockedLaunch);mfireRememberBlocked(a);return 0;
}
static int mfireStartBlocked(mobj_t *a)
{
    int type,z=0;
    if(!mfireEligible(a)||P_SwarmDefinitionsPatched())return 0;
    if((a->type==MT_TROOP||a->type==MT_HEAD||a->type==MT_BRUISER||a->type==MT_UNDEAD)&&P_AbyssalId(a))return 0;
    switch(a->type){
        case MT_TROOP:type=MT_TROOPSHOT;break;
        case MT_HEAD:type=MT_HEADSHOT;break;
        case MT_BRUISER:case MT_KNIGHT:type=MT_BRUISERSHOT;break;
        case MT_BABY:type=MT_ARACHPLAZ;break;
        case MT_CYBORG:if(p_wp_injuries)return 0;type=MT_ROCKET;break;
        case MT_UNDEAD:type=MT_TRACER;z=16*FRACUNIT;break;
        default:return 0; /* spread volleys checked per projectile at launch */
    }
    if(!mfireProfiledBlocked(a,type,z,0,0,0,0,0))return 0;
    HFPerf_Count(HFCount_MonsterFireBlockedStart);mfireRememberBlocked(a);return 1;
}
