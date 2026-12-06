/* Optional single-player AI policies. Included by p_enemy.c; no new states,
 * save fields, gameplay RNG, global LOS rules, or build registration. */
#define SMART_GROUP_CELL 1024
#define SMART_GROUP_SIDE (65536 / SMART_GROUP_CELL)
#define SMART_BUCKETS 8192u
#define SMART_WAYS 4u
#define SMART_NEAR 512
#define SMART_LEASE (10*TICRATE)
#define SMART_RETRY (2*TICRATE)

typedef struct { unsigned population, admitted; } smart_group_t;
typedef struct {
    const mobj_t *actor;
    uint32_t last, first;
    unsigned char checked;
} smart_sight_t;
typedef struct {
    const mobj_t *actor;
    uint32_t lastAttack, retryAt, retaliationAt;
    unsigned short group;
    unsigned char admitted, cooling, retaliating;
} smart_attack_t;
static smart_group_t smartGroups[SMART_GROUP_SIDE*SMART_GROUP_SIDE];
static smart_sight_t smartSight[SMART_BUCKETS];
static smart_attack_t smartAttacks[SMART_BUCKETS][SMART_WAYS];
static unsigned smartPopulation;
static int smartRange, smartAdaptive, smartLimiter;
static smart_ai_stats_t smartStats;

static int smartCompatible(void)
{
    return !arcade_active && !P_SwarmDefinitionsPatched() &&
        P_GameplayEffectsCompatible(netgame,lan_session,deathmatch,demoplayback,demorecording);
}
/* Adaptive scheduling and attack groups retain their original species
 * eligibility. The independent visual range policy below does not use it. */
static int smartAdaptiveSightType(int type)
{
    switch(type) {
    case MT_POSSESSED: case MT_SHOTGUY: case MT_CHAINGUY: case MT_WOLFSS:
    case MT_TROOP: case MT_SERGEANT: case MT_SHADOWS: case MT_HEAD:
    case MT_KNIGHT: case MT_UNDEAD: case MT_SKULL: return 1;
    default: return 0;
    }
}
static int smartGroupType(int type)
{
    switch(type) {
    case MT_POSSESSED: case MT_SHOTGUY: case MT_CHAINGUY: case MT_WOLFSS:
    case MT_TROOP: case MT_HEAD: case MT_KNIGHT: case MT_UNDEAD: return 1;
    default: return 0;
    }
}
static unsigned smartCell(const mapthing_t *point)
{
    return (unsigned)(((int)point->y+32768)/SMART_GROUP_CELL)*SMART_GROUP_SIDE+
           (unsigned)(((int)point->x+32768)/SMART_GROUP_CELL);
}
static unsigned smartBucket(const mobj_t *actor)
{
    uint64_t key=((uint64_t)(uintptr_t)actor>>4)*UINT64_C(11400714819323198485);
    return (unsigned)(key>>32)&(SMART_BUCKETS-1);
}
static int smartBefore(uint32_t now,uint32_t due)
{
    /* Unsigned wrap-safe for deadlines less than half the counter range. */
    return (uint32_t)(due-now) < UINT32_C(0x80000000) && now!=due;
}
static int smartWithin(const mobj_t *a,const mobj_t *b,int units)
{
    int64_t dx=(int64_t)a->x-b->x,dy=(int64_t)a->y-b->y;
    int64_t radius=(int64_t)units*FRACUNIT;
    if(dx>radius||dx< -radius||dy>radius||dy< -radius)return 0;
    return dx*dx+dy*dy<=radius*radius;
}
/* Only call at player visual-acquisition sites, never general LOS or chase.
 * Capability-based eligibility includes bosses, Lost Souls and variants that
 * do not count toward the kill total; progression objects remain exempt. */
