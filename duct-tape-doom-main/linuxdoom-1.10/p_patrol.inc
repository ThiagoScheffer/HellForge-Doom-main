/* Included by p_enemy.c: uses the native direction enum and look action.
 * A single incremental local search; sidecars never enter the save stream.
 * Two guard stops (the origin and a randomly chosen reachable endpoint),
 * connected by a reversible cardinal-grid path. No vanilla state IDs added.
 */
#include "p_patrol.h"
#include "z_zone.h"
#include "p_fluid_plasma.h"
#include <time.h>

#define PATROL_LIMIT 300
#define PATROL_SLOTS 512
#define PATROL_GRID 33
#define PATROL_CENTER (PATROL_GRID * PATROL_GRID / 2)
#define PATROL_RADIUS (512 * FRACUNIT)
#define PATROL_STEP (32 * FRACUNIT)
#define PATROL_NODES 320
#define PATROL_PATH 33
#define PATROL_EDGES_PER_TIC 4
#define PATROL_MAX_DISTANCE (PATROL_RADIUS / PATROL_STEP)

enum patrol_phase { PATROL_UNUSED, PATROL_WAIT, PATROL_PLAN, PATROL_WALK, PATROL_RETIRED };
typedef struct {
    mobj_t *actor;
    unsigned char used, phase, count, next, reverse, retried;
    uint32_t due;
    fixed_t x[PATROL_PATH], y[PATROL_PATH];
} patrol_t;
typedef struct { int parent; fixed_t z; unsigned char seen, depth; } patrol_node_t;
static patrol_t patrols[PATROL_SLOTS];
static unsigned patrolCount, patrolPopulation;
static unsigned char *patrolSectors, *patrolLines;
static int patrolReady;
static uint32_t patrolRandom, patrolSession;
static struct {
    patrol_t *owner;
    fixed_t x, y, z;
    patrol_node_t nodes[PATROL_GRID * PATROL_GRID];
    int queue[PATROL_NODES], head, tail, edge, turn, desired, fallback;
    int goalX, goalY, actorBlocked;
    int lastTic;
} patrolSearch;
int p_monsterpatrols;
/* Temporary debugger-visible per-level counters; inspect patrolDiag in VS Code. */
static struct {
    unsigned populationGate, patchedDefinitions, ambush, unsafeSector;
    unsigned failedProbes, failedRoutes, successfulPatrols;
} patrolDiag;

static int patrolSafeSpecial(int special)
{
    switch (special) {
    case 0: case 1: case 2: case 3: case 8: case 12: case 13: case 17:
        return 1;
    default: return 0;
    }
}

