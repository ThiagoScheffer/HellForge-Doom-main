#include "../platform/performance_engine.h"
#include "p_wcf_energy.h"
#include "p_abyssal.h"
#include "p_encounter.h"
#include "../platform/monster_profile.h"
#include "../platform/monster_wake_audit.h"
#include "m_argv.h"
#include "m_arcade.h"
#include "p_arena.h"
#include "p_imp_avoidance.h"
#include "d_deh.h"
#include "i_lan.h"
#include <stdint.h>
#include <limits.h>
// Emacs style mode select   -*- C++ -*- 
//-----------------------------------------------------------------------------
//
// $Id:$
//
// Copyright (C) 1993-1996 by id Software, Inc.
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// $Log:$
//
// DESCRIPTION:
//	Enemy thinking, AI.
//	Action Pointer Functions
//	that are associated with states/frames.. 
//
//-----------------------------------------------------------------------------

static const char
rcsid[] = "$Id: p_enemy.c,v 1.5 1997/02/03 22:45:11 b1 Exp $";

#include <stdlib.h>
#include <math.h>
#include <string.h>

#include "m_random.h"
#include "m_argv.h"
#include "i_system.h"

#include "doomdef.h"
#include "p_local.h"
#include "p_ammunition.h"
#include "p_weapon_categories.h"
#include "p_gameplay_effects.h"
#include "p_digwall.h"
#include "p_fluid.h"
#include "p_swarm.h"
#include "p_acid.h"
#include "p_hazard.h"
#include "p_solid.h"

#include "s_sound.h"

#include "g_game.h"

// State.
#include "doomstat.h"
#include "r_state.h"
#include "r_main.h"

// A negative sight result lives only on this A_Look stack, across no actions
// or world updates. Never reuse the initial ambush test's positive result:
// that test deliberately ignores facing, unlike P_LookForPlayers(false).
typedef struct {
    mobj_t *actor,*target;
    fixed_t ax,ay,az,ah,bx,by,bz,bh;
    subsector_t *as,*bs;
} look_sight_t;
static int enhancedInvisibility=1;
void P_SetEnhancedInvisibility(int enabled) {
    enabled=enabled!=0;
    if(enhancedInvisibility!=enabled)P_SwarmWorldChanged();
    enhancedInvisibility=enabled;
}
static boolean P_StealthBlocks(const mobj_t *target) {
    return P_InvisibilityBlocksAcquisition(target,enhancedInvisibility && !arcade_active &&
        P_GameplayEffectsCompatible(netgame,lan_session,deathmatch,demoplayback,demorecording));
}
static int ambushSightReuse=-1;
void P_SetAmbushSightReuse(int enabled) {ambushSightReuse=enabled!=0;}
boolean P_AmbushSightReuseActive(void) {
    if(ambushSightReuse<0)ambushSightReuse=1;
    return ambushSightReuse&&!netgame&&!demoplayback&&!demorecording;
}
static void P_RememberFalse(look_sight_t *r,mobj_t *a,mobj_t *b) {
    r->actor=a;r->target=b;r->ax=a->x;r->ay=a->y;r->az=a->z;r->ah=a->height;r->as=a->subsector;
    r->bx=b->x;r->by=b->y;r->bz=b->z;r->bh=b->height;r->bs=b->subsector;
}
static boolean P_AISight(mobj_t *a,mobj_t *b,int site,const look_sight_t *r) {
    int reused=r&&r->actor==a&&r->target==b&&r->ax==a->x&&r->ay==a->y&&r->az==a->z&&r->ah==a->height&&r->as==a->subsector
        &&r->bx==b->x&&r->by==b->y&&r->bz==b->z&&r->bh==b->height&&r->bs==b->subsector;
#ifdef DOOM_MONSTER_BENCHMARK
    return WA_Sight(a,b,site,reused);
#else
    return reused?false:P_CheckSight(a,b);
#endif
}

#include "p_smartai.inc"

// Data.
#include "sounds.h"




typedef enum
{
    DI_EAST,
    DI_NORTHEAST,
    DI_NORTH,
    DI_NORTHWEST,
    DI_WEST,
    DI_SOUTHWEST,
    DI_SOUTH,
    DI_SOUTHEAST,
    DI_NODIR,
    NUMDIRS
    
} dirtype_t;


//
// P_NewChaseDir related LUT.
//
dirtype_t opposite[] =
{
  DI_WEST, DI_SOUTHWEST, DI_SOUTH, DI_SOUTHEAST,
  DI_EAST, DI_NORTHEAST, DI_NORTH, DI_NORTHWEST, DI_NODIR
};

dirtype_t diags[] =
{
    DI_NORTHWEST, DI_NORTHEAST, DI_SOUTHWEST, DI_SOUTHEAST
};





void A_Fall (mobj_t *actor);


//
// ENEMY THINKING
// Enemies are allways spawned
// with targetplayer = -1, threshold = 0
// Most monsters are spawned unaware of all players,
// but some can be made preaware
//


//
// Called by P_NoiseAlert.
// Recursively traverse adjacent sectors,
// sound blocking lines cut off traversal.
//

mobj_t*		soundtarget;

static void P_RevealStealthAttack(mobj_t *target);

void
P_RecursiveSound
( sector_t*	sec,
  int		soundblocks )
{
    int		i;
    line_t*	check;
    sector_t*	other;
	
    // wake up all monsters in this sector
    if (sec->validcount == validcount
	&& sec->soundtraversed <= soundblocks+1)
    {
	return;		// already flooded
    }
    
    sec->validcount = validcount;
    sec->soundtraversed = soundblocks+1;
    sec->soundtarget = soundtarget;
	
    for (i=0 ;i<sec->linecount ; i++)
    {
	check = sec->lines[i];
	if (! (check->flags & ML_TWOSIDED) )
	    continue;
	
	P_LineOpening (check);

	if (openrange <= 0)
	    continue;	// closed door
	
	if ( sides[ check->sidenum[0] ].sector == sec)
	    other = sides[ check->sidenum[1] ] .sector;
	else
	    other = sides[ check->sidenum[0] ].sector;
	
	if (check->flags & ML_SOUNDBLOCK)
	{
	    if (!soundblocks)
		P_RecursiveSound (other, 1);
	}
	else
	    P_RecursiveSound (other, soundblocks);
    }
}



//
// P_NoiseAlert
// If a monster yells at a player,
// it will alert other monsters to the player.
//
void
P_NoiseAlert
( mobj_t*	target,
  mobj_t*	emmiter )
{
    if (P_Unseen (target))
	return;
    // Player weapon noise is emitted once per accepted attack (including
    // charged plasma). Stealth blocks ordinary sound acquisition, but an
    // attack exposes its source to idle monsters with geometric sight NOW.
    // Do not leave a persistent sound target that could reveal the player
    // later, after they have escaped the witnesses.
    if (target == emmiter && P_StealthBlocks(target)) {
        P_RevealStealthAttack(target);
        return;
    }
    soundtarget = target;
    validcount++;
    P_RecursiveSound (emmiter->subsector->sector, 0);
}




//
// P_CheckMeleeRange
//
boolean P_CheckMeleeRange (mobj_t*	actor)
{
    mobj_t*	pl;
    fixed_t	dist;
	
    if (!actor->target)
	return false;
		
    pl = actor->target;
    dist = P_AproxDistance (pl->x-actor->x, pl->y-actor->y);

    if (dist >= MELEERANGE-20*FRACUNIT+pl->info->radius)
	return false;
	
    if (! P_AISight (actor, actor->target,WA_MELEE,NULL) )
	return false;
							
    return true;		
}

#include "p_aggressive.inc"

/* This policy never changes collision state or consumes gameplay RNG. */
static int impAvoidance;
void P_SetImpFireballAvoidance(int enabled) { impAvoidance = enabled != 0; }
int P_ImpFireballAvoidanceEnabled(void) {
    return impAvoidance && !netgame && !lan_session && !deathmatch &&
        !demoplayback && !demorecording && !arcade_active;
}
void A_TroopAttack(mobj_t *actor);
void A_FaceTarget(mobj_t *actor);

typedef struct {
    mobj_t *source, *target;
    int64_t x,y,z,mx,my,mz,radius,height;
    int targetStep, earliest, blocked, visited, incomplete;
} imp_query_t;
static imp_query_t *impQuery;