int P_SmartAIVisualRange(const mobj_t *a,const mobj_t *target)
{
    static const int ranges[]={0,512,1024,2048,4096};
    if(!smartRange||!target||!target->player||!a||a->player||a->health<=0||
       !a->info||!a->info->seestate||!(a->flags&MF_SHOOTABLE)||
       (a->flags&(MF_CORPSE|MF_MISSILE))||
       a->type==MT_BOSSSPIT||a->type==MT_BOSSBRAIN||a->type==MT_BOSSTARGET||a->type==MT_KEEN||
       !smartCompatible())return 1;
    if(smartWithin(a,target,ranges[smartRange]))return 1;
    ++smartStats.rangeRejected;
    return 0;
}
static unsigned smartInterval(const mobj_t *a,const mobj_t *b)
{
    if(smartWithin(a,b,512))return 0;
    if(smartWithin(a,b,1024))return 4;
    if(smartWithin(a,b,2048))return 8;
    if(smartWithin(a,b,4096))return 16;
    return TICRATE;
}
static void smartClearTransient(void)
{
    unsigned i;
    smartStats.activeSlots=0;
    memset(smartSight,0,sizeof(smartSight));
    memset(smartAttacks,0,sizeof(smartAttacks));
    for(i=0;i<SMART_GROUP_SIDE*SMART_GROUP_SIDE;++i)smartGroups[i].admitted=0;
}
void P_SmartAIConfigure(int range,int adaptive,int limiter)
{
    if(range<0||range>4)range=0;
    adaptive=!!adaptive;limiter=!!limiter;
    if(range==smartRange&&adaptive==smartAdaptive&&limiter==smartLimiter)return;
    smartRange=range;smartAdaptive=adaptive;smartLimiter=limiter;
    smartClearTransient();
    P_SwarmWorldChanged();
}
void P_SmartAIReset(void)
{
    smartPopulation=0;
    memset(smartGroups,0,sizeof(smartGroups));
    memset(&smartStats,0,sizeof(smartStats));
    smartClearTransient();
}
void P_SmartAICountOriginal(const mapthing_t *point,int type)
{
    if((mobjinfo[type].flags&MF_COUNTKILL)||type==MT_SKULL)++smartPopulation;
    if(smartGroupType(type)&&!(point->options&MTF_AMBUSH))++smartGroups[smartCell(point)].population;
}
smart_ai_stats_t P_SmartAIStats(void)
{
    smart_ai_stats_t stats=smartStats;
    stats.originalMonsters=smartPopulation;
    return stats;
}
static int smartGroupEnabled(void)
{
    return smartLimiter&&smartPopulation>1000&&smartCompatible();
}
static int smartGroupActor(const mobj_t *a)
{
    return a&&a->health>0&&!a->player&&smartGroupType(a->type)&&a->info&&
        a->info->missilestate&&a->spawnpoint.type>0&&a->spawnpoint.type==a->info->doomednum&&
        !(a->spawnpoint.options&MTF_AMBUSH)&&!(a->flags&(MF_AMBUSH|MF_CORPSE|MF_MISSILE|MF_SKULLFLY))&&
        (a->flags&(MF_SHOOTABLE|MF_COUNTKILL))==(MF_SHOOTABLE|MF_COUNTKILL);
}
static smart_attack_t *smartAttack(const mobj_t *a,int create)
{
    smart_attack_t *bucket=smartAttacks[smartBucket(a)],*freeSlot=NULL;
    unsigned i;
    for(i=0;i<SMART_WAYS;++i){
        if(bucket[i].actor==a)return &bucket[i];
        if(!bucket[i].actor)freeSlot=&bucket[i];
    }
    /* Do not evict live reservations or retaliation records. Fail open. */
    if(!create||!freeSlot)return NULL;
    memset(freeSlot,0,sizeof(*freeSlot));freeSlot->actor=a;
    freeSlot->group=(unsigned short)smartCell(&a->spawnpoint);
    return freeSlot;
}
static void smartRelease(smart_attack_t *e)
{
    if(e&&e->admitted){--smartGroups[e->group].admitted;--smartStats.activeSlots;e->admitted=0;}
}
void P_SmartAIForget(mobj_t *a)
{
    if(!smartAdaptive&&!smartLimiter)return;
    smart_sight_t *s=&smartSight[smartBucket(a)];
    smart_attack_t *e=smartAttack(a,0);
    if(s->actor==a)s->actor=NULL;
    if(e){smartRelease(e);memset(e,0,sizeof(*e));}
}
void P_SmartAIRetaliate(mobj_t *a,const mobj_t *source)
{
    smart_attack_t *e;
    if(!smartGroupEnabled()||!source||!source->player||!smartGroupActor(a))return;
    e=smartAttack(a,1);if(!e)return;
    e->retaliating=1;e->retaliationAt=(uint32_t)leveltime+SMART_RETRY;
}
static int smartGroupBypass(const mobj_t *a,const mobj_t *target,smart_attack_t *e)
{
    return !target||!target->player||target->health<=0||smartWithin(a,target,SMART_NEAR)||
        (e&&e->retaliating&&smartBefore((uint32_t)leveltime,e->retaliationAt));
}
static unsigned smartQuota(unsigned population)
{
    return population/4+(population%4!=0);
}
/* Called only in normal chase, never in a running attack/refire sequence.
 * A distant actor keeps a slot across attacks. Release on death, target
 * loss, near/infighting bypass, or prolonged inability to start an attack. */