static int patrolType(int type)
{
    return type == MT_POSSESSED || type == MT_SHOTGUY ||
           type == MT_CHAINGUY || type == MT_SERGEANT;
}
static int patrolEnabled(void)
{
    return p_monsterpatrols && patrolReady && gameskill != sk_nightmare &&
           !arcade_active && !netgame && !lan_session && !deathmatch &&
           !demoplayback && !demorecording && !P_SwarmDefinitionsPatched();
}
static uint32_t patrolRoll(void)
{
    /* Private RNG: route choices never consume P_Random or M_Random. */
    uint32_t x = patrolRandom;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    return patrolRandom = x;
}
static int patrolDesiredDistance(void)
{
    unsigned roll = patrolRoll() % 100;
    if (roll < 50) return 3 + patrolRoll() % 4;
    if (roll < 85) return 6 + patrolRoll() % 5;
    return 10 + patrolRoll() % 7;
}
static uint32_t patrolPause(void) { return 10*TICRATE + patrolRoll() % (10*TICRATE+1); }
static int patrolDue(const patrol_t *p) { return (int32_t)((uint32_t)leveltime - p->due) >= 0; }
static void patrolCancelSearch(patrol_t *p)
{
    if (patrolSearch.owner == p) patrolSearch.owner = NULL;
}
static patrol_t *patrolFind(const mobj_t *actor, int create)
{
    unsigned i, slot;
    patrol_t *freeSlot = NULL;
    if (!actor || (!create && !patrolCount)) return NULL;
    slot = (unsigned)(((uintptr_t)actor >> 4) * UINT32_C(2654435761)) & (PATROL_SLOTS-1);
    for (i=0; i<PATROL_SLOTS; ++i) {
        patrol_t *p = &patrols[(slot+i)&(PATROL_SLOTS-1)];
        if (p->actor == actor) return p;
        if (!p->actor && !freeSlot) freeSlot = p;
        if (!p->used) break;
    }
    if (!create || !freeSlot || patrolCount >= PATROL_LIMIT-1) return NULL;
    memset(freeSlot,0,sizeof(*freeSlot));
    freeSlot->actor=(mobj_t*)actor; freeSlot->used=1; ++patrolCount;
    return freeSlot;
}
void P_PatrolReset(void)
{
    /* The level zone owns the masks. Reset pointers before Z_FreeTags. */
    memset(patrols,0,sizeof(patrols)); memset(&patrolSearch,0,sizeof(patrolSearch));
    patrolSearch.lastTic=-1;
    memset(&patrolDiag,0,sizeof(patrolDiag));
    patrolCount=patrolPopulation=0; patrolReady=0;
    patrolSectors=patrolLines=NULL;
    patrolRandom=(uint32_t)time(NULL) ^ (uint32_t)clock() ^ (++patrolSession*UINT32_C(2654435761));
    if (!patrolRandom) patrolRandom=1;
}
void P_PatrolCountOriginal(int type)
{
    /* Called after native THINGS/skill filters, before ED_DeferOriginal. */
    if (patrolPopulation < PATROL_LIMIT && ((mobjinfo[type].flags & MF_COUNTKILL) || type == MT_SKULL))
        ++patrolPopulation;
}
void P_PatrolMapReady(void)
{
    int i;
    patrolDiag.populationGate=(!patrolPopulation || patrolPopulation >= PATROL_LIMIT);
    patrolDiag.patchedDefinitions=!!P_SwarmDefinitionsPatched();
    if (!patrolPopulation || patrolPopulation >= PATROL_LIMIT || gameskill == sk_nightmare ||
        netgame || lan_session || deathmatch || demoplayback || demorecording || arcade_active ||
        P_SwarmDefinitionsPatched() || numsectors<=0 || numlines<=0) return;
    /* Capture map-authored mechanisms before P_SpawnSpecials can clear
       their specials. Keep the snapshot even when the F4 toggle is off. */
    patrolSectors=Z_Malloc(numsectors,PU_LEVEL,NULL);
    patrolLines=Z_Malloc(numlines,PU_LEVEL,NULL);
    for (i=0; i<numsectors; ++i) patrolSectors[i]=(sectors[i].tag!=0 || !patrolSafeSpecial(sectors[i].special));
    for (i=0; i<numlines; ++i) patrolLines[i]=(lines[i].special!=0);
    patrolReady=1;
}
int P_PatrolSectorSafe(const sector_t *s)
{
    return patrolReady && s && !patrolSectors[s-sectors] && !s->tag &&
           patrolSafeSpecial(s->special) && !s->specialdata && !s->floordata &&
           P_HazardFloorKind(s->floorpic)==HAZARD_NONE;
}
int P_PatrolLineSafe(const line_t *line)
{
    return patrolReady && line && !patrolLines[line-lines] && !line->special;
}
static int patrolOriginal(const mobj_t *actor)
{
    return actor && patrolType(actor->type) && actor->spawnpoint.type>0 &&
           !(actor->spawnpoint.options & MTF_AMBUSH) && !(actor->flags & MF_AMBUSH);
}
static int patrolWithin(const mobj_t *actor, int64_t x, int64_t y)
{
    return x >= INT32_MIN+actor->radius && x <= INT32_MAX-actor->radius &&
           y >= INT32_MIN+actor->radius && y <= INT32_MAX-actor->radius &&
           llabs(x-(int64_t)actor->spawnpoint.x*FRACUNIT)+
           llabs(y-(int64_t)actor->spawnpoint.y*FRACUNIT) <= PATROL_RADIUS;
}
static int patrolStable(mobj_t *actor)
{
    return patrolOriginal(actor) && actor->health>0 && !actor->player && !actor->target &&
           (actor->flags & (MF_SOLID|MF_SHOOTABLE|MF_COUNTKILL)) == (MF_SOLID|MF_SHOOTABLE|MF_COUNTKILL) &&
           !(actor->flags & (MF_FLOAT|MF_NOCLIP|MF_TELEPORT|MF_SKULLFLY|MF_CORPSE|MF_MISSILE|MF_PICKUP|MF_DROPOFF|MF_NOGRAVITY)) &&
           !actor->momx && !actor->momy && !actor->momz && actor->z==actor->floorz &&
           actor->radius>=8*FRACUNIT && actor->radius<=32*FRACUNIT && actor->height>0 &&
           patrolWithin(actor,actor->x,actor->y) && actor->subsector && P_PatrolSectorSafe(actor->subsector->sector) &&
           !P_WeakpointBlind(actor) && !P_WeakpointEyeRage(actor) && !P_WeakpointFrenzied(actor) &&
           !P_WeakpointFeeding(actor) && !P_WeakpointImmobilized(actor) && !P_FluidIonStunned(actor);
}
static int patrolRunState(const mobj_t *actor)
{
    return actor->state && actor->state->action.acp1==(actionf_p1)A_Chase;
}
static int patrolIdleState(const mobj_t *actor)
{
    return actor->state && actor->state->action.acp1==(actionf_p1)A_Look;
}
static void patrolSetIdle(mobj_t *actor)
{
    /* No recursive A_Look/state action, no RNG; next native idle action
       handles awareness. This also works on a serialized actor copy. */
    state_t *s=&states[actor->info->spawnstate];
    actor->state=s; actor->sprite=s->sprite; actor->frame=s->frame;
    actor->tics=s->tics>0?s->tics:1; actor->movedir=DI_NODIR; actor->movecount=0;
}
static void patrolEndWalk(patrol_t *p, int retired)
{
    mobj_t *a=p->actor;
    if (p->phase==PATROL_WALK) {
        P_FluidRemove(a);
        if (a->health>0 && !a->target && patrolRunState(a)) patrolSetIdle(a);
    }
    patrolCancelSearch(p);
    p->phase=retired?PATROL_RETIRED:PATROL_WAIT;
    if (retired) p->count=0;
}
int P_PatrolWalking(const mobj_t *actor)
{
    patrol_t *p=patrolFind(actor,0);
    return p && p->phase==PATROL_WALK;
}
void P_PatrolRetire(mobj_t *actor)
{
    patrol_t *p=patrolFind(actor,0);
    if (!p && patrolEnabled() && patrolOriginal(actor)) p=patrolFind(actor,1);
    if (p && p->phase!=PATROL_RETIRED) patrolEndWalk(p,1);
}
void P_PatrolForget(mobj_t *actor)
{
    patrol_t *p=patrolFind(actor,0);
    if (!p) return;
    patrolCancelSearch(p); p->actor=NULL; p->phase=PATROL_UNUSED; --patrolCount;
}
void P_PatrolNormalizeSave(const mobj_t *actor, mobj_t *copy)
{
    if (P_PatrolWalking(actor) && !actor->target && actor->health>0 && patrolRunState(actor)) patrolSetIdle(copy);
}