static int P_ImpClip(double origin,double velocity,double lo,double hi,double *first,double *last) {
    double a,b,t;
    if (velocity == 0) return origin >= lo && origin <= hi;
    a=(lo-origin)/velocity; b=(hi-origin)/velocity;
    if(a>b){t=a;a=b;b=t;}
    if(a>*first)*first=a; if(b<*last)*last=b;
    return *first<=*last;
}
/* Sample zero is the spawn half-step. Later horizontal checks precede Z movement. */
static int P_ImpSample(const imp_query_t *q,const mobj_t *thing,int n) {
    int64_t x=q->x+q->mx*n, y=q->y+q->my*n;
    int64_t z=q->z+q->mz*(n ? n-1 : 0), r=q->radius+(int64_t)thing->radius;
    return thing->radius>0 && thing->height>0 && x>(int64_t)thing->x-r && x<(int64_t)thing->x+r &&
        y>(int64_t)thing->y-r && y<(int64_t)thing->y+r && z<=(int64_t)thing->z+thing->height && z+q->height>=thing->z;
}
static int P_ImpFirstSample(const imp_query_t *q,const mobj_t *thing,int maxstep) {
    double first=1,last=maxstep,r=(double)q->radius+thing->radius;
    int n;
    if(thing->radius<=0||thing->height<=0)return -1;
    if(P_ImpSample(q,thing,0))return 0;
    if(maxstep<1 || !P_ImpClip((double)q->x,(double)q->mx,thing->x-r,thing->x+r,&first,&last) ||
       !P_ImpClip((double)q->y,(double)q->my,thing->y-r,thing->y+r,&first,&last) ||
       !P_ImpClip((double)(q->z-q->mz),(double)q->mz,(double)thing->z-q->height,(double)thing->z+thing->height,&first,&last))return -1;
    n=(int)ceil(first); if(n<1)n=1;
    /* Strict horizontal boundaries can exclude the first integer. */
    for(;n<=maxstep && n<=last && n<=(int)ceil(first)+1;++n)
        if(P_ImpSample(q,thing,n))return n;
    return -1;
}
static boolean PIT_ImpCandidate(mobj_t *thing) {
    imp_query_t *q=impQuery; int step, isimp;
    if(++q->visited>256){q->incomplete=1;return false;}
    if(thing==q->source||thing==q->target||!(thing->flags&(MF_SOLID|MF_SHOOTABLE)))return true;
    step=P_ImpFirstSample(q,thing,q->targetStep);
    if(step<0)return true;
    isimp=thing->type==MT_TROOP && thing->health>0 && !thing->player &&
          !P_WeakpointImpSpeciesRisk(q->source,thing);
    if(step<q->earliest){q->earliest=step;q->blocked=isimp;}
    else if(step==q->earliest && !isimp)q->blocked=0;
    return true;
}
boolean P_ImpFireballBlocked(mobj_t *actor) {
    imp_query_t q={0}; mobj_t *target; mobjinfo_t *info=&mobjinfo[MT_TROOPSHOT];
    int64_t dx,dy,dz,dist,extent,x0,x1,y0,y1; int bx,by,steps; angle_t angle;
    if(!P_ImpFireballAvoidanceEnabled()||!actor||actor->type!=MT_TROOP||!actor->info||
       actor->health<=0||actor->player||!(target=actor->target)||!target->player||target->health<=0||
       !(target->flags&MF_SHOOTABLE)||(target->flags&MF_SHADOW)||deh_species_infighting||
       P_WeakpointFrenzied(actor)||P_WeakpointEyeRage(actor)||P_WeakpointAttackOffset(actor)||
       actor->info->missilestate!=S_TROO_ATK1||states[S_TROO_ATK1].nextstate!=S_TROO_ATK2||
       states[S_TROO_ATK1].action.acp1!=(actionf_p1)A_FaceTarget||
       states[S_TROO_ATK2].nextstate!=S_TROO_ATK3||states[S_TROO_ATK2].action.acp1!=(actionf_p1)A_FaceTarget||
       states[S_TROO_ATK3].action.acp1!=(actionf_p1)A_TroopAttack||
       (info->flags&(MF_MISSILE|MF_NOGRAVITY))!=(MF_MISSILE|MF_NOGRAVITY)||
       info->speed<=0||info->speed>MAXMOVE/2||(info->flags&(MF_NOCLIP|MF_FLOAT|MF_SKULLFLY))||info->radius<=0||info->height<=0||
       !blocklinks||bmapwidth<=0||bmapheight<=0||impQuery)return false;
    dx=(int64_t)target->x-actor->x;dy=(int64_t)target->y-actor->y;dz=(int64_t)target->z-actor->z;
    if(dx>INT_MAX||dx< -INT_MAX||dy>INT_MAX||dy< -INT_MAX||dz>INT_MAX||dz<INT_MIN)return false;
    if(llabs(dx)+llabs(dy)>INT_MAX)return false;
    dist=P_AproxDistance((fixed_t)dx,(fixed_t)dy);if(dist<0)return false;
    steps=(int)(dist/info->speed);if(steps<1)steps=1;
    if(steps>1024)return false;
    angle=R_PointToAngle2(actor->x,actor->y,target->x,target->y)>>ANGLETOFINESHIFT;
    q.source=actor;q.target=target;q.mx=FixedMul(info->speed,finecosine[angle]);q.my=FixedMul(info->speed,finesine[angle]);q.mz=dz/steps;
    q.x=(int64_t)actor->x+(q.mx>>1);q.y=(int64_t)actor->y+(q.my>>1);q.z=(int64_t)actor->z+32*FRACUNIT+(q.mz>>1);
    q.radius=info->radius;q.height=info->height;
    q.targetStep=P_ImpFirstSample(&q,target,steps+4);if(q.targetStep<0)return false;
    q.earliest=q.targetStep;
    extent=(int64_t)MAXRADIUS+info->radius;
    x0=(q.x<q.x+q.mx*q.targetStep?q.x:q.x+q.mx*q.targetStep)-extent-bmaporgx;
    x1=(q.x>q.x+q.mx*q.targetStep?q.x:q.x+q.mx*q.targetStep)+extent-bmaporgx;
    y0=(q.y<q.y+q.my*q.targetStep?q.y:q.y+q.my*q.targetStep)-extent-bmaporgy;
    y1=(q.y>q.y+q.my*q.targetStep?q.y:q.y+q.my*q.targetStep)+extent-bmaporgy;
    x0>>=MAPBLOCKSHIFT;x1>>=MAPBLOCKSHIFT;y0>>=MAPBLOCKSHIFT;y1>>=MAPBLOCKSHIFT;
    if(x0<0)x0=0;if(y0<0)y0=0;if(x1>=bmapwidth)x1=bmapwidth-1;if(y1>=bmapheight)y1=bmapheight-1;
    if(x0>x1||y0>y1||(x1-x0+1)*(y1-y0+1)>96)return false;
    impQuery=&q;
    for(by=(int)y0;by<=y1&&!q.incomplete;++by)for(bx=(int)x0;bx<=x1&&!q.incomplete;++bx)P_BlockThingsIterator(bx,by,PIT_ImpCandidate);
    impQuery=NULL;
    return !q.incomplete && q.blocked && q.earliest<q.targetStep;
}

//
// P_CheckMissileRange
//
boolean P_CheckMissileRange (mobj_t* actor)
{
    fixed_t	dist;
	
    if(P_HellfireBlind(actor))return false;
    if(P_TacticsAttackBlocked(actor))return false;
    if(P_TacticsCanFire(actor))return true;
    /* Marine-specific fire opportunity: bypass the stock random hesitation,
       not visibility, cooldown, blindness or the existing tactical veto. */
    if(P_AbyssalReplacement(actor)){
        if(!actor->target||actor->target->health<=0||P_Unseen(actor->target)||!P_AbyssalMarineCanAttack(actor)||actor->reactiontime)return false;
        if(!P_AISight(actor,actor->target,WA_MISSILE,NULL))return false;
        actor->flags&=~MF_JUSTHIT;return true;
    }
    if(P_AggressiveEnabled())return P_AggressiveCanFire(actor);
    if (! P_AISight (actor, actor->target,WA_MISSILE,NULL) )
	return false;
	
    if ( actor->flags & MF_JUSTHIT )
    {
	// the target just hit the enemy,
	// so fight back!
	actor->flags &= ~MF_JUSTHIT;
	return true;
    }
	
    if (actor->reactiontime)
	return false;	// do not attack yet
		
    // OPTIMIZE: get this from a global checksight
    dist = P_AproxDistance ( actor->x-actor->target->x,
			     actor->y-actor->target->y) - 64*FRACUNIT;
    
    if (!actor->info->meleestate)
	dist -= 128*FRACUNIT;	// no melee attack, so fire more

    dist >>= 16;

    if (actor->type == MT_VILE)
    {
	if (dist > 14*64)	
	    return false;	// too far away
    }
	

    if (actor->type == MT_UNDEAD)
    {
	if (dist < 196)	
	    return false;	// close for fist attack
	dist >>= 1;
    }
	

    if (actor->type == MT_CYBORG
	|| actor->type == MT_SPIDER
	|| actor->type == MT_SKULL)
    {
	dist >>= 1;
    }
    
    if (dist > 200)
	dist = 200;
		
    if (actor->type == MT_CYBORG && dist > 160)
	dist = 160;
		
    if (P_Random () < dist)
	return false;
		
    return true;
}


//
// P_Move
// Move in the current direction,
// returns false if the move is blocked.
//
fixed_t	xspeed[8] = {FRACUNIT,47000,0,-47000,-FRACUNIT,-47000,0,47000};
fixed_t yspeed[8] = {0,47000,FRACUNIT,47000,0,-47000,-FRACUNIT,-47000};

extern	line_t**	spechit;
extern	int	numspechit;

boolean P_Move (mobj_t*	actor)
{
    fixed_t	tryx;
    fixed_t	tryy;
    
    line_t*	ld;
    
    // warning: 'catch', 'throw', and 'try'
    // are all C++ reserved words
    boolean	try_ok;
    boolean	good;
		
    if(P_WeakpointImmobilized(actor))return true;
    if (actor->movedir == DI_NODIR)
	return false;
		
    if ((unsigned)actor->movedir >= 8)
	I_Error ("Weird actor->movedir!");
		
    tryx = actor->x + FixedMul(P_FluidMoveSpeed(actor),xspeed[actor->movedir]);
    tryy = actor->y + FixedMul(P_FluidMoveSpeed(actor),yspeed[actor->movedir]);

    try_ok = P_TryMove (actor, tryx, tryy);
    P_ArenaMoveResult(actor,try_ok);

    if (!try_ok)
    {
	// open any specials
	if (actor->flags & MF_FLOAT && floatok)
	{
	    // must adjust height
	    if (actor->z < tmfloorz)
		actor->z += P_FluidFloatSpeed(actor);
	    else
		actor->z -= P_FluidFloatSpeed(actor);

	    actor->flags |= MF_INFLOAT;
	    return true;
	}
		
	if (numspechit <= 0)
	    return false;
			
	actor->movedir = DI_NODIR;
	good = false;
	while (numspechit > 0)
	{
	    ld = spechit[--numspechit];
	    // if the special is not a door
	    // that can be opened,
	    // return false
            /* An already passable door cannot clear a failed wall step.
               Counting its use as movement traps monsters on door jambs:
               NewChaseDir stops searching before trying the clear side.
               Keep the original decision for demos and network games. */
            boolean passable = false;
            if (ld->frontsector && ld->backsector)
            {
                fixed_t floor = ld->frontsector->floorheight > ld->backsector->floorheight
                    ? ld->frontsector->floorheight : ld->backsector->floorheight;
                fixed_t ceiling = ld->frontsector->ceilingheight < ld->backsector->ceilingheight
                    ? ld->frontsector->ceilingheight : ld->backsector->ceilingheight;
                passable = ceiling-floor >= actor->height
                    && ceiling-actor->z >= actor->height && floor-actor->z <= 24*FRACUNIT;
            }
	    if (P_UseSpecialLine (actor, ld,0)
                && (!passable || demoplayback || demorecording || netgame))
		good = true;
	}
	return good;
    }
    else
    {
	actor->flags &= ~MF_INFLOAT;
    }
	
	
    /* Grounded ArcWire victims may walk during descent; only step up to
       support here. P_ZMovement owns the actual fall and landing. */
    if (!(actor->flags & MF_FLOAT) &&
        (!P_ArcWireGrounded(actor) || actor->z <= actor->floorz))
        actor->z = actor->floorz;
    return true; 
}


//
// TryWalk
// Attempts to move actor on
// in its current (ob->moveangle) direction.
// If blocked by either a wall or an actor
// returns FALSE
// If move is either clear or blocked only by a door,
// returns TRUE and sets...
// If a door is in the way,
// an OpenDoor call is made to start it opening.
//
boolean P_TryWalk (mobj_t* actor)
{	
    if (!P_Move (actor))
    {
	return false;
    }

    actor->movecount = P_Random()&15;
    return true;
}




#include "p_pursuit.inc"
#include "p_tactics.inc"

/* Direction classification never attempts movement or touches collision globals. */
static int hazardMover(mobj_t *actor)
{
    return P_HazardAvoidanceEnabled() && actor->health>0 && !actor->player &&
        P_HazardSupportedActor(actor) && !(actor->flags&(MF_FLOAT|MF_NOCLIP)) &&
        actor->subsector && P_HazardFloorContact(actor,actor->subsector->sector) &&
        !P_WeakpointImmobilized(actor);
}

static int hazardStep(mobj_t *actor,int dir)
{
    fixed_t speed=P_FluidMoveSpeed(actor), floor, ceiling;
    int64_t x=(int64_t)actor->x+FixedMul(speed,xspeed[dir]);
    int64_t y=(int64_t)actor->y+FixedMul(speed,yspeed[dir]);
    if(x<INT_MIN||x>INT_MAX||y<INT_MIN||y>INT_MAX)return -1;
    const sector_t *sector=R_PointInSubsector((fixed_t)x,(fixed_t)y)->sector;
    if(SV_Active() && (!SV_MapMode() || SV_MapPosition(actor,(fixed_t)x,(fixed_t)y)) &&
       (SV_Position(actor,(fixed_t)x,(fixed_t)y,&floor,&ceiling)!=1 ||
        llabs((int64_t)floor-sector->floorheight)>FRACUNIT/64))return -1;
    return P_HazardSectorInfo(sector).kind!=HAZARD_NONE;
}

typedef struct {
    int chance, escaping, decision;
    unsigned attempted;
    int deferred[8], count;
} hazard_walk_t;

static boolean hazardTryWalk(mobj_t *actor,hazard_walk_t *walk)
{
    unsigned dir=(unsigned)actor->movedir;
    if(!walk->chance&&!walk->escaping)return P_TryWalk(actor);
    if(dir>=8||(walk->attempted&(1u<<dir)))return false;
    walk->attempted|=1u<<dir;
    int destination=hazardStep(actor,dir);
    if(destination>0 && !walk->escaping && walk->decision==0)
        walk->decision=P_Random()*100/256<walk->chance?1:-1;
    if((walk->escaping&&destination!=0)||(destination>0&&walk->decision>0)) {
        walk->deferred[walk->count++]=(int)dir;
        return false;
    }
    return P_TryWalk(actor);
}