static int smartGroupWait(mobj_t *a)
{
    smart_attack_t *e;
    smart_group_t *g;
    uint32_t now=(uint32_t)leveltime;
    if(!smartGroupEnabled()||!smartGroupActor(a))return 0;
    e=smartAttack(a,0);
    if(smartGroupBypass(a,a->target,e)){
        smartRelease(e);return 0;
    }
    g=&smartGroups[smartCell(&a->spawnpoint)];
    if(!g->population)return 0;
    if(e&&e->admitted){
        if(now-e->lastAttack<SMART_LEASE)return 0;
        smartRelease(e);e->cooling=1;e->retryAt=now+SMART_RETRY;
    }
    if((e&&e->cooling&&smartBefore(now,e->retryAt))||g->admitted>=smartQuota(g->population)){
        ++smartStats.groupWaits;return 1;
    }
    return 0;
}
/* Reserve immediately before a missile state is started, not before LOS or
 * the normal random attack decision. Recheck after possible native actions. */
static int smartGroupStart(mobj_t *a)
{
    smart_attack_t *e;
    smart_group_t *g;
    if(!smartGroupEnabled()||!smartGroupActor(a))return 1;
    e=smartAttack(a,0);
    if(smartGroupBypass(a,a->target,e)){smartRelease(e);return 1;}
    g=&smartGroups[smartCell(&a->spawnpoint)];
    if(!g->population)return 1;
    if(e&&e->admitted){e->lastAttack=(uint32_t)leveltime;return 1;}
    if((e&&e->cooling&&smartBefore((uint32_t)leveltime,e->retryAt))||
        g->admitted>=smartQuota(g->population))return 0;
    e=smartAttack(a,1);
    if(!e){++smartStats.groupOverflow;return 1;}
    e->admitted=1;e->cooling=0;e->lastAttack=(uint32_t)leveltime;
    ++g->admitted;++smartStats.activeSlots;++smartStats.groupAdmissions;
    return 1;
}
/* Return 0 for a policy rejection, not a geometry result. Adaptive skips
 * must never be inserted into the existing negative-visibility cache. */
static int smartVisual(mobj_t *a,mobj_t *target,int *deferred)
{
    unsigned interval;
    uint32_t now=(uint32_t)leveltime;
    smart_sight_t *s;
    if(!P_SmartAIVisualRange(a,target))return 0;
    if((!smartAdaptive&&!smartLimiter)||!smartCompatible()||!smartAdaptiveSightType(a->type)||
        !target||!target->player)return 1;
    /* Once a local group is full, defer additional ordinary visual wakes.
       Sound, ambush sound LOS and damage still bypass this policy. A slot
       opening does not change the geometry cache, so never cache this skip. */
    if(smartLimiter&&smartPopulation>1000&&smartGroupActor(a)){
        smart_attack_t *e=smartAttack(a,0);
        smart_group_t *g=&smartGroups[smartCell(&a->spawnpoint)];
        if(g->population&&!(e&&e->admitted)&&!smartGroupBypass(a,target,e)&&g->admitted>=smartQuota(g->population)){
            if(deferred)*deferred=1;
            ++smartStats.groupWaits;return 0;
        }
    }
    if(!smartAdaptive)return 1;
    interval=smartInterval(a,target);
    s=&smartSight[smartBucket(a)];
    if(s->actor!=a){
        /* Colliding entries can only reduce optimization, never freeze AI. */
        if(s->actor)return 1;
        s->actor=a;s->checked=0;s->first=now;
    }
    if(!interval||(s->checked&&(s->last==now||now-s->last>=interval))||
        (!s->checked&&now-s->first>=smartBucket(a)%interval)){
        s->checked=1;s->last=now;return 1;
    }
    if(deferred)*deferred=1;
    ++smartStats.adaptiveDeferred;
    return 0;
}