/* Four samples per 32-unit edge. Probe both directions; reject drops,
 * moving/tagged sectors, specials, hazards and blocked actor clearance.
 * Only collision scratch state changes; never commit or relink an actor. */
static int patrolEdge(mobj_t *a, fixed_t ax, fixed_t ay, fixed_t az,
                      fixed_t bx, fixed_t by, fixed_t *outZ)
{
    extern fixed_t tmdropoffz;
    fixed_t ox=a->x,oy=a->y,oz=a->z,of=a->floorz;
    subsector_t *os=a->subsector;
    int k,ok=1;
    a->x=ax;a->y=ay;a->z=a->floorz=az;a->subsector=R_PointInSubsector(ax,ay);
    for(k=1;k<=4;++k) {
        fixed_t x=ax+(bx-ax)*k/4,y=ay+(by-ay)*k/4;
        if(!P_PatrolProbePosition(a,x,y)) {
            ++patrolDiag.failedProbes;
            if (P_PatrolProbeActorBlocked()) patrolSearch.actorBlocked=1;
            ok=0; break;
        }
        if((int64_t)tmceilingz-tmfloorz<a->height ||
           (int64_t)tmceilingz-a->z<a->height || llabs((int64_t)tmfloorz-a->z)>24*FRACUNIT ||
           (int64_t)tmfloorz-tmdropoffz>24*FRACUNIT) {ok=0;break;}
        a->x=x;a->y=y;a->z=a->floorz=tmfloorz;a->subsector=R_PointInSubsector(x,y);
    }
    *outZ=a->z;a->x=ox;a->y=oy;a->z=oz;a->floorz=of;a->subsector=os;
    return ok;
}
static void patrolStartSearch(patrol_t *p)
{
    mobj_t *a=p->actor;
    patrolSearch.owner=p;patrolSearch.x=a->x;patrolSearch.y=a->y;patrolSearch.z=a->z;
    memset(patrolSearch.nodes,0,sizeof(patrolSearch.nodes));
    patrolSearch.head=0;patrolSearch.tail=1;patrolSearch.edge=0;
    patrolSearch.turn=patrolRoll()%4;patrolSearch.desired=patrolDesiredDistance();
    { int x=(int)(patrolRoll()%(patrolSearch.desired+1));
      int y=patrolSearch.desired-x;
      patrolSearch.goalX=(patrolRoll()&1)?x:-x;
      patrolSearch.goalY=(patrolRoll()&1)?y:-y; }
    patrolSearch.actorBlocked=0;
    patrolSearch.fallback=-1;
    patrolSearch.queue[0]=PATROL_CENTER;
    patrolSearch.nodes[PATROL_CENTER]=(patrol_node_t){-1,a->z,1,0};
    p->phase=PATROL_PLAN;
}
static int patrolDistance(int n)
{
    return abs(n%PATROL_GRID-PATROL_GRID/2)+abs(n/PATROL_GRID-PATROL_GRID/2);
}
static fixed_t patrolX(int n) {return patrolSearch.x+(n%PATROL_GRID-PATROL_GRID/2)*PATROL_STEP;}
static fixed_t patrolY(int n) {return patrolSearch.y+(n/PATROL_GRID-PATROL_GRID/2)*PATROL_STEP;}
static void patrolFinishSearch(patrol_t *p,int n)
{
    int path[PATROL_PATH],len=0,i;
    if(n<0) {
        ++patrolDiag.failedRoutes;
        if (patrolSearch.actorBlocked && !p->retried) {
            p->retried=1; patrolSearch.owner=NULL; p->phase=PATROL_WAIT;
            p->due=(uint32_t)leveltime+patrolPause(); return;
        }
        patrolEndWalk(p,1);return;
    }
    while(n>=0 && len<PATROL_PATH) {path[len++]=n;n=patrolSearch.nodes[n].parent;}
    if(n>=0 || len<4) {patrolEndWalk(p,1);return;}
    for(i=0;i<len;++i) {p->x[i]=patrolX(path[len-1-i]);p->y[i]=patrolY(path[len-1-i]);}
    ++patrolDiag.successfulPatrols;
    p->count=(unsigned char)len;p->next=1;p->reverse=0;p->phase=PATROL_WAIT;
    patrolSearch.owner=NULL;
}
static int patrolGoalScore(int n)
{
    return abs(n%PATROL_GRID-PATROL_GRID/2-patrolSearch.goalX) +
           abs(n/PATROL_GRID-PATROL_GRID/2-patrolSearch.goalY);
}
static void patrolPlanTick(patrol_t *p)
{
    static const int dx[4]={1,0,-1,0},dy[4]={0,1,0,-1};
    int work=0;
    if(patrolSearch.lastTic==leveltime)return;
    patrolSearch.lastTic=leveltime;
    while(work<PATROL_EDGES_PER_TIC && patrolSearch.head<patrolSearch.tail && patrolSearch.tail<PATROL_NODES) {
        int n, d;
        if (!patrolSearch.edge) {
            int i, best=patrolSearch.head;
            for(i=best+1;i<patrolSearch.tail;++i)
                if(patrolGoalScore(patrolSearch.queue[i])<patrolGoalScore(patrolSearch.queue[best])) best=i;
            n=patrolSearch.queue[best]; patrolSearch.queue[best]=patrolSearch.queue[patrolSearch.head];
            patrolSearch.queue[patrolSearch.head]=n;
        }
        n=patrolSearch.queue[patrolSearch.head]; d=(patrolSearch.edge+patrolSearch.turn)&3;
        int nx=n%PATROL_GRID+dx[d],ny=n/PATROL_GRID+dy[d],m;
        int64_t bx,by;
        fixed_t ax,ay,z,backZ;
        if(++patrolSearch.edge==4){patrolSearch.edge=0;++patrolSearch.head;}
        if(nx<0||ny<0||nx>=PATROL_GRID||ny>=PATROL_GRID)continue;
        m=ny*PATROL_GRID+nx;
        if(patrolSearch.nodes[m].seen||patrolDistance(m)>PATROL_MAX_DISTANCE||patrolSearch.nodes[n].depth>=PATROL_PATH-1)continue;
        bx=(int64_t)patrolSearch.x+(nx-PATROL_GRID/2)*(int64_t)PATROL_STEP;
        by=(int64_t)patrolSearch.y+(ny-PATROL_GRID/2)*(int64_t)PATROL_STEP;
        if(!patrolWithin(p->actor,bx,by))continue;
        ++work;ax=patrolX(n);ay=patrolY(n);
        if(!patrolEdge(p->actor,ax,ay,patrolSearch.nodes[n].z,(fixed_t)bx,(fixed_t)by,&z) ||
           !patrolEdge(p->actor,(fixed_t)bx,(fixed_t)by,z,ax,ay,&backZ) || backZ!=patrolSearch.nodes[n].z)continue;
        patrolSearch.nodes[m]=(patrol_node_t){n,z,1,(unsigned char)(patrolSearch.nodes[n].depth+1)};
        patrolSearch.queue[patrolSearch.tail++]=m;
        if(patrolDistance(m)>=3) {
            if(patrolSearch.fallback<0 || patrolDistance(m)>patrolDistance(patrolSearch.fallback))patrolSearch.fallback=m;
            if(patrolDistance(m)>=patrolSearch.desired){patrolFinishSearch(p,m);return;}
        }
    }
    if(patrolSearch.head>=patrolSearch.tail || patrolSearch.tail>=PATROL_NODES)patrolFinishSearch(p,patrolSearch.fallback);
}
void P_PatrolTick(mobj_t *actor)
{
    patrol_t *p=patrolFind(actor,0);
    if(!p || p->phase==PATROL_RETIRED)return;
    if(!patrolEnabled()) {patrolEndWalk(p,0);P_PatrolForget(actor);return;}
    /* Waiting guards already use native A_Look; do not repeat expensive
       geometry/weakpoint queries every tic during the guard pause. */
    if(p->phase==PATROL_WAIT) {
        if(actor->target || actor->health<=0 || !patrolIdleState(actor))patrolEndWalk(p,1);
        return;
    }
    if(actor->target || actor->health<=0 || (p->phase==PATROL_WALK?!patrolRunState(actor):!patrolIdleState(actor))) {
        patrolEndWalk(p,1);return;
    }
    if(p->phase==PATROL_WALK) {
        /* The action and each actual Fluid step enforce full stability. */
        if(actor->momx || actor->momy || actor->momz || P_FluidIonStunned(actor))patrolEndWalk(p,1);
        return;
    }
    if(p->phase==PATROL_PLAN) {
        if(!patrolStable(actor)) {patrolEndWalk(p,1);return;}
        if(actor->x!=patrolSearch.x || actor->y!=patrolSearch.y || actor->z!=patrolSearch.z)patrolEndWalk(p,1);
        else patrolPlanTick(p);
    }
}
void P_PatrolIdle(mobj_t *actor)
{
    patrol_t *p;
    if(!patrolEnabled() || !patrolIdleState(actor) || !actor || actor->target)return;
    if (patrolType(actor->type) && actor->spawnpoint.type>0 &&
        ((actor->spawnpoint.options & MTF_AMBUSH) || (actor->flags & MF_AMBUSH))) {
        ++patrolDiag.ambush; return;
    }
    if (!patrolOriginal(actor)) return;
    p=patrolFind(actor,0);
    if(!p) {
        p=patrolFind(actor,1);if(!p)return;
        if(!patrolStable(actor)) {
            if (actor->subsector && !P_PatrolSectorSafe(actor->subsector->sector)) ++patrolDiag.unsafeSector;
            p->phase=PATROL_RETIRED;return;
        }
        p->phase=PATROL_WAIT;p->due=(uint32_t)leveltime+patrolPause();
        return;
    }
    if(p->phase!=PATROL_WAIT || !patrolDue(p))return;
    if(!patrolStable(actor)) {patrolEndWalk(p,1);return;}
    if(!p->count) {
        if(!patrolSearch.owner)patrolStartSearch(p);
        return;
    }
    /* A guard displaced during a pause must not shortcut a cached path. */
    {int start=p->reverse?p->count-1:0;
     if(actor->x!=p->x[start] || actor->y!=p->y[start]) {patrolEndWalk(p,1);return;}}
    p->phase=PATROL_WALK;
    P_SwarmForget(actor);
    P_SetMobjState(actor,(statenum_t)actor->info->seestate);
}
actionf_p1 P_PatrolAction(mobj_t *actor,actionf_p1 action)
{
    if(action==(actionf_p1)A_Chase && P_PatrolWalking(actor)) {
        if(actor->target)P_PatrolRetire(actor);
        else return (actionf_p1)A_Patrol;
    }
    return action;
}
int P_PatrolWalkStep(mobj_t *actor)
{
    patrol_t *p=patrolFind(actor,0);
    int64_t dx,dy;
    fixed_t step,x,y;
    if(!p || p->phase!=PATROL_WALK)return 0;
    if(!patrolEnabled() || !patrolStable(actor) || !patrolRunState(actor) || p->next>=p->count) {
        patrolEndWalk(p,1);return 0;
    }
    dx=(int64_t)p->x[p->next]-actor->x;dy=(int64_t)p->y[p->next]-actor->y;
    if(dx&&dy) {patrolEndWalk(p,1);return 0;}
    step=P_FluidMoveSpeed(actor);
    if(step<=0) {patrolEndWalk(p,1);return 0;}
    /* Native speed, capped to the remaining edge (no overshoot). A step
       smaller than the actor radius cannot jump across a special line. */
    if(step>actor->radius)step=actor->radius;
    x=actor->x;y=actor->y;
    if(dx) {actor->movedir=dx>0?DI_EAST:DI_WEST;x+=(fixed_t)(dx>0?(dx<step?dx:step):(dx> -step?dx:-step));}
    else if(dy) {actor->movedir=dy>0?DI_NORTH:DI_SOUTH;y+=(fixed_t)(dy>0?(dy<step?dy:step):(dy> -step?dy:-step));}
    if(x!=actor->x || y!=actor->y) {
        actor->angle=(angle_t)actor->movedir*ANG45;
        if(!P_TryPatrolMove(actor,x,y)) {patrolEndWalk(p,1);return 0;}
        actor->z=actor->floorz;
    }
    if(actor->x==p->x[p->next] && actor->y==p->y[p->next]) {
        if((!p->reverse && p->next==p->count-1) || (p->reverse && !p->next)) {
            p->reverse=!p->reverse;p->next=p->reverse?p->count-2:1;
            p->due=(uint32_t)leveltime+patrolPause();
            patrolEndWalk(p,0);
            actor->angle=(angle_t)(patrolRoll()%8)*ANG45;
            return 0;
        }
        p->next=(unsigned char)(p->reverse?p->next-1:p->next+1);
    }
    return 1;
}
void A_Patrol(mobj_t *actor)
{
    /* Look before walking. Waking retires the sidecar before native chase
       enters, including the recursive P_SetMobjState / Fluid action. */
    if(actor->target) {P_PatrolRetire(actor);A_Chase(actor);return;}
    if(!patrolEnabled() || !patrolStable(actor)) {P_PatrolRetire(actor);return;}
    P_PatrolAwareness(actor);
    if(P_PatrolWalking(actor))P_PatrolWalkStep(actor);
}