/* Give exposed actors a bounded escape attempt from their normal look/chase
   actions, without assigning a combat target or interrupting pain. */
static boolean hazardEscape(mobj_t *actor)
{
    if(!hazardMover(actor)||P_WeakpointFrenzied(actor)||P_WeakpointFeeding(actor)||
       !P_HazardSectorInfo(actor->subsector->sector).damage)return false;
    int old=actor->movedir;
    int first=(unsigned)old<8?old:(int)(actor->angle>>29);
    for(int offset=0;offset<8;++offset) {
        int dir=(first+offset)&7;
        if(hazardStep(actor,dir)!=0)continue;
        actor->movedir=dir;
        if(P_TryWalk(actor))return true;
    }
    actor->movedir=old;
    return false;
}

void P_NewChaseDir (mobj_t*	actor)
{
    fixed_t	deltax;
    fixed_t	deltay;
    
    dirtype_t	d[3];
    
    int		tdir;
    dirtype_t	olddir;
    
    dirtype_t	turnaround;

    if (!actor->target)
	I_Error ("P_NewChaseDir: called with no target");
		
    hazard_walk_t walk={0};
    if(hazardMover(actor)) {
        walk.escaping=P_HazardSectorInfo(actor->subsector->sector).damage!=0;
        walk.chance=P_HazardAvoidanceChance(actor);
    }
    olddir = actor->movedir;
    turnaround=opposite[olddir];

    deltax = actor->target->x - actor->x;
    deltay = actor->target->y - actor->y;

    if (deltax>10*FRACUNIT)
	d[1]= DI_EAST;
    else if (deltax<-10*FRACUNIT)
	d[1]= DI_WEST;
    else
	d[1]=DI_NODIR;

    if (deltay<-10*FRACUNIT)
	d[2]= DI_SOUTH;
    else if (deltay>10*FRACUNIT)
	d[2]= DI_NORTH;
    else
	d[2]=DI_NODIR;

    // try direct route
    if (d[1] != DI_NODIR
	&& d[2] != DI_NODIR)
    {
	actor->movedir = diags[((deltay<0)<<1)+(deltax>0)];
	if (actor->movedir != turnaround && hazardTryWalk(actor,&walk))
	    return;
    }

    // try other directions
    if (P_Random() > 200
	||  abs(deltay)>abs(deltax))
    {
	tdir=d[1];
	d[1]=d[2];
	d[2]=tdir;
    }

    if (d[1]==turnaround)
	d[1]=DI_NODIR;
    if (d[2]==turnaround)
	d[2]=DI_NODIR;
	
    if (d[1]!=DI_NODIR)
    {
	actor->movedir = d[1];
	if (hazardTryWalk(actor,&walk))
	{
	    // either moved forward or attacked
	    return;
	}
    }

    if (d[2]!=DI_NODIR)
    {
	actor->movedir =d[2];

	if (hazardTryWalk(actor,&walk))
	    return;
    }

    // there is no direct path to the player,
    // so pick another direction.
    if (olddir!=DI_NODIR)
    {
	actor->movedir =olddir;

	if (hazardTryWalk(actor,&walk))
	    return;
    }

    // randomly determine direction of search
    if (P_Random()&1) 	
    {
	for ( tdir=DI_EAST;
	      tdir<=DI_SOUTHEAST;
	      tdir++ )
	{
	    if (tdir!=turnaround)
	    {
		actor->movedir =tdir;
		
		if ( hazardTryWalk(actor,&walk) )
		    return;
	    }
	}
    }
    else
    {
	for ( tdir=DI_SOUTHEAST;
	      tdir != (DI_EAST-1);
	      tdir-- )
	{
	    if (tdir!=turnaround)
	    {
		actor->movedir =tdir;
		
		if ( hazardTryWalk(actor,&walk) )
		    return;
	    }
	}
    }

    if (turnaround !=  DI_NODIR)
    {
	actor->movedir =turnaround;
	if ( hazardTryWalk(actor,&walk) )
	    return;
    }

    for(int i=0;i<walk.count;++i) {
        actor->movedir=walk.deferred[i];
        if(P_TryWalk(actor))return;
    }
    actor->movedir = DI_NODIR;	// can not move
}



//
// P_LookForPlayers
// If allaround is false, only look 180 degrees in front.
// Returns true if a player is targeted.
//
// In SOLID single-player, a target rejected by the original facing rule
// cannot be acquired regardless of LOS. Preserve the renderer's angle scratch
// coordinates for queries which never enter the original visible branch.
static boolean P_LookBehind(mobj_t *actor,mobj_t *target,boolean preserveView)
{
    // The reordered test must not introduce fixed-point overflow on a
    // formerly blocked, extreme-coordinate query. Fall back to the old order.
    if(preserveView){
        int64_t dx=(int64_t)target->x-actor->x,dy=(int64_t)target->y-actor->y;
        if(dx<0)dx=-dx;
        if(dy<0)dy=-dy;
        if(dx+dy>INT32_MAX)return false;
    }
    fixed_t oldx=viewx,oldy=viewy;
    angle_t angle=R_PointToAngle2(actor->x,actor->y,target->x,target->y)-actor->angle;
    if(preserveView){viewx=oldx;viewy=oldy;}
    return angle>ANG90 && angle<ANG270 &&
        P_AproxDistance(target->x-actor->x,target->y-actor->y)>MELEERANGE;
}
static boolean P_LookForPlayersImpl
( mobj_t*	actor,
  boolean	allaround,
  const look_sight_t *previous, int *deferred )
{
    int		c;
    int		stop;
    player_t*	player;
    sector_t*	sector;
    static int facingPolicy=-1;
    if(facingPolicy<0)facingPolicy=!M_CheckParm("-nosolidsightfov")&&!M_CheckParm("-nosmartoptimizations");
    const boolean earlyFacing=facingPolicy&&!allaround&&P_AmbushSightReuseActive()&&SV_MapMode();
		
    sector = actor->subsector->sector;
	
    c = 0;
    stop = (actor->lastlook-1)&3;
	
    for ( ; ; actor->lastlook = (actor->lastlook+1)&3 )
    {
	if (!playeringame[actor->lastlook])
	    continue;
			
	if (c++ == 2
	    || actor->lastlook == stop)
	{
	    // done looking
	    return false;	
	}
	
	player = &players[actor->lastlook];

	if (player->health <= 0)
	    continue;		// dead

	if (P_Unseen (player->mo) || P_StealthBlocks(player->mo))
	    continue;

        // Range always applies to new visual targets, including reacquisition.
        // The optional scheduler still runs only on the original idle paths.
        if(deferred ? !smartVisual(actor,player->mo,deferred) :
                      !P_SmartAIVisualRange(actor,player->mo))continue;
        if(earlyFacing&&P_LookBehind(actor,player->mo,true))continue;
	if (!P_AISight (actor, player->mo,WA_PLAYERS,previous))
	    continue;		// out of sight
			
	if (!allaround&&P_LookBehind(actor,player->mo,false))
	    continue; // Original facing and melee-range test.

	actor->target = player->mo;
	return true;
    }

    return false;
}

static boolean P_LookForPlayersChecked(mobj_t *actor,boolean allaround,const look_sight_t *previous,int *deferred) {
#ifdef DOOM_MONSTER_PROFILING
    MP_Scope scope={0};if(mp_enabled)scope=MP_Begin(MP_PLAYERS);
#endif
    boolean result=P_LookForPlayersImpl(actor,allaround,previous,deferred);
#ifdef DOOM_MONSTER_PROFILING
    if(scope.active){if(result)MP_Count(MP_ACQUIRED,1);MP_End(scope);}
#endif
    return result;
}
boolean P_LookForPlayers(mobj_t *actor,boolean allaround) {return P_LookForPlayersChecked(actor,allaround,NULL,NULL);}


//
// A_KeenDie
// DOOM II special, map 32.
// Uses special tag 666.
//
void A_KeenDie (mobj_t* mo)
{
    thinker_t*	th;
    mobj_t*	mo2;
    line_t	junk;

    A_Fall (mo);
    
    // scan the remaining thinkers
    // to see if all Keens are dead
    for (th = thinkercap.next ; th != &thinkercap ; th=th->next)
    {
	if (th->function.acp1 != (actionf_p1)P_MobjThinker)
	    continue;

	mo2 = (mobj_t *)th;
	if (mo2 != mo
	    && mo2->type == mo->type
	    && mo2->health > 0)
	{
	    // other Keen not dead
	    return;		
	}
    }

    junk.tag = 666;
    EV_DoDoor(&junk,open);
}


//
// ACTION ROUTINES
//

//
// A_Look
// Stay in state until a player is sighted.
//
static void P_LookAction(mobj_t* actor);
static void P_WakeSeenTarget(mobj_t *actor,int soundWake);
static void A_LookTraceBody(mobj_t* actor);
void A_Look(mobj_t *actor) {
    uint64_t hf_token=HFPerf_BeginDetail(HFPerf_AI);
    A_LookTraceBody(actor);
    HFPerf_End(hf_token);
}
static void A_LookTraceBody(mobj_t* actor)
{
    if(P_AbyssalModuleChase(actor)||P_AbyssalHolding(actor))return;
    hazardEscape(actor);
    WA_LookBegin(actor);
#ifdef DOOM_MONSTER_PROFILING
    MP_Scope scope={0};if(mp_enabled)scope=MP_Begin(MP_LOOK);
#endif
    P_LookAction(actor);
#ifdef DOOM_MONSTER_PROFILING
    if(scope.active)MP_End(scope);
#endif
    WA_LookEnd();
    P_PatrolIdle(actor);
}
static mobj_t *P_FlashlightAwarenessTarget(mobj_t *actor,const look_sight_t *previous,look_sight_t *failed,int *deferred)
{
    player_t *player;
    mobj_t *target;
    if (!R_FlashlightIlluminates || !actor || !actor->info || actor->health<=0 || actor->player ||
        !(actor->flags&MF_SHOOTABLE) || !actor->info->seestate ||
        (!(actor->flags&MF_COUNTKILL) && actor->type!=MT_SKULL) ||
        netgame || deathmatch || demoplayback || demorecording ||
        consoleplayer<0 || consoleplayer>=MAXPLAYERS || !playeringame[consoleplayer]) return NULL;
    player=&players[consoleplayer];target=player->mo;
    if(player->playerstate!=PST_LIVE || player->health<=0 || !target || target->health<=0 ||
       !(target->flags&MF_SHOOTABLE) || P_Unseen(target))return NULL;
    if(!smartVisual(actor,target,deferred))return NULL;
    if(!R_FlashlightIlluminates(actor))return NULL;
    if(!P_AISight(actor,target,WA_PLAYERS,previous)){
        if(P_AmbushSightReuseActive())P_RememberFalse(failed,actor,target);
        return NULL;
    }
    return target;
}

static void P_LookAction (mobj_t* actor)
{
    if(P_HellfireBlind(actor))return;
    if(P_WeakpointBlind(actor)){
        if(actor->info->seestate&&actor->state!=&states[actor->info->seestate])P_SetMobjState(actor,(statenum_t)actor->info->seestate);
        return;
    }
    if(P_AbyssalFurious(actor)){
        P_AbyssalFuryTarget(actor);
        if(actor->target&&actor->info->seestate)P_SetMobjState(actor,(statenum_t)actor->info->seestate);
        return;
    }
    if(P_WeakpointEyeRage(actor)){
        P_WeakpointFrenzyTarget(actor);
        if(actor->target&&actor->info->seestate&&actor->state!=&states[actor->info->seestate])P_SetMobjState(actor,(statenum_t)actor->info->seestate);
        return;
    }
    mobj_t*	targ;
    look_sight_t failed={0};
    const look_sight_t *previous=NULL;
    int soundWake=0, deferred=0;
	
    actor->threshold = 0;	// any shot will wake up
    targ = actor->subsector->sector->soundtarget;

    if (targ
	&& (targ->flags & MF_SHOOTABLE)
	&& !P_Unseen (targ) && !P_StealthBlocks(targ) )
    {
        // Ordinary hearing is not visual acquisition. Ambush actors need
        // actual LOS, so reject distant players before assigning or tracing.
        if (!(actor->flags & MF_AMBUSH)){
            actor->target=targ;
            soundWake=1;P_SwarmSoundWake();goto seeyou;
        }
        if(P_SmartAIVisualRange(actor,targ)){
            actor->target=targ;
            if(P_AISight(actor,targ,WA_AMBUSH,NULL))
                {soundWake=1;P_SwarmSoundWake();goto seeyou;}
            if(P_AmbushSightReuseActive()){P_RememberFalse(&failed,actor,targ);previous=&failed;}
        }
    }
	
	
    {
        mobj_t *flashlightTarget=P_FlashlightAwarenessTarget(actor,previous,&failed,&deferred);
        if(failed.actor)previous=&failed;
        if(flashlightTarget){actor->target=flashlightTarget;P_SwarmForget(actor);goto seeyou;}
    }
    if(P_SwarmIdleSkip(actor))return;
    {int previousLook=actor->lastlook;
    if (!P_LookForPlayersChecked (actor, false,previous,&deferred) ){
        if(!deferred)P_SwarmIdleNegative(actor,previousLook);return;
    }}
		
    // go into chase state
  seeyou:
    P_WakeSeenTarget(actor,soundWake);
}

// Shared wake transition: preserve the usual sight sound, state action,
// and profiling for both normal acquisition and witnessed attacks.
static void P_WakeSeenTarget(mobj_t *actor,int soundWake)
{
    P_PatrolRetire(actor);
    if (actor->info->seesound)
    {
	int		sound;
		
	switch (actor->info->seesound)
	{
	  case sfx_posit1:
	  case sfx_posit2:
	  case sfx_posit3:
	    sound = sfx_posit1+P_Random()%3;
	    break;

	  case sfx_bgsit1:
	  case sfx_bgsit2:
	    sound = sfx_bgsit1+P_Random()%2;
	    break;

	  default:
	    sound = actor->info->seesound;
	    break;
	}

	if (actor->type==MT_SPIDER
	    || actor->type == MT_CYBORG)
	{
	    // full volume
	    S_StartSound (NULL, sound);
	}
	else
	    S_StartSound (actor, sound);
    }

    MP_COUNT(MP_ACTIVATED,1);
    WA_Transition(actor,soundWake);
    P_SetMobjState (actor, actor->info->seestate);
}

/* Walking guards reuse exactly the native acquisition rules, without the
 * idle hazard escape movement or recursively starting another patrol. */
static void P_PatrolAwareness(mobj_t *actor)
{
    WA_LookBegin(actor);
#ifdef DOOM_MONSTER_PROFILING
    MP_Scope scope={0};if(mp_enabled)scope=MP_Begin(MP_LOOK);
#endif
    P_LookAction(actor);
#ifdef DOOM_MONSTER_PROFILING
    if(scope.active)MP_End(scope);
#endif
    WA_LookEnd();
}
void A_Chase(mobj_t *actor);
#include "p_patrol.inc"

// A witnessed attack is an event, not a persistent loss of invisibility.
// Use the engine's existing sight test, including its REJECT fast path and
// solid-map handling. Noise lets witnesses turn toward the player, so this
// deliberately ignores facing (but never ignores blocking geometry).
static void P_RevealStealthAttack(mobj_t *target)
{
    if (!target->subsector || !target->subsector->sector || target->health <= 0 ||
        !(target->flags & MF_SHOOTABLE) || target->player->playerstate != PST_LIVE)
        return;

    // P_SetMobjState can execute a chase action and append new thinkers.
    // Scan only the thinkers present when the attack was announced. Removal
    // is deferred by P_RemoveThinker; skip any actor marked for removal.
    thinker_t *end = thinkercap.prev;
    for (thinker_t *th = thinkercap.next; th != &thinkercap; ) {
        thinker_t *next = th->next;
        if (th->function.acp1 == (actionf_p1)P_MobjThinker) {
            mobj_t *actor = (mobj_t *)th;
            if (actor != target && !actor->player && actor->health > 0 &&
                (actor->flags & MF_SHOOTABLE) &&
                ((actor->flags & MF_COUNTKILL) || actor->type == MT_SKULL) &&
                !(actor->flags & (MF_CORPSE | MF_MISSILE | MF_SKULLFLY)) &&
                actor->info && actor->info->seestate && actor->state &&
                (actor->state->action.acp1 == (actionf_p1)A_Look || P_PatrolWalking(actor)) &&
                actor->subsector && actor->subsector->sector &&
                // Idle states can retain a stale target pointer. Do not
                // dereference it here; respect an active target lock.
                (!actor->target || actor->target == target || !actor->threshold) &&
                !P_WeakpointBlind(actor) && !P_WeakpointEyeRage(actor) &&
                P_SmartAIVisualRange(actor,target)) {
                WA_LookBegin(actor);
                if (P_AISight(actor,target,WA_PLAYERS,NULL)) {
                    actor->target = target;
                    actor->threshold = 0;
                    P_SwarmForget(actor);
                    P_SwarmSoundWake();
                    P_WakeSeenTarget(actor,1);
                }
                WA_LookEnd();
            }
        }
        if (th == end || target->health <= 0 || !(target->flags & MF_SHOOTABLE))
            break;
        th = next;
    }
}


//
// A_Chase
// Actor has a melee attack,
// so it tries to close as fast as possible
//
#ifdef DOOM_MONSTER_PROFILING
void A_Chase_mp_body(mobj_t* actor);
void A_Chase(mobj_t* actor) { if(!mp_enabled){A_Chase_mp_body(actor);return;}MP_Scope scope={0};if(mp_enabled)scope=MP_Begin(MP_CHASE);A_Chase_mp_body(actor);if(scope.active)MP_End(scope); }
#endif
static void A_ChaseTraceBody(mobj_t* actor);
void MP_BODY(A_Chase) (mobj_t*	actor)
{
    uint64_t hf_token=HFPerf_BeginDetail(HFPerf_AI);
    A_ChaseTraceBody(actor);
    HFPerf_End(hf_token);
}
static void A_ChaseTraceBody(mobj_t* actor)
{
    if(P_AbyssalModuleChase(actor)||P_AbyssalHolding(actor))return;
    if(P_HellfireBlind(actor)){
        if(actor->target&&actor->target->health>0&&actor->info->meleestate&&P_CheckMeleeRange(actor)){P_SetMobjState(actor,actor->info->meleestate);return;}
        if(actor->movedir!=DI_NODIR)P_Move(actor);
        return;
    }
    if(P_WeakpointBlind(actor)){
        if(P_WeakpointFeedingChase(actor))return;
        actor->target=NULL;actor->threshold=0;
        if(P_WeakpointBlindFireDue(actor)&&actor->info->missilestate){P_SetMobjState(actor,(statenum_t)actor->info->missilestate);return;}
        if(actor->movedir==DI_NODIR||--actor->movecount<0||!P_Move(actor)){
            actor->movedir=P_Random()&7;actor->movecount=P_Random()&15;
        }
        actor->angle=(angle_t)actor->movedir*ANG45;return;
    }
    P_WeakpointFrenzyTarget(actor);
    P_AbyssalFuryTarget(actor);
    if(P_WeakpointEyeRage(actor)&&!actor->target)return;
    if(P_WeakpointFeedingChase(actor))return;
    int		delta;

    if (actor->reactiontime)
	actor->reactiontime--;
				

    // modify target threshold
    if  (actor->threshold)
    {
	if (!actor->target
	    || actor->target->health <= 0)
	{
	    actor->threshold = 0;
	}
	else
	    actor->threshold--;
    }
    
    // turn towards movement direction if not there yet
    if (actor->movedir < 8)
    {
	actor->angle &= (7<<29);
	delta = actor->angle - (actor->movedir << 29);
	
	if (delta > 0)
	    actor->angle -= ANG90/2;
	else if (delta < 0)
	    actor->angle += ANG90/2;
    }

    // forget a player who turned on "no target"
    if (P_Unseen (actor->target))
	actor->target = NULL;

    if (!actor->target
	|| !(actor->target->flags&MF_SHOOTABLE))
    {
        if(smartLimiter)P_SmartAIForget(actor);
	// look for a new target
	if (P_LookForPlayers(actor,true))
	    return; 	// got a new target
	
	P_SetMobjState (actor, actor->info->spawnstate);
	return;
    }
    
    if(hazardEscape(actor))return;
    /* Only the optional large-map policy can hold normal ranged chase.
       Keep target and native state; no thinkers, physics or sound wakes skipped. */
    if(smartLimiter&&!P_AbyssalFurious(actor)&&!P_WeakpointFrenzied(actor)&&!P_WeakpointEyeRage(actor)&&smartGroupWait(actor)){
        actor->movedir=DI_NODIR;return;
    }
    if(P_TacticsMove(actor))return;
    if(P_AggressiveManeuver(actor))return;
    int woundedAttack=P_WeakpointBleedOpportunity(actor);

    // do not attack twice in a row
    if ((actor->flags & MF_JUSTATTACKED) && !P_AggressiveEnabled() && !P_TacticsCanFire(actor) && !woundedAttack && !P_AbyssalFurious(actor))
    {
	actor->flags &= ~MF_JUSTATTACKED;
	if (gameskill != sk_nightmare && !fastparm)
	    P_NewChaseDir (actor);
	return;
    }
    
    // check for melee attack
    if (actor->info->meleestate
	&& P_CheckMeleeRange (actor))
    {
	if (actor->info->attacksound)
	    S_StartSound (actor, actor->info->attacksound);

	P_SetMobjState (actor, actor->info->meleestate);
	return;
    }
    
    // check for missile attack
    if (actor->info->missilestate && P_AbyssalMarineCanAttack(actor))
    {
	if (!P_AggressiveEnabled() && !P_TacticsCanFire(actor) && gameskill < sk_nightmare
	    && !fastparm && actor->movecount && !woundedAttack && !P_AbyssalFurious(actor) && !P_AbyssalReplacement(actor))
	{
	    goto nomissile;
	}
	
	if (!P_CheckMissileRange (actor))
	    goto nomissile;

        if (P_ImpFireballBlocked(actor))
            goto nomissile;
	
        if(smartLimiter&&!P_AbyssalFurious(actor)&&!P_WeakpointFrenzied(actor)&&!P_WeakpointEyeRage(actor)&&!smartGroupStart(actor))goto nomissile;
	P_AggressiveStartAttack(actor);
	P_SetMobjState (actor, actor->info->missilestate);
	actor->flags |= MF_JUSTATTACKED;
	return;
    }

    // ?
  nomissile:
    // possibly choose another target
    if (netgame
	&& !actor->threshold
	&& !P_CheckSight (actor, actor->target) )
    {
	if (P_LookForPlayers(actor,true))
	    return;	// got a new target
    }
    
    // chase towards player
    if(actor->movecount>0 && (unsigned)actor->movedir<8 && hazardMover(actor) &&
       P_HazardAvoidanceChance(actor)>0 && hazardStep(actor,actor->movedir)>0 &&
       P_HazardBoundaryDue(actor)) {
        P_NewChaseDir(actor);
        return;
    }
    if (!P_TacticsHold(actor) && !P_PersistentPursuit(actor) && (--actor->movecount<0
	|| !P_Move (actor)))
    {
	P_NewChaseDir (actor);
    }
    
    // make active sound
    if (actor->info->activesound
	&& P_Random () < 3)
    {
	S_StartSound (actor, actor->info->activesound);
    }
}


//
// A_FaceTarget
//
void A_FaceTarget (mobj_t* actor)
{	
    if (!actor->target)
	return;
    
    mobj_t aim;
    if(P_TacticsAim(actor,&aim)||P_AggressiveBarrageAim(actor,&aim)){actor->angle=R_PointToAngle2(actor->x,actor->y,aim.x,aim.y);return;}
    actor->flags &= ~MF_AMBUSH;
	
    actor->angle = R_PointToAngle2 (actor->x,
				    actor->y,
				    actor->target->x,
				    actor->target->y);
    
    if (actor->target->flags & MF_SHADOW)
	actor->angle += (P_Random()-P_Random())<<21;
}


//
// A_PosAttack
//
void A_PosAttack (mobj_t* actor)
{
    int		angle;
    int		damage;
    int		slope;
	
    if (!actor->target)
	return;
		
    P_AggressiveShotBegin(actor);
    A_FaceTarget (actor);
    if (R_MuzzleFlash) R_MuzzleFlash(actor, wp_pistol, -1);
    angle = actor->angle;
    slope = P_AimLineAttack (actor, angle, MISSILERANGE);
    slope = P_TacticsHitscanSlope(actor,slope);

    S_StartSound (actor, sfx_pistol);
    angle += (P_Random()-P_Random())<<20;
    damage = ((P_Random()%5)+1)*3;
    P_LineAttack (actor, angle, MISSILERANGE, slope, damage);
    P_AggressiveShotEnd(actor);
    P_PhotoEvent(1,actor);
    P_TacticsFired(actor);
}

void A_SPosAttack (mobj_t* actor)
{
    if(P_AbyssalId(actor)==ABYSSAL_DEMON_MARINE){if(actor->target)A_FaceTarget(actor);P_AbyssalMarineAttack(actor);return;}
    int		i;
    int		angle;
    int		bangle;
    int		damage;
    int		slope;
	
    if (!actor->target)
	return;

    S_StartSound (actor, sfx_shotgn);
    P_AggressiveShotBegin(actor);
    A_FaceTarget (actor);
    if (R_MuzzleFlash) R_MuzzleFlash(actor, wp_shotgun, -1);
    bangle = actor->angle;
    slope = P_AimLineAttack (actor, bangle, MISSILERANGE);
    slope = P_TacticsHitscanSlope(actor,slope);

    for (i=0 ; i<3 ; i++)
    {
	angle = bangle + ((P_Random()-P_Random())<<20);
	damage = ((P_Random()%5)+1)*3;
	P_LineAttack (actor, angle, MISSILERANGE, slope, damage);
    }
    P_AggressiveShotEnd(actor);
    P_PhotoEvent(1,actor);
    P_TacticsFired(actor);
}

void A_CPosAttack (mobj_t* actor)
{
    int		angle;
    int		bangle;
    int		damage;
    int		slope;
	
    if (!actor->target)
	return;

    S_StartSound (actor, sfx_shotgn);
    P_AggressiveShotBegin(actor);
    A_FaceTarget (actor);
    if (R_MuzzleFlash) R_MuzzleFlash(actor, wp_chaingun, -1);
    bangle = actor->angle;
    slope = P_AimLineAttack (actor, bangle, MISSILERANGE);
    slope = P_TacticsHitscanSlope(actor,slope);

    angle = bangle + ((P_Random()-P_Random())<<20);
    damage = ((P_Random()%5)+1)*3;
    P_LineAttack (actor, angle, MISSILERANGE, slope, damage);
    P_AggressiveShotEnd(actor);
    P_PhotoEvent(1,actor);
    P_TacticsFired(actor);
}

void A_CPosRefire (mobj_t* actor)
{	
    if(P_TacticsEnabled()&&(actor->type==MT_SPIDER||actor->type==MT_BABY)){
        if(!P_TacticsCanFire(actor))P_SetMobjState(actor,actor->info->seestate);
        return;
    }
    if(P_AggressiveEnabled()){
        if(!P_AggressiveCanFire(actor))P_SetMobjState(actor,actor->info->seestate);
        return;
    }
    // keep firing unless target got out of sight
    A_FaceTarget (actor);

    if (P_Random () < 40)
	return;

    if (!actor->target
	|| actor->target->health <= 0
	|| !P_CheckSight (actor, actor->target) )
    {
	P_SetMobjState (actor, actor->info->seestate);
    }
}


void A_SpidRefire (mobj_t* actor)
{	
    // keep firing unless target got out of sight
    if(P_TacticsEnabled()&&(actor->type==MT_SPIDER||actor->type==MT_BABY)){
        if(!P_TacticsCanFire(actor))P_SetMobjState(actor,actor->info->seestate);
        return;
    }
    if(P_AggressiveEnabled()){
        if(!P_AggressiveCanFire(actor))P_SetMobjState(actor,actor->info->seestate);
        return;
    }
    A_FaceTarget (actor);

    if (P_Random () < 10)
	return;

    if (!actor->target
	|| actor->target->health <= 0
	|| !P_CheckSight (actor, actor->target) )
    {
	P_SetMobjState (actor, actor->info->seestate);
    }
}

void A_BspiAttack (mobj_t *actor)
{	
    if (!actor->target)
	return;
		
    A_FaceTarget (actor);

    // launch a missile
    P_SpawnMissile (actor, actor->target, MT_ARACHPLAZ);
}


//
// A_TroopAttack
//
void A_TroopAttack (mobj_t* actor)
{
    if(P_AbyssalModuleAttack(actor))return;
    int		damage;
	
    if (!actor->target)
	return;
		
    A_FaceTarget (actor);
    if (P_CheckMeleeRange (actor))
    {
	S_StartSound (actor, sfx_claw);
	damage = (P_Random()%8+1)*3;
	P_DamageMobj (actor->target, actor, actor, damage);
	return;
    }

    
    // Revalidate after the attack animation; melee has already been handled.
    if (!P_ImpFireballBlocked(actor))
        P_SpawnMissile (actor, actor->target, MT_TROOPSHOT);
}


void A_SargAttack (mobj_t* actor)
{
    if(P_AbyssalModuleAttack(actor))return;
    if(P_WeakpointFeedingAttack(actor))return;
    int		damage;

    if (!actor->target)
	return;
		
    A_FaceTarget (actor);
    if (P_CheckMeleeRange (actor))
    {
	damage = ((P_Random()%10)+1)*4;
	P_DamageMobj (actor->target, actor, actor, damage);
    }
}

void A_HeadAttack (mobj_t* actor)
{
    if(P_AbyssalModuleAttack(actor))return;
    if(P_WeakpointFeedingAttack(actor))return;
    if(P_WeakpointBlind(actor)){
        angle_t yaw;fixed_t slope;P_WeakpointBlindAim(actor,&yaw,&slope);
        P_SpawnMissileDirectional(actor,MT_HEADSHOT,yaw,slope);return;
    }
    int		damage;
	
    if (!actor->target)
	return;
		
    A_FaceTarget (actor);
    if (P_CheckMeleeRange (actor))
    {
	damage = (P_Random()%6+1)*10;
	P_DamageMobj (actor->target, actor, actor, damage);
	return;
    }
    
    // launch a missile
    P_SpawnMissile (actor, actor->target, MT_HEADSHOT);
}

void A_CyberAttack (mobj_t* actor)
{	
    if (!actor->target)
	return;
		
    P_WeakpointAttackBegin(actor);
    A_FaceTarget (actor);
    P_SpawnMissile (actor, actor->target, MT_ROCKET);
    P_WeakpointAttackEnd(actor);
}


void A_BruisAttack (mobj_t* actor)
{
    if(P_AbyssalModuleAttack(actor))return;
    int		damage;
	
    if (!actor->target)
	return;
		
    if (P_CheckMeleeRange (actor))
    {
	S_StartSound (actor, sfx_claw);
	damage = (P_Random()%8+1)*10;
	P_DamageMobj (actor->target, actor, actor, damage);
	return;
    }
    
    // launch a missile
    P_SpawnMissile (actor, actor->target, MT_BRUISERSHOT);
}


//
// A_SkelMissile
//
void A_SkelMissile (mobj_t* actor)
{
    if(P_AbyssalId(actor)==ABYSSAL_HELL_REVENANT){if(actor->target)A_FaceTarget(actor);P_AbyssalHellAttack(actor);return;}	
    mobj_t*	mo;
	
    if (!actor->target)
	return;
		
    A_FaceTarget (actor);
    actor->z += 16*FRACUNIT;	// so missile spawns higher
    mo = P_SpawnMissile (actor, actor->target, MT_TRACER);
    actor->z -= 16*FRACUNIT;	// back to normal

    mo->x += mo->momx;
    mo->y += mo->momy;
    mo->tracer = actor->target;
}

int	TRACEANGLE = 0xc000000;

void A_Tracer (mobj_t* actor)
{
    angle_t	exact;
    fixed_t	dist;
    fixed_t	slope;
    mobj_t*	dest;
    mobj_t*	th;
		
    if (gametic & 3)
	return;
    
    // spawn a puff of smoke behind the rocket		
    P_SpawnPuff (actor->x, actor->y, actor->z);
	
    th = P_SpawnMobj (actor->x-actor->momx,
		      actor->y-actor->momy,
		      actor->z, MT_SMOKE);
    
    th->momz = FRACUNIT;
    th->tics -= P_Random()&3;
    if (th->tics < 1)
	th->tics = 1;
    
    // adjust direction
    dest = actor->tracer;
	
    if (!dest || dest->health <= 0)
	return;
    
    // change angle	
    exact = R_PointToAngle2 (actor->x,
			     actor->y,
			     dest->x,
			     dest->y);

    if (exact != actor->angle)
    {
	if (exact - actor->angle > 0x80000000)
	{
	    actor->angle -= TRACEANGLE;
	    if (exact - actor->angle < 0x80000000)
		actor->angle = exact;
	}
	else
	{
	    actor->angle += TRACEANGLE;
	    if (exact - actor->angle > 0x80000000)
		actor->angle = exact;
	}
    }
	
    exact = actor->angle>>ANGLETOFINESHIFT;
    actor->momx = FixedMul (actor->info->speed, finecosine[exact]);
    actor->momy = FixedMul (actor->info->speed, finesine[exact]);
    
    // change slope
    dist = P_AproxDistance (dest->x - actor->x,
			    dest->y - actor->y);
    
    dist = dist / actor->info->speed;

    if (dist < 1)
	dist = 1;
    slope = (dest->z+40*FRACUNIT - actor->z) / dist;

    if (slope < actor->momz)
	actor->momz -= FRACUNIT/8;
    else
	actor->momz += FRACUNIT/8;
}


void A_SkelWhoosh (mobj_t*	actor)
{
    if (!actor->target)
	return;
    A_FaceTarget (actor);
    S_StartSound (actor,sfx_skeswg);
}

void A_SkelFist (mobj_t*	actor)
{
    int		damage;

    if (!actor->target)
	return;
		
    A_FaceTarget (actor);
	
    if (P_CheckMeleeRange (actor))
    {
	damage = ((P_Random()%10)+1)*6;
	S_StartSound (actor, sfx_skepch);
	P_DamageMobj (actor->target, actor, actor, damage);
    }
}



//
// PIT_VileCheck
// Detect a corpse that could be raised.
//
mobj_t*		corpsehit;
mobj_t*		vileobj;
fixed_t		viletryx;
fixed_t		viletryy;

boolean PIT_VileCheck (mobj_t*	thing)
{
    int		maxdist;
    boolean	check;
	
    if (!(thing->flags & MF_CORPSE) || P_HazardAcidCorpse(thing) || P_WcfEnergyDissolving(thing))
	return true;	// not a monster
    
    if (thing->tics != -1)
	return true;	// not lying still yet
    
    if (P_AbyssalId(thing)||P_AbyssalSummoned(thing)||thing->info->raisestate == S_NULL)
	return true;	// monster doesn't have a raise state
    
    maxdist = thing->info->radius + mobjinfo[MT_VILE].radius;
	
    if ( abs(thing->x - viletryx) > maxdist
	 || abs(thing->y - viletryy) > maxdist )
	return true;		// not actually touching
		
    corpsehit = thing;
    corpsehit->momx = corpsehit->momy = 0;
    corpsehit->height <<= 2;
    check = P_CheckPosition (corpsehit, corpsehit->x, corpsehit->y);
    corpsehit->height >>= 2;

    if (!check)
	return true;		// doesn't fit here
		
    return false;		// got one, so stop checking
}



//
// A_VileChase
// Check for ressurecting a body
//
void A_VileChase (mobj_t* actor)
{
    int			xl;
    int			xh;
    int			yl;
    int			yh;
    
    int			bx;
    int			by;

    mobj_t*		temp;
	
    if(P_AbyssalId(actor)==ABYSSAL_GHOUL) {
        if(!P_AbyssalGhoulChase(actor))A_Chase(actor);
        return;
    }
    if (actor->movedir != DI_NODIR)
    {
	// check for corpses to raise
	viletryx =
	    actor->x + FixedMul(P_FluidMoveSpeed(actor),xspeed[actor->movedir]);
	viletryy =
	    actor->y + FixedMul(P_FluidMoveSpeed(actor),yspeed[actor->movedir]);

	xl = (viletryx - bmaporgx - MAXRADIUS*2)>>MAPBLOCKSHIFT;
	xh = (viletryx - bmaporgx + MAXRADIUS*2)>>MAPBLOCKSHIFT;
	yl = (viletryy - bmaporgy - MAXRADIUS*2)>>MAPBLOCKSHIFT;
	yh = (viletryy - bmaporgy + MAXRADIUS*2)>>MAPBLOCKSHIFT;
	
	vileobj = actor;
	for (bx=xl ; bx<=xh ; bx++)
	{
	    for (by=yl ; by<=yh ; by++)
	    {
		// Call PIT_VileCheck to check
		// whether object is a corpse
		// that canbe raised.
		if (!P_BlockThingsIterator(bx,by,PIT_VileCheck))
		{
		    // got one!
		    temp = actor->target;
		    actor->target = corpsehit;
		    A_FaceTarget (actor);
		    actor->target = temp;
					
		    P_SetMobjState (actor, S_VILE_HEAL1);
		    P_AbyssalRaiseCorpse(corpsehit);

		    return;
		}
	    }
	}
    }

    // Return to normal attack.
    A_Chase (actor);
}


//
// A_VileStart
//
void A_VileStart (mobj_t* actor)
{
    S_StartSound (actor, sfx_vilatk);
}


//
// A_Fire
// Keep fire in front of player unless out of sight
//
void A_Fire (mobj_t* actor);

void A_StartFire (mobj_t* actor)
{
    S_StartSound(actor,sfx_flamst);
    A_Fire(actor);
}

void A_FireCrackle (mobj_t* actor)
{
    S_StartSound(actor,sfx_flame);
    A_Fire(actor);
}

void A_Fire (mobj_t* actor)
{
    mobj_t*	dest;
    unsigned	an;
		
    dest = actor->tracer;
    if (!dest)
	return;
		
    // don't move it if the vile lost sight
    if (!P_CheckSight (actor->target, dest) )
	return;

    an = dest->angle >> ANGLETOFINESHIFT;

    P_UnsetThingPosition (actor);
    actor->x = dest->x + FixedMul (24*FRACUNIT, finecosine[an]);
    actor->y = dest->y + FixedMul (24*FRACUNIT, finesine[an]);
    actor->z = dest->z;
    P_SetThingPosition (actor);
}



//
// A_VileTarget
// Spawn the hellfire
//
void A_VileTarget (mobj_t*	actor)
{
    mobj_t*	fog;
	
    if (!actor->target)
	return;

    A_FaceTarget (actor);

    fog = P_SpawnMobj (actor->target->x,
		       actor->target->y,
		       actor->target->z, MT_FIRE);
    
    actor->tracer = fog;
    P_AbyssalGhoulFire(actor,fog);
    fog->target = actor;
    fog->tracer = actor->target;
    A_Fire (fog);
}




//
// A_VileAttack
//
void A_VileAttack (mobj_t* actor)
{	
    mobj_t*	fire;
    int		an;
	
    if (!actor->target)
	return;
    
    A_FaceTarget (actor);

    if (!P_CheckSight (actor, actor->target) )
	return;

    S_StartSound (actor, sfx_barexp);
    P_CombatFireBegin(actor,actor->tracer);
    P_DamageMobj (actor->target, actor, actor, 20);
    actor->target->momz = 1000*FRACUNIT/actor->target->info->mass;
	
    an = actor->angle >> ANGLETOFINESHIFT;

    fire = actor->tracer;

    if (!fire){P_CombatFireEnd();return;}
		
    // move the fire between the vile and the player
    fire->x = actor->target->x - FixedMul (24*FRACUNIT, finecosine[an]);
    fire->y = actor->target->y - FixedMul (24*FRACUNIT, finesine[an]);	
    P_RadiusAttack (fire, actor, 70 );
    P_CombatFireEnd();
    if (R_VileImpact)
        R_VileImpact(fire->x,fire->y,fire->z);
}




//
// Mancubus attack,
// firing three missiles (bruisers)
// in three different directions?
// Doesn't look like it. 
//
#define FATSPREAD (P_TacticsFatSpread(actor))

void A_FatRaise (mobj_t *actor)
{
    A_FaceTarget (actor);
    S_StartSound (actor, sfx_manatk);
}


void A_FatAttack1 (mobj_t* actor)
{
    mobj_t*	mo;
    int		an;
	
    P_WeakpointAttackBegin(actor);
    A_FaceTarget (actor);
    // Change direction  to ...
    actor->angle += FATSPREAD;
    P_SpawnMissile (actor, actor->target, MT_FATSHOT);

    mo = P_SpawnMissile (actor, actor->target, MT_FATSHOT);
    mo->angle += FATSPREAD;
    an = mo->angle >> ANGLETOFINESHIFT;
    mo->momx = FixedMul (mo->info->speed, finecosine[an]);
    mo->momy = FixedMul (mo->info->speed, finesine[an]);
    P_WeakpointAttackEnd(actor);
}

void A_FatAttack2 (mobj_t* actor)
{
    mobj_t*	mo;
    int		an;

    P_WeakpointAttackBegin(actor);
    A_FaceTarget (actor);
    // Now here choose opposite deviation.
    actor->angle -= FATSPREAD;
    P_SpawnMissile (actor, actor->target, MT_FATSHOT);

    mo = P_SpawnMissile (actor, actor->target, MT_FATSHOT);
    mo->angle -= FATSPREAD*2;
    an = mo->angle >> ANGLETOFINESHIFT;
    mo->momx = FixedMul (mo->info->speed, finecosine[an]);
    mo->momy = FixedMul (mo->info->speed, finesine[an]);
    P_WeakpointAttackEnd(actor);
}

void A_FatAttack3 (mobj_t*	actor)
{
    mobj_t*	mo;
    int		an;

    P_WeakpointAttackBegin(actor);
    A_FaceTarget (actor);
    
    mo = P_SpawnMissile (actor, actor->target, MT_FATSHOT);
    mo->angle -= FATSPREAD/2;
    an = mo->angle >> ANGLETOFINESHIFT;
    mo->momx = FixedMul (mo->info->speed, finecosine[an]);
    mo->momy = FixedMul (mo->info->speed, finesine[an]);

    mo = P_SpawnMissile (actor, actor->target, MT_FATSHOT);
    mo->angle += FATSPREAD/2;
    an = mo->angle >> ANGLETOFINESHIFT;
    mo->momx = FixedMul (mo->info->speed, finecosine[an]);
    mo->momy = FixedMul (mo->info->speed, finesine[an]);
    P_WeakpointAttackEnd(actor);
}


//
// SkullAttack
// Fly at the player like a missile.
//
#define	SKULLSPEED		(20*FRACUNIT)

void A_SkullAttack (mobj_t* actor)
{
    mobj_t*		dest;
    angle_t		an;
    int			dist;

    if (!actor->target)
	return;
		
    if(P_TacticsAttackBlocked(actor)){P_SetMobjState(actor,actor->info->seestate);return;}
    if(P_AbyssalBloodAttack(actor)) { P_SetMobjState(actor,actor->info->seestate); return; }
    const fixed_t chargeSpeed=P_AbyssalId(actor)==ABYSSAL_BLOODY_LOST_SOUL?26*FRACUNIT:SKULLSPEED;
    dest = actor->target;	
    actor->flags |= MF_SKULLFLY;

    S_StartSound (actor, actor->info->attacksound);
    A_FaceTarget (actor);
    an = actor->angle >> ANGLETOFINESHIFT;
    actor->momx = FixedMul (chargeSpeed, finecosine[an]);
    actor->momy = FixedMul (chargeSpeed, finesine[an]);
    dist = P_AproxDistance (dest->x - actor->x, dest->y - actor->y);
    dist = dist / chargeSpeed;
    
    if (dist < 1)
	dist = 1;
    actor->momz = (dest->z+(dest->height>>1) - actor->z) / dist;
}


//
// A_PainShootSkull
// Spawn a lost soul and launch it at the target
//
static void
P_PainShootSkullCore
( mobj_t*	actor,
  angle_t	angle,int blind,fixed_t slope )
{
    fixed_t	x;
    fixed_t	y;
    fixed_t	z;
    
    mobj_t*	newmobj;
    angle_t	an;
    int		prestep;
    int		count;
    thinker_t*	currentthinker;

    // count total number of skull currently on the level
    count = 0;

    currentthinker = thinkercap.next;
    while (currentthinker != &thinkercap)
    {
	if (   (currentthinker->function.acp1 == (actionf_p1)P_MobjThinker)
	    && ((mobj_t *)currentthinker)->type == MT_SKULL
            && !P_AbyssalId((mobj_t *)currentthinker))
	    count++;
	currentthinker = currentthinker->next;
    }

    // if there are allready 20 skulls on the level,
    // don't spit another one
    if (count > 20)
	return;


    // okay, there's playe for another one
    an = angle >> ANGLETOFINESHIFT;
    
    prestep =
	4*FRACUNIT
	+ 3*(actor->info->radius + mobjinfo[MT_SKULL].radius)/2;
    
    x = actor->x + FixedMul (prestep, finecosine[an]);
    y = actor->y + FixedMul (prestep, finesine[an]);
    z = actor->z + 8*FRACUNIT;
		
    newmobj = P_SpawnMobj (x , y, z, MT_SKULL);

    // Check for movements.
    if (!P_TryMove (newmobj, newmobj->x, newmobj->y))
    {
	// kill it immediately
	P_DamageMobj (newmobj,actor,actor,10000);	
	return;
    }
		
    if(blind){
        newmobj->target=NULL;newmobj->angle=angle;newmobj->flags|=MF_SKULLFLY;
        newmobj->momx=FixedMul(SKULLSPEED,finecosine[an]);newmobj->momy=FixedMul(SKULLSPEED,finesine[an]);newmobj->momz=FixedMul(SKULLSPEED,slope);
        if(newmobj->info->attacksound)S_StartSound(newmobj,newmobj->info->attacksound);
    }else{newmobj->target = actor->target;A_SkullAttack (newmobj);}
}

void A_PainShootSkull(mobj_t *actor,angle_t angle){P_PainShootSkullCore(actor,angle,0,0);}


//
// A_PainAttack
// Spawn a lost soul and launch it at the target
// 
void A_PainAttack (mobj_t* actor)
{
    if(P_WeakpointFeedingAttack(actor))return;
    if(P_WeakpointBlind(actor)){
        angle_t yaw;fixed_t slope;P_WeakpointBlindAim(actor,&yaw,&slope);P_PainShootSkullCore(actor,yaw,1,slope);return;
    }
    if (!actor->target)
	return;

    A_FaceTarget (actor);
    if(P_TacticsEnabled()&&P_TacticsMove(actor)){P_SetMobjState(actor,actor->info->seestate);return;}
    A_PainShootSkull (actor, actor->angle);
}


void A_PainDie (mobj_t* actor)
{
    A_Fall (actor);
    A_PainShootSkull (actor, actor->angle+ANG90);
    A_PainShootSkull (actor, actor->angle+ANG180);
    A_PainShootSkull (actor, actor->angle+ANG270);
}






void A_Scream (mobj_t* actor)
{
    int		sound;
	
    switch (actor->info->deathsound)
    {
      case 0:
	return;
		
      case sfx_podth1:
      case sfx_podth2:
      case sfx_podth3:
	sound = sfx_podth1 + P_Random ()%3;
	break;
		
      case sfx_bgdth1:
      case sfx_bgdth2:
	sound = sfx_bgdth1 + P_Random ()%2;
	break;
	
      default:
	sound = actor->info->deathsound;
	break;
    }

    // Check for bosses.
    if (actor->type==MT_SPIDER
	|| actor->type == MT_CYBORG)
    {
	// full volume
	S_StartSound (NULL, sound);
    }
    else
	S_StartSound (actor, sound);
}


void A_XScream (mobj_t* actor)
{
    S_StartSound (actor, sfx_slop);	
}

void A_Pain (mobj_t* actor)
{
    P_AbyssalModulePain(actor);
    if (actor->info->painsound)
	S_StartSound (actor, actor->info->painsound);	
}



void A_Fall (mobj_t *actor)
{
    // actor is on ground, it can be walked over
    actor->flags &= ~MF_SOLID;

    // So change this if corpse objects
    // are meant to be obstacles.
}


//
// A_Explode
//
void A_Explode (mobj_t* thingy)
{
    if(thingy->type==MT_BARREL){P_PhotoEvent(8,thingy);P_GlobalDigBarrelBlast(thingy);P_AcidBarrelExplode(thingy,thingy->target);}
    P_RadiusAttack ( thingy, thingy->target, 128 );
}


//
// A_BossDeath
// Possibly trigger special effects
// if on first boss level
//
void A_BossDeath (mobj_t* mo)
{
    if(P_AbyssalModuleAdditional(mo)||P_AbyssalSummoned(mo)||mo->flags&(MF_ARENA|MF_ARENAOLD))return;
    thinker_t*	th;
    mobj_t*	mo2;
    line_t	junk;
    int		i;
		
    if ( gamemode == commercial)
    {
	if (gamemap != 7)
	    return;
		
	if ((mo->type != MT_FATSO)
	    && (mo->type != MT_BABY))
	    return;
    }
    else
    {
	switch(gameepisode)
	{
	  case 1:
	    if (gamemap != 8)
		return;

	    if (mo->type != MT_BRUISER)
		return;
	    break;
	    
	  case 2:
	    if (gamemap != 8)
		return;

	    if (mo->type != MT_CYBORG)
		return;
	    break;
	    
	  case 3:
	    if (gamemap != 8)
		return;
	    
	    if (mo->type != MT_SPIDER)
		return;
	    
	    break;
	    
	  case 4:
	    switch(gamemap)
	    {
	      case 6:
		if (mo->type != MT_CYBORG)
		    return;
		break;
		
	      case 8: 
		if (mo->type != MT_SPIDER)
		    return;
		break;
		
	      default:
		return;
		break;
	    }
	    break;
	    
	  default:
	    if (gamemap != 8)
		return;
	    break;
	}
		
    }

    
    // make sure there is a player alive for victory
    for (i=0 ; i<MAXPLAYERS ; i++)
	if (playeringame[i] && players[i].health > 0)
	    break;
    
    if (i==MAXPLAYERS)
	return;	// no one left alive, so do not end game
    
    // scan the remaining thinkers to see
    // if all bosses are dead
    for (th = thinkercap.next ; th != &thinkercap ; th=th->next)
    {
	if (th->function.acp1 != (actionf_p1)P_MobjThinker)
	    continue;
	
	mo2 = (mobj_t *)th;
	if (mo2 != mo
	    && mo2->type == mo->type
        && !P_AbyssalSummoned(mo2) && !P_AbyssalModuleAdditional(mo2)
	    && mo2->health > 0)
	{
	    // other boss not dead
	    return;
	}
    }
	
    // victory!
    if ( gamemode == commercial)
    {
	if (gamemap == 7)
	{
	    if (mo->type == MT_FATSO)
	    {
		junk.tag = 666;
		EV_DoFloor(&junk,lowerFloorToLowest);
		return;
	    }
	    
	    if (mo->type == MT_BABY)
	    {
		junk.tag = 667;
		EV_DoFloor(&junk,raiseToTexture);
		return;
	    }
	}
    }
    else
    {
	switch(gameepisode)
	{
	  case 1:
	    junk.tag = 666;
	    EV_DoFloor (&junk, lowerFloorToLowest);
	    return;
	    break;
	    
	  case 4:
	    switch(gamemap)
	    {
	      case 6:
		junk.tag = 666;
		EV_DoDoor (&junk, blazeOpen);
		return;
		break;
		
	      case 8:
		junk.tag = 666;
		EV_DoFloor (&junk, lowerFloorToLowest);
		return;
		break;
	    }
	}
    }
	
    G_ExitLevel ();
}


void A_Hoof (mobj_t* mo)
{
    S_StartSound (mo, sfx_hoof);
    A_Chase (mo);
}

void A_Metal (mobj_t* mo)
{
    S_StartSound (mo, sfx_metal);
    A_Chase (mo);
}

void A_BabyMetal (mobj_t* mo)
{
    S_StartSound (mo, sfx_bspwlk);
    A_Chase (mo);
}

void
A_OpenShotgun2
( player_t*	player,
  pspdef_t*	psp )
{
    S_StartSound (player->mo, sfx_dbopn);
}

void
A_LoadShotgun2
( player_t*	player,
  pspdef_t*	psp )
{
    S_StartSound (player->mo, sfx_dbload);
}

void
A_ReFire
( player_t*	player,
  pspdef_t*	psp );

void
A_CloseShotgun2
( player_t*	player,
  pspdef_t*	psp )
{
    S_StartSound (player->mo, sfx_dbcls);
    A_ReFire(player,psp);
}



mobj_t*		braintargets[32];
int		numbraintargets;
int		braintargeton;

void A_BrainAwake (mobj_t* mo)
{
    thinker_t*	thinker;
    mobj_t*	m;
	
    // find all the target spots
    numbraintargets = 0;
    braintargeton = 0;
	
    thinker = thinkercap.next;
    for (thinker = thinkercap.next ;
	 thinker != &thinkercap ;
	 thinker = thinker->next)
    {
	if (thinker->function.acp1 != (actionf_p1)P_MobjThinker)
	    continue;	// not a mobj

	m = (mobj_t *)thinker;

	if (m->type == MT_BOSSTARGET )
	{
	    braintargets[numbraintargets] = m;
	    numbraintargets++;
	}
    }
	
    S_StartSound (NULL,sfx_bossit);
}


void A_BrainPain (mobj_t*	mo)
{
    S_StartSound (NULL,sfx_bospn);
}


void A_BrainScream (mobj_t*	mo)
{
    int		x;
    int		y;
    int		z;
    mobj_t*	th;
	
    for (x=mo->x - 196*FRACUNIT ; x< mo->x + 320*FRACUNIT ; x+= FRACUNIT*8)
    {
	y = mo->y - 320*FRACUNIT;
	z = 128 + P_Random()*2*FRACUNIT;
	th = P_SpawnMobj (x,y,z, MT_ROCKET);
	th->momz = P_Random()*512;

	P_SetMobjState (th, S_BRAINEXPLODE1);

	th->tics -= P_Random()&7;
	if (th->tics < 1)
	    th->tics = 1;
    }
	
    S_StartSound (NULL,sfx_bosdth);
}



void A_BrainExplode (mobj_t* mo)
{
    int		x;
    int		y;
    int		z;
    mobj_t*	th;
	
    x = mo->x + (P_Random () - P_Random ())*2048;
    y = mo->y;
    z = 128 + P_Random()*2*FRACUNIT;
    th = P_SpawnMobj (x,y,z, MT_ROCKET);
    th->momz = P_Random()*512;

    P_SetMobjState (th, S_BRAINEXPLODE1);

    th->tics -= P_Random()&7;
    if (th->tics < 1)
	th->tics = 1;
}


void A_BrainDie (mobj_t*	mo)
{
    G_ExitLevel ();
}

void A_BrainSpit (mobj_t*	mo)
{
    mobj_t*	targ;
    mobj_t*	newmobj;
    
    static int	easy = 0;
	
    easy ^= 1;
    if (gameskill <= sk_easy && (!easy))
	return;
		
    // shoot a cube at current target
    targ = braintargets[braintargeton];
    braintargeton = (braintargeton+1)%numbraintargets;

    // spawn brain missile
    newmobj = P_SpawnMissile (mo, targ, MT_SPAWNSHOT);
    newmobj->target = targ;
    newmobj->reactiontime =
	((targ->y - mo->y)/newmobj->momy) / newmobj->state->tics;

    S_StartSound(NULL, sfx_bospit);
}



void A_SpawnFly (mobj_t* mo);

// travelling cube sound
void A_SpawnSound (mobj_t* mo)	
{
    S_StartSound (mo,sfx_boscub);
    A_SpawnFly(mo);
}

void A_SpawnFly (mobj_t* mo)
{
    mobj_t*	newmobj;
    mobj_t*	fog;
    mobj_t*	targ;
    int		r;
    mobjtype_t	type;
	
    if (--mo->reactiontime)
	return;	// still flying
	
    targ = mo->target;

    // First spawn teleport fog.
    fog = P_SpawnMobj (targ->x, targ->y, targ->z, MT_SPAWNFIRE);
    S_StartSound (fog, sfx_telept);

    // Randomly select monster to spawn.
    r = P_Random ();

    // Probability distribution (kind of :),
    // decreasing likelihood.
    if ( r<50 )
	type = MT_TROOP;
    else if (r<90)
	type = MT_SERGEANT;
    else if (r<120)
	type = MT_SHADOWS;
    else if (r<130)
	type = MT_PAIN;
    else if (r<160)
	type = MT_HEAD;
    else if (r<162)
	type = MT_VILE;
    else if (r<172)
	type = MT_UNDEAD;
    else if (r<192)
	type = MT_BABY;
    else if (r<222)
	type = MT_FATSO;
    else if (r<246)
	type = MT_KNIGHT;
    else
	type = MT_BRUISER;		

    newmobj	= P_SpawnMobj (targ->x, targ->y, targ->z, type);
    if (P_LookForPlayers (newmobj, true) )
	P_SetMobjState (newmobj, newmobj->info->seestate);
	
    // telefrag anything in this spot
    P_TeleportMove (newmobj, newmobj->x, newmobj->y);

    // remove self (i.e., cube).
    P_RemoveMobj (mo);
}



void A_PlayerScream (mobj_t* mo)
{
    // Default death sound.
    int		sound = sfx_pldeth;
	
    if ( (gamemode == commercial)
	&& 	(mo->health < -50))
    {
	// IF THE PLAYER DIES
	// LESS THAN -50% WITHOUT GIBBING
	sound = sfx_pdiehi;
    }
    
    if(P_CombatVisualKind(mo)==1)sound=sfx_plpain; // Shared Doom pain asset; no missing custom sound.
    S_StartSound (mo, sound);
}

// Geometry-checked straight feeding approaches, reusing native step/headroom probes.
static mobj_t *foodCorridorActor;
static boolean PTR_FoodCorridor(intercept_t *in) {
    line_t *line=in->d.line;
    if(!(line->flags&ML_TWOSIDED)||(line->flags&(ML_BLOCKING|ML_BLOCKMONSTERS)))return false;
    P_LineOpening(line);return opentop-openbottom>=foodCorridorActor->height;
}
static int P_FoodPath(mobj_t *actor,mobj_t *food) {
    if(!P_CheckSight(actor,food))return 0;
    foodCorridorActor=actor;
    if(!P_PathTraverse(actor->x,actor->y,food->x,food->y,PT_ADDLINES,PTR_FoodCorridor))return 0;
    double dx=(double)food->x-actor->x,dy=(double)food->y-actor->y;
    double distance=hypot(dx,dy),stop=(double)actor->radius+food->radius+8*FRACUNIT;
    if(distance<=stop)return 1;
    double travel=distance-stop;int steps=(int)(travel/(16*FRACUNIT))+1;
    if(steps>64)return 0;
    fixed_t x=actor->x,y=actor->y,z=(actor->type==MT_HEAD||P_WeakpointBlind(actor))?actor->floorz:actor->z;
    int i;for(i=1;i<=steps;++i) {
        fixed_t nx=actor->x+(fixed_t)(dx/distance*travel*i/steps),ny=actor->y+(fixed_t)(dy/distance*travel*i/steps),nextZ;
        if(!P_PursuitEdge(actor,x,y,z,nx,ny,&nextZ))return 0;
        x=nx;y=ny;z=nextZ;
    }
    return 1;
}
static void P_FoodFaceStep(mobj_t *actor, fixed_t oldx, fixed_t oldy) {
    // Feeding bypasses A_Chase's turn. Use the step that actually happened,
    // including a detour, and keep facing steady if a door blocked movement.
    if((actor->type==MT_SERGEANT||actor->type==MT_VILE||actor->type==MT_HEAD)&&
       (oldx!=actor->x||oldy!=actor->y))
        actor->angle=R_PointToAngle2(oldx,oldy,actor->x,actor->y);
}
static int P_FoodMove(mobj_t *actor) {
    if(!actor->target)return 0;
    fixed_t oldx=actor->x,oldy=actor->y;
    actor->movedir=(int)((R_PointToAngle2(actor->x,actor->y,actor->target->x,actor->target->y)+ANG45/2)>>29)&7;
    int moved=P_Move(actor);
    if(!moved)P_NewChaseDir(actor);
    P_FoodFaceStep(actor,oldx,oldy);
    return moved;
}
static int P_FoodRetreat(mobj_t* actor,mobj_t* danger){
    static const int turns[8]={0,1,-1,2,-2,3,-3,4};
    int dir=danger?((R_PointToAngle2(danger->x,danger->y,actor->x,actor->y)+ANG45/2)>>29)&7:actor->movedir;
    if(dir<0||dir>7)dir=(int)(actor->angle>>29)&7;
    fixed_t oldx=actor->x,oldy=actor->y;
    for(int i=0;i<(danger?5:8);++i){
        actor->movedir=(dir+turns[i]+8)&7;
        if(P_Move(actor)){
            P_FoodFaceStep(actor,oldx,oldy);
            return 1;
        }
    }
    actor->movedir=DI_NODIR;return 0;
}
static void P_FoodAnimate(mobj_t *actor) {
    if(actor->type==MT_VILE||(actor->type==MT_PAIN&&P_WeakpointBlind(actor))){
        P_WeakpointFeedingAttack(actor);
        if(actor->info->painstate)P_SetMobjState(actor,(statenum_t)actor->info->painstate);
        return;
    }
    statenum_t state=(statenum_t)(actor->info->meleestate?actor->info->meleestate:actor->info->missilestate);
    if(state!=S_NULL&&actor->type==MT_SERGEANT&&actor->target&&
       (actor->x!=actor->target->x||actor->y!=actor->target->y))
        actor->angle=R_PointToAngle2(actor->x,actor->y,actor->target->x,actor->target->y);
    if(state!=S_NULL)P_SetMobjState(actor,state);else P_WeakpointStopFeeding(actor);
}
static void P_FoodWake(mobj_t *actor){if(actor->state==&states[actor->info->spawnstate]&&actor->info->seestate!=S_NULL)P_SetMobjState(actor,(statenum_t)actor->info->seestate);}
static void P_FoodVoice(mobj_t *actor){if(actor->info->painsound)S_StartSound(actor,actor->info->painsound);}
// Bounded local siphon query. No actor pointer survives the current query/tic.
static mobj_t *siphonActor,*siphonBest;
static int siphonCorpse,siphonVisited,siphonSight;
static double siphonNearest;
static int P_CombatCompatibleNative(mobj_t *m){
    if(!m||!m->info||!m->state)return 0;
    statenum_t state=m->info->missilestate;
    for(int i=0;i<40&&state!=S_NULL&&state!=m->info->seestate;++i){
        if(m->state==&states[state])return 0;state=states[state].nextstate;
    }
    if(m->type==MT_VILE){
        state=m->info->painstate;
        for(int i=0;i<8&&state!=S_NULL&&state!=m->info->seestate;++i){if(m->state==&states[state])return 0;state=states[state].nextstate;}
    }
    if(m->type==MT_VILE&&(m->state>=&states[S_VILE_HEAL1]&&m->state<=&states[S_VILE_HEAL3]))return 0;
    return 1;
}
static void P_CombatStaggerNative(mobj_t *m){
    if(!m->info->painstate)return;
    P_SetMobjState(m,m->info->painstate);m->tics=11; // 11 + native 3-tic second pain frame = 0.4 seconds.
}
static mobj_t *siphonReserveBody;
static int siphonReserved,siphonReserveVisits;
static boolean PIT_SiphonReserved(mobj_t *v){
    if(++siphonReserveVisits>64){siphonReserved=1;return false;}
    if(v->type==MT_VILE&&v->health>0&&(v->target==siphonReserveBody||P_AproxDistance(v->x-siphonReserveBody->x,v->y-siphonReserveBody->y)<96*FRACUNIT)){siphonReserved=1;return false;}
    return true;
}
static int P_SiphonStockDeath(mobj_t *m){
    statenum_t state=m->info->deathstate;
    for(int i=0;i<64&&state!=S_NULL;++i){
        actionf_p1 action=states[state].action.acp1;
        if(action&&action!=(actionf_p1)A_Scream&&action!=(actionf_p1)A_XScream&&action!=(actionf_p1)A_Fall)return 0;
        if(states[state].tics==-1)return 1;
        state=states[state].nextstate;
    }
    return 0;
}
static boolean PIT_Siphon(mobj_t *m){
    if(++siphonVisited>128)return false;
    if(m==siphonActor||m->player||!m->info||(m->flags&(MF_ARENA|MF_ARENAOLD)))return true;
    // Explicit whitelist excludes bosses, mechanics and DeHackEd custom actions.
    if(m->type!=MT_POSSESSED&&m->type!=MT_SHOTGUY&&m->type!=MT_CHAINGUY&&m->type!=MT_TROOP&&m->type!=MT_SERGEANT)return true;
    if(m->health>0){if(siphonCorpse||!(m->flags&MF_SHOOTABLE))return true;}
    else if(!siphonCorpse||!P_WeakpointFoodEligible(m,1))return true;
    if(P_WeakpointTargetAllowed&&!P_WeakpointTargetAllowed(m))return true;
    if(!P_SiphonStockDeath(m))return true;
    double dx=((double)m->x-siphonActor->x)/FRACUNIT,dy=((double)m->y-siphonActor->y)/FRACUNIT,d=dx*dx+dy*dy;
    if(d>=siphonNearest||siphonSight>=16)return true;
    if(siphonCorpse){
        // Reserve bodies in the normal resurrection reach; resurrection wins.
        double reach=((double)siphonActor->radius+m->radius)/FRACUNIT+32;
        if(d<=reach*reach)return true;
        // Unknown competition fails safely; use bounded local BLOCKMAP guards.
        siphonReserveBody=m;siphonReserved=0;siphonReserveVisits=0;
        int xl=(int)(((int64_t)m->x-96LL*FRACUNIT-bmaporgx)>>MAPBLOCKSHIFT),xh=(int)(((int64_t)m->x+96LL*FRACUNIT-bmaporgx)>>MAPBLOCKSHIFT);
        int yl=(int)(((int64_t)m->y-96LL*FRACUNIT-bmaporgy)>>MAPBLOCKSHIFT),yh=(int)(((int64_t)m->y+96LL*FRACUNIT-bmaporgy)>>MAPBLOCKSHIFT);
        for(int x=xl;x<=xh&&!siphonReserved;++x)for(int y=yl;y<=yh&&!siphonReserved;++y)P_BlockThingsIterator(x,y,PIT_SiphonReserved);
        if(siphonReserved)return true;
    }
    ++siphonSight;if(P_CheckSight(siphonActor,m)){siphonNearest=d;siphonBest=m;}return true;
}
static mobj_t *P_CombatDonorNative(mobj_t *actor,int corpse){
    int xl,xh,yl,yh,x,y;
    siphonActor=actor;siphonCorpse=corpse;siphonBest=NULL;siphonVisited=siphonSight=0;siphonNearest=192.*192.+1;
    xl=(int)(((int64_t)actor->x-192LL*FRACUNIT-bmaporgx)>>MAPBLOCKSHIFT);
    xh=(int)(((int64_t)actor->x+192LL*FRACUNIT-bmaporgx)>>MAPBLOCKSHIFT);
    yl=(int)(((int64_t)actor->y-192LL*FRACUNIT-bmaporgy)>>MAPBLOCKSHIFT);
    yh=(int)(((int64_t)actor->y+192LL*FRACUNIT-bmaporgy)>>MAPBLOCKSHIFT);
    for(x=xl;x<=xh&&siphonVisited<=128;++x)for(y=yl;y<=yh&&siphonVisited<=128;++y)P_BlockThingsIterator(x,y,PIT_Siphon);
    return siphonBest;
}

void P_WeakpointInitFeedingHooks(void) {
    P_CombatCompatible=P_CombatCompatibleNative;P_CombatStagger=P_CombatStaggerNative;P_CombatDonor=P_CombatDonorNative;
    P_WeakpointFoodPath=P_FoodPath;P_WeakpointFoodMove=P_FoodMove;P_WeakpointFoodRetreat=P_FoodRetreat;P_WeakpointFoodAnimate=P_FoodAnimate;
    P_WeakpointFoodWake=P_FoodWake;P_WeakpointFoodConsume=P_RemoveMobj;P_WeakpointPainVoice=P_FoodVoice;
}
