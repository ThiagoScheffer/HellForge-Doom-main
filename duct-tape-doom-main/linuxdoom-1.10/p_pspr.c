#include "p_wcf_energy.h"
#include "i_lan.h"
#include "m_arcade.h"
#include "p_fluid.h"
#include "p_ammunition.h"
#include "p_weapon_categories.h"
#include "p_hellfire_pellets.h"
#include "p_bolo_rules.h"
#include "p_fluid_plasma.h"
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
//	Weapon sprite animation, weapon objects.
//	Action functions for weapons.
//
//-----------------------------------------------------------------------------

static const char
rcsid[] = "$Id: p_pspr.c,v 1.5 1997/02/03 22:45:12 b1 Exp $";

#include <math.h>

#include "doomdef.h"
int p_fluidfastpistol=1;
int p_boostchaingun=0;
#include "d_event.h"


#include "m_random.h"
#include "m_argv.h"
#include "p_local.h"
#include "s_sound.h"

// State.
#include "doomstat.h"
#include "r_state.h"

// Data.
#include "sounds.h"

#include "p_pspr.h"
#include "p_solid.h"
#include "d_deh.h"

#define LOWERSPEED		FRACUNIT*6
#define RAISESPEED		FRACUNIT*6

#define WEAPONBOTTOM	128*FRACUNIT
#define WEAPONTOP		32*FRACUNIT


// plasma cells for a bfg attack


//
// P_SetPsprite
//
void
P_SetPsprite
( player_t*	player,
  int		position,
  statenum_t	stnum ) 
{
    pspdef_t*	psp;
    state_t*	state;
	
    psp = &player->psprites[position];
	
    do
    {
	if (!stnum)
	{
	    // object removed itself
	    psp->state = NULL;
	    break;	
	}
	
	state = &states[stnum];
	psp->state = state;
	psp->tics = position==ps_weapon?P_WcfStateTics(player,stnum,state->tics):state->tics; // could be 0
        if(position==ps_weapon&&P_WcfActive(player)!=4&&P_BoostChaingunEnabled()&&(stnum==S_CHAIN1||stnum==S_CHAIN2)&&state->tics>0){
            /* Three shots span eight tics instead of twelve (exactly +50%).
               refire counts two-shot cycles and is already saved with player. */
            int phase=(player->refire%3)*2+(stnum==S_CHAIN2);
            psp->tics=(state->tics*2+(phase%3))/3;
            if(psp->tics<1)psp->tics=1;
        }

	if (state->misc1)
	{
	    // coordinate set
	    psp->sx = state->misc1 << FRACBITS;
	    psp->sy = state->misc2 << FRACBITS;
	}
	
	// Call action routine.
	// Modified handling.
	if (state->action.acp2)
	{
	    state->action.acp2(player, psp);
	    if (!psp->state)
		break;
	}
	
	stnum = position==ps_weapon?(statenum_t)P_WcfNextState(player,(int)(psp->state-states),psp->state->nextstate):psp->state->nextstate;
	
    } while (!psp->tics);
    // an initial state of 0 could cycle through
}



//
// P_CalcSwing
//	
fixed_t		swingx;
fixed_t		swingy;

void P_CalcSwing (player_t*	player)
{
    fixed_t	swing;
    int		angle;
	
    // OPTIMIZE: tablify this.
    // A LUT would allow for different modes,
    //  and add flexibility.

    swing = player->bob;

    angle = (FINEANGLES/70*leveltime)&FINEMASK;
    swingx = FixedMul ( swing, finesine[angle]);

    angle = (FINEANGLES/70*leveltime+FINEANGLES/2)&FINEMASK;
    swingy = -FixedMul ( swingx, finesine[angle]);
}



//
// P_BringUpWeapon
// Starts bringing the pending weapon up
// from the bottom of the screen.
// Uses player
//
void P_BringUpWeapon (player_t* player)
{
    statenum_t	newstate;
	
    if (player->pendingweapon == wp_nochange)
	player->pendingweapon = player->readyweapon;
		
    if (player->pendingweapon == wp_chainsaw)
	S_StartSound (player->mo, sfx_sawup);
		
    newstate = weaponinfo[player->pendingweapon].upstate;

    player->pendingweapon = wp_nochange;
    player->psprites[ps_weapon].sy = WEAPONBOTTOM;

    P_SetPsprite (player, ps_weapon, newstate);
}

//
// P_CheckAmmo
// Returns true if there is enough ammo to shoot.
// If not, selects the next weapon to use.
//
boolean P_CheckAmmo (player_t* player)
{
    ammotype_t		ammo;
    int			count;

    ammo = weaponinfo[player->readyweapon].ammo;

    // Minimal amount for one shot varies.
    if (player->readyweapon == wp_bfg)
	count = deh_bfg_cells_per_shot;
    else if (player->readyweapon == wp_supershotgun || P_WcfActive(player)==9)
	count = 2;	// Double barrel.
    else
	count = 1;	// Regular.

    // Some do not need ammunition anyway.
    // Return if current ammunition sufficient.
    if (P_FluidAmmoOwnsAlt(player))
    {
        if (P_FluidAmmoBlocksAttack(player))
            return false;
        if (P_FluidAmmoSelectedAvailable(player))
            return true;
        if (player->readyweapon==wp_supershotgun?P_FluidAmmoSuperAvailable(player):P_FluidAmmoShotgunAvailable(player))
        {
            P_FluidAmmoNotifyEmpty(player);
            return false;
        }
    }
    else if (ammo == am_noammo || player->ammo[ammo] >= count)
	return true;
		
    // Out of ammo, pick a weapon to change to.
    // Preferences are set here.
    do
    {
	if (player->weaponowned[wp_plasma]
	    && player->ammo[am_cell]
	    && (gamemode != shareware) )
	{
	    player->pendingweapon = wp_plasma;
	}
	else if (player->weaponowned[wp_supershotgun] 
		 && (P_HellfireEnabled()?P_FluidAmmoSuperAvailable(player):player->ammo[am_shell]>2)
		 && (gamemode == commercial) )
	{
	    player->pendingweapon = wp_supershotgun;
	}
	else if (player->weaponowned[wp_chaingun]
		 && player->ammo[am_clip])
	{
	    player->pendingweapon = wp_chaingun;
	}
	else if ((P_FluidAmmoEnabled()||P_WcfHostVariant(player,wp_shotgun)==9) ? P_FluidAmmoShotgunAvailable(player)
                 : player->weaponowned[wp_shotgun] && player->ammo[am_shell])
	{
	    player->pendingweapon = wp_shotgun;
	}
	else if (player->ammo[am_clip])
	{
	    player->pendingweapon = wp_pistol;
	}
	else if (player->weaponowned[wp_chainsaw])
	{
	    player->pendingweapon = wp_chainsaw;
	}
	else if (player->weaponowned[wp_missile]
		 && player->ammo[am_misl])
	{
	    player->pendingweapon = wp_missile;
	}
	else if (player->weaponowned[wp_bfg]
		 && player->ammo[am_cell]>40
		 && (gamemode != shareware) )
	{
	    player->pendingweapon = wp_bfg;
	}
	else
	{
	    // If everything fails.
	    player->pendingweapon = wp_fist;
	}
	
    } while (player->pendingweapon == wp_nochange);

    // Now set appropriate weapon overlay.
    P_SetPsprite (player,
		  ps_weapon,
		  weaponinfo[player->readyweapon].downstate);

    return false;	
}


//
// P_FireWeapon.
//
static int romeroAlt[MAXPLAYERS];
static void P_FireChargedPlasma(player_t *player, const fp_discharge_t *shot);
void P_FireWeapon (player_t* player)
{
    statenum_t	newstate;
	
    if (P_FluidAmmoBlocksAttack(player) || P_FluidPlasmaBlocksAttack(player) || !P_CheckAmmo (player))
	return;
	
    romeroAlt[player-players]=(player->cmd.buttons&BT_ROMERO_ALT)!=0;
    P_SetMobjState (player->mo, S_PLAY_ATK1);
    newstate = (statenum_t)P_WcfAttackState(player,weaponinfo[player->readyweapon].atkstate);
    if (R_WeaponAttack) R_WeaponAttack(player);
    if (P_FluidWeaponsEnabled() &&
        (newstate==S_PISTOL1 || newstate==S_SGUN1 || newstate==S_DSGUN1)) {
        // Fluid Weapons defaults to immediate fire. Move the wind-up time
        // behind the shot so held-fire cadence and ammo consumption stay stable.
        P_SetPsprite(player,ps_weapon,states[newstate].nextstate);
        // Fluid's FastPistol skips the four-tic wind-up entirely: 6+4 tics
        // between held shots. Other weapons retain their original cadence.
        if(newstate!=S_PISTOL1||!P_FluidFastPistolEnabled())player->psprites[ps_weapon].tics+=P_WcfActive(player)==9?P_WcfStateTics(player,newstate,states[newstate].tics):states[newstate].tics;
    } else {
        P_SetPsprite (player, ps_weapon, newstate);
        /* Fluid's default InstantFire rocket state lasts two tics, then
           launches the projectile and recovers for twelve. */
        if(P_FluidWeaponsEnabled()&&newstate==S_MISSILE1)
            player->psprites[ps_weapon].tics=2;
    }
    // Melee attacks do not broadcast a weapon report or reveal invisible
    // players to distant witnesses. Keep original demo behavior intact.
     //removed chainsaw since it makes sounds when using - && player->readyweapon != wp_chainsaw
     //only fists for now is a silenced action, but could be extended to other melee weapons in the future
    if (demoplayback || demorecording || (player->readyweapon != wp_fist))
        P_NoiseAlert (player->mo, player->mo);
}



//
// P_DropWeapon
// Player died, so put the weapon away.
//
void P_DropWeapon (player_t* player)
{
    P_FluidAmmoCancel(player);
    P_FluidPlasmaCancel(player);
    if (R_FluidPlasmaPresentation && player == &players[consoleplayer])
        R_FluidPlasmaPresentation(NULL);
    if (R_FluidAmmoPresentation && player == &players[consoleplayer])
        R_FluidAmmoPresentation(player);
    P_SetPsprite (player,
		  ps_weapon,
		  weaponinfo[player->readyweapon].downstate);
}



//
// A_WeaponReady
// The player can fire the weapon
// or change to another weapon at this time.
// Follows after getting weapon up,
// or after previous attack/fire sequence.
//
void
A_WeaponReady
( player_t*	player,
  pspdef_t*	psp )
{	
    statenum_t	newstate;
    int		angle;
    
    // get out of attack state
    if (player->mo->state == &states[S_PLAY_ATK1]
	|| player->mo->state == &states[S_PLAY_ATK2] )
    {
	P_SetMobjState (player->mo, S_PLAY);
    }
    
    if (player->readyweapon == wp_chainsaw
	&& psp->state == &states[S_SAW])
    {
	S_StartSound (player->mo, sfx_sawidl);
    }
    
    // check for change
    //  if player is dead, put the weapon away
    if (player->pendingweapon != wp_nochange || !player->health)
    {
	// change weapon
	//  (pending weapon should allready be validated)
	newstate = weaponinfo[player->readyweapon].downstate;
	P_SetPsprite (player, ps_weapon, newstate);
	return;	
    }
    
    if (player->readyweapon == wp_plasma)
    {
        fp_discharge_t discharge;
        if (P_FluidPlasmaTakeRelease(player, &discharge))
        {
            P_FireChargedPlasma(player, &discharge);
            return;
        }
    }

    // check for fire
    //  the missile launcher and bfg do not auto fire
    if (!P_WcfEnergySelected(player) && !P_FluidAmmoBlocksAttack(player) && !P_FluidPlasmaBlocksAttack(player) && (player->cmd.buttons & BT_ATTACK))
    {
	if ( !player->attackdown
	     || (!P_WcfSemiAuto(player) && player->readyweapon != wp_missile
		 && player->readyweapon != wp_bfg) )
	{
	    player->attackdown = true;
	    P_FireWeapon (player);		
	    return;
	}
    }
    else
	player->attackdown = false;
    
    // bob the weapon based on movement speed
    angle = (128*leveltime)&FINEMASK;
    psp->sx = FRACUNIT + FixedMul (player->bob, finecosine[angle]);
    angle &= FINEANGLES/2-1;
    psp->sy = WEAPONTOP + FixedMul (player->bob, finesine[angle]);
}



//
// A_ReFire
// The player can re-fire the weapon
// without lowering it entirely.
//
void A_ReFire
( player_t*	player,
  pspdef_t*	psp )
{
    
    if (P_FluidAmmoBlocksAttack(player) || P_FluidPlasmaBlocksAttack(player))
        return;

    if(P_WcfEnergySelected(player)||P_WcfSemiAuto(player)){player->refire=0;P_CheckAmmo(player);return;}
    // check for fire
    //  (if a weaponchange is pending, let it go through instead)
    if ( (player->cmd.buttons & BT_ATTACK) 
	 && player->pendingweapon == wp_nochange
	 && player->health)
    {
	player->refire++;
	P_FireWeapon (player);
    }
    else
    {
	player->refire = 0;
	P_CheckAmmo (player);
    }
}


void
A_CheckReload
( player_t*	player,
  pspdef_t*	psp )
{
    P_CheckAmmo (player);
#if 0
    if (player->ammo[am_shell]<2)
	P_SetPsprite (player, ps_weapon, S_DSNR1);
#endif
}



//
// A_Lower
// Lowers current weapon,
//  and changes weapon at bottom.
//
void
A_Lower
( player_t*	player,
  pspdef_t*	psp )
{	
    psp->sy += LOWERSPEED;

    // Is already down.
    if (psp->sy < WEAPONBOTTOM )
	return;

    // Player is dead.
    if (player->playerstate == PST_DEAD)
    {
	psp->sy = WEAPONBOTTOM;

	// don't bring weapon back up
	return;		
    }
    
    // The old weapon has been lowered off the screen,
    // so change the weapon and start raising it
    if (!player->health)
    {
	// Player is dead, so keep the weapon off screen.
	P_SetPsprite (player,  ps_weapon, S_NULL);
	return;	
    }
	
    P_WcfCommit(player);
    player->readyweapon = player->pendingweapon; 

    P_BringUpWeapon (player);
}


//
// A_Raise
//
void
A_Raise
( player_t*	player,
  pspdef_t*	psp )
{
    statenum_t	newstate;
	
    psp->sy -= RAISESPEED;

    if (psp->sy > WEAPONTOP )
	return;
    
    psp->sy = WEAPONTOP;
    
    // The weapon has been raised all the way,
    //  so change to the ready state.
    newstate = weaponinfo[player->readyweapon].readystate;

    P_SetPsprite (player, ps_weapon, newstate);
}



//
// A_GunFlash
//
void
A_GunFlash
( player_t*	player,
  pspdef_t*	psp ) 
{
    P_SetMobjState (player->mo, S_PLAY_ATK2);
    P_SetPsprite (player,ps_flash,weaponinfo[player->readyweapon].flashstate);
}



//
// WEAPON ATTACKS
//


//
// A_Punch
//
void
A_Punch
( player_t*	player,
  pspdef_t*	psp ) 
{
    angle_t	angle;
    int		damage;
    int		slope;
	
    damage = (P_Random ()%10+1)<<1;

    if (player->powers[pw_strength])	
	damage *= 10;

    angle = player->mo->angle;
    angle += (P_Random()-P_Random())<<18;
    slope = P_AimLineAttack (player->mo, angle, MELEERANGE);
    {
        mobj_t *previous = R_PunchPresentationSource;
        R_PunchPresentationSource = player->mo;
        P_LineAttack (player->mo, angle, MELEERANGE, slope, damage);
        R_PunchPresentationSource = previous;
    }

    // turn to face target
    if (linetarget)
    {
	S_StartSound (player->mo, sfx_punch);
	player->mo->angle = R_PointToAngle2 (player->mo->x,
					     player->mo->y,
					     linetarget->x,
					     linetarget->y);
    }
}


//
// A_Saw
//
void
A_Saw
( player_t*	player,
  pspdef_t*	psp ) 
{
    angle_t	angle;
    int		damage;
    int		slope;

    damage = 2*(P_Random ()%10+1);
    angle = player->mo->angle;
    angle += (P_Random()-P_Random())<<18;
    
    // use meleerange + 1 se the puff doesn't skip the flash
    slope = P_AimLineAttack (player->mo, angle, MELEERANGE+1);
    P_SawLineAttack (player->mo, angle, MELEERANGE+1, slope, damage);

    if (!linetarget)
    {
	S_StartSound (player->mo, sfx_sawful);
	return;
    }
    S_StartSound (player->mo, sfx_sawhit);
    if(R_SawHit)R_SawHit(player,linetarget);
	
    // turn to face target
    angle = R_PointToAngle2 (player->mo->x, player->mo->y,
			     linetarget->x, linetarget->y);
    if (angle - player->mo->angle > ANG180)
    {
	if (angle - player->mo->angle < -ANG90/20)
	    player->mo->angle = angle + ANG90/21;
	else
	    player->mo->angle -= ANG90/20;
    }
    else
    {
	if (angle - player->mo->angle > ANG90/20)
	    player->mo->angle = angle - ANG90/21;
	else
	    player->mo->angle += ANG90/20;
    }
    player->mo->flags |= MF_JUSTATTACKED;
}



//
// A_FireMissile
//
void
A_FireMissile
( player_t*	player,
  pspdef_t*	psp ) 
{
    if (R_MuzzleFlash) R_MuzzleFlash(player->mo, player->readyweapon, -1);

    P_PhotoEvent(1,player->mo);
    Arcade_Shot(player);
    player->ammo[weaponinfo[player->readyweapon].ammo]--;
    if(romeroAlt[player-players]&&(player->cheats&CF_ROMERO)&&!netgame&&!demoplayback&&!demorecording)
        P_RomeroDrunk(player->mo);
    else P_SpawnPlayerMissile (player->mo, MT_ROCKET);
    romeroAlt[player-players]=0;
    Arcade_EndShot();
}


//
// A_FireBFG
//
void
A_FireBFG
( player_t*	player,
  pspdef_t*	psp ) 
{
    if (R_MuzzleFlash) R_MuzzleFlash(player->mo, player->readyweapon, -1);

    P_PhotoEvent(1,player->mo);
    Arcade_Shot(player);
    player->ammo[weaponinfo[player->readyweapon].ammo] -= deh_bfg_cells_per_shot;
    P_SpawnPlayerMissile (player->mo, MT_BFG);
    Arcade_EndShot();
}



//
// A_FirePlasma
//
void
A_FirePlasma
( player_t*	player,
  pspdef_t*	psp ) 
{
    if (R_MuzzleFlash) R_MuzzleFlash(player->mo, player->readyweapon, -1);

    P_PhotoEvent(1,player->mo);
    Arcade_Shot(player);
    player->ammo[weaponinfo[player->readyweapon].ammo]--;

    P_SetPsprite (player,
		  ps_flash,
		  weaponinfo[player->readyweapon].flashstate+(P_Random ()&1) );

    P_SpawnPlayerMissile (player->mo, MT_PLASMA);
    Arcade_EndShot();
}



static void P_FireChargedPlasma(player_t *player, const fp_discharge_t *shot)
{
    player->refire = 0;
    P_SetMobjState(player->mo, S_PLAY_ATK1);
    if (R_WeaponAttack) R_WeaponAttack(player);
    if (R_MuzzleFlash) R_MuzzleFlash(player->mo, wp_plasma, -1);
    P_PhotoEvent(1, player->mo);
    Arcade_Shot(player);
    P_SetPsprite(player, ps_flash, weaponinfo[wp_plasma].flashstate+(P_Random()&1));
    P_SpawnChargedPlasma(player->mo, shot);
    Arcade_EndShot();
    P_NoiseAlert(player->mo, player->mo);
}

//
// P_BulletSlope
// Sets a slope so a near miss is at aproximately
// the height of the intended target
//
fixed_t		bulletslope;
// Mouselook shots follow the view even with a target in front of the player;
// with classicaim they autoaim first and follow the view only with nothing
// to aim at. Demos and netgames keep vanilla aiming.
static boolean	bulletfree;
int P_WcfFreeAim(void){return bulletfree;}


void P_BulletSlope (mobj_t*	mo)
{
    angle_t	an;
    boolean look = mo->player && (lan_session ? lan_pitch[mo->player-players]!=32767 : freeaim && !demoplayback && !demorecording && !netgame);
    double shotpitch=lan_session&&mo->player?lan_pitch[mo->player-players]/10000.0:tourpitch;

    bulletfree = look && (lan_session || !classicaim);
    if (bulletfree)
    {
	bulletslope = (fixed_t)(tan (shotpitch)*FRACUNIT);
	linetarget = NULL;
	return;
    }
    
    // see which target is to be aimed at
    an = mo->angle;
    bulletslope = P_AimLineAttack (mo, an, 16*64*FRACUNIT);

    if (!linetarget)
    {
	an += 1<<26;
	bulletslope = P_AimLineAttack (mo, an, 16*64*FRACUNIT);
	if (!linetarget)
	{
	    an -= 2<<26;
	    bulletslope = P_AimLineAttack (mo, an, 16*64*FRACUNIT);
	}
    }
    bulletfree = look && !linetarget;
    if (bulletfree)
	bulletslope = (fixed_t)(tan (shotpitch)*FRACUNIT);
}


//
// P_GunShot
//
static int fluidShotDamage;
static const mobj_t *hfVisualSource;
static hf_visual_trace_t hfVisualTraces[FA_HELLFIRE_PELLETS];
static int hfVisualCount;
void P_HellfireRecordTrace(const mobj_t *source,fixed_t x1,fixed_t y1,fixed_t z1,
                           fixed_t x2,fixed_t y2,fixed_t z2,int contact)
{
    if (!hfVisualSource || source!=hfVisualSource || hfVisualCount>=FA_HELLFIRE_PELLETS) return;
    hfVisualTraces[hfVisualCount++]=(hf_visual_trace_t){x1,y1,z1,x2,y2,z2,contact};
}
int P_HellfireVisualTraces(const mobj_t *source,hf_visual_trace_t *out,int capacity)
{
    if (!hfVisualSource || source!=hfVisualSource || !out || capacity<=0) return 0;
    int n=capacity<hfVisualCount?capacity:hfVisualCount;
    for(int i=0;i<n;++i)out[i]=hfVisualTraces[i];
    return n;
}
int P_FluidShotDamage(void) { return fluidShotDamage; }
static void P_HellfirePelletTrace(mobj_t *actor,angle_t angle,fixed_t range,fixed_t slope,int damage)
{
    la_freeaim=bulletfree;
    P_LineAttack(actor,angle,range,slope,damage);
}
fixed_t P_HellfireShotSlope(void) { return bulletslope; }
fixed_t P_HellfireShotZ(const mobj_t *source) { return bulletfree && source->player ? source->player->viewz : source->z+(source->height>>1)+8*FRACUNIT; }

void
P_GunShot
( mobj_t*	mo,
  boolean	accurate )
{
    angle_t	angle;
    int		damage;
	
    damage = 5*(P_Random ()%3+1);
    fluidShotDamage += damage;
    angle = mo->angle;

    if (!accurate)
	angle += (P_Random()-P_Random())<<18;

    la_freeaim = bulletfree;
    P_BulletAttack (mo, angle, MISSILERANGE, bulletslope, damage);
}


//
// A_FirePistol
//
void
A_FirePistol
( player_t*	player,
  pspdef_t*	psp ) 
{
    fluidShotDamage = 0;

    if(!P_WcfPlaySound(player)) S_StartSound (player->mo, sfx_pistol);

    P_SetMobjState (player->mo, S_PLAY_ATK2);
    P_PhotoEvent(1,player->mo);
    Arcade_Shot(player);
    player->ammo[weaponinfo[player->readyweapon].ammo]--;

    P_SetPsprite (player,
		  ps_flash,
		  weaponinfo[player->readyweapon].flashstate);

    P_WeakpointBeginShot(player->mo,wp_pistol);
    P_BulletSlope (player->mo);
    /* A registered module may use the original fictional single-shot damage.
       All aim/collision and hit processing remain the native game path. */
    P_WcfShot(player);
    const int moduleDamage=P_WcfGameDamage(player);
    if(moduleDamage>0){fluidShotDamage=moduleDamage;la_freeaim=bulletfree;
        P_BulletAttack(player->mo,player->mo->angle,MISSILERANGE,bulletslope,moduleDamage);
    }else P_GunShot (player->mo, !player->refire && P_WcfActive(player)!=4 && P_WcfActive(player)!=5);
    P_WeakpointEndShot();
    Arcade_EndShot();
    if (R_MuzzleFlash) R_MuzzleFlash(player->mo, player->readyweapon, -1);
}


static void P_EndShotgunDischarge(mobj_t *shooter)
{
    const uint64_t discharge = P_WeakpointDischarge(shooter);
    P_WeakpointEndShot();
    if (discharge && R_GoreShotEnd)
        R_GoreShotEnd(shooter, discharge);
}

/* SRSG uses the native shotgun carrier in every supported IWAD. */
static void P_FireSrsg(player_t *player)
{
    const int bolo=P_FluidAmmoSelected(player)==FA_BOLO;
    int i;
    fluidShotDamage=0;
    if(P_FluidAmmoBlocksAttack(player)||(bolo&&!P_BoloConsume(player)))return;
    if(!bolo&&player->ammo[am_shell]<2)return;
    if(!P_WcfPlaySound(player))S_StartSound(player->mo,sfx_shotgn);
    P_SetMobjState(player->mo,S_PLAY_ATK2);
    P_PhotoEvent(1,player->mo);Arcade_Shot(player);
    if(!bolo)player->ammo[am_shell]-=2;
    P_SetPsprite(player,ps_flash,weaponinfo[player->readyweapon].flashstate);
    P_WeakpointBeginSrsgShot(player->mo,bolo,p_bolo_bleeding);
    P_BulletSlope(player->mo);
    if(bolo){
        const angle_t aim=player->mo->angle;
        fluidShotDamage=P_UcasEnabled()?60:BOLO_BASE_DAMAGE;
        la_freeaim=bulletfree;
        P_BulletAttack(player->mo,aim-BOLO_GAME_PAIR_OFFSET,MISSILERANGE,bulletslope,P_UcasEnabled()?30:BOLO_TRACE_DAMAGE_0);
        la_freeaim=bulletfree;
        P_BulletAttack(player->mo,aim+BOLO_GAME_PAIR_OFFSET,MISSILERANGE,bulletslope,P_UcasEnabled()?30:BOLO_TRACE_DAMAGE_1);
    }else for(i=0;i<10;++i){
        int damage=5+P_Random()%6;
        angle_t angle=player->mo->angle;
        fluidShotDamage+=damage;angle+=(P_Random()-P_Random())*524288;
        la_freeaim=bulletfree;
        P_BulletAttack(player->mo,angle,MISSILERANGE,bulletslope+(P_Random()-P_Random())*32,damage);
    }
    P_EndShotgunDischarge(player->mo);Arcade_EndShot();
    if(R_MuzzleFlash)R_MuzzleFlash(player->mo,player->readyweapon,-1);
}

//
// A_FireShotgun
//
void
A_FireShotgun
( player_t*	player,
  pspdef_t*	psp ) 
{
    if(P_WcfActive(player)==9){P_FireSrsg(player);return;}
    fluidShotDamage = 0;

    int		i;
	
    const int slug = P_FluidAmmoUsingSlug(player);
    if (P_FluidAmmoBlocksAttack(player) || (slug && !P_FluidAmmoConsume(player)))
        return;

    if(!P_WcfPlaySound(player)) S_StartSound (player->mo, sfx_shotgn);
    P_SetMobjState (player->mo, S_PLAY_ATK2);

    P_PhotoEvent(1,player->mo);
    Arcade_Shot(player);
    if (!slug)
        player->ammo[weaponinfo[player->readyweapon].ammo]--;

    P_SetPsprite (player,
		  ps_flash,
		  weaponinfo[player->readyweapon].flashstate);

    if (slug)
        P_WeakpointBeginSlugShot(player->mo);
    else
        P_WeakpointBeginShot(player->mo,wp_shotgun);
    P_BulletSlope (player->mo);

    if (slug)
    {
        /* Twice the standard seven-pellet discharge's mean damage. */
        enum { slugDamage = 2 * 7 * 10 };
        fluidShotDamage = slugDamage;
        la_freeaim = bulletfree;
        P_BulletAttack(player->mo, player->mo->angle, MISSILERANGE, bulletslope, slugDamage);
    }
    else
        for (i=0 ; i<7 ; i++)
            P_GunShot (player->mo, false);
    P_EndShotgunDischarge(player->mo);
    Arcade_EndShot();
    if (R_MuzzleFlash) R_MuzzleFlash(player->mo, player->readyweapon, -1);
}



//
// A_FireShotgun2
//
void
A_FireShotgun2
( player_t*	player,
  pspdef_t*	psp ) 
{
    fluidShotDamage = 0;

    int		i;
    angle_t	angle;
    int		damage;
		
	
    const int hellfire=P_FluidAmmoSelected(player)==FA_HELLFIRE;
    if(P_FluidAmmoBlocksAttack(player)||(hellfire&&!P_HellfireConsume(player)))return;
    if(!P_WcfPlaySound(player)) S_StartSound (player->mo, sfx_dshtgn);
    P_SetMobjState (player->mo, S_PLAY_ATK2);

    P_PhotoEvent(1,player->mo);
    Arcade_Shot(player);
    if(!hellfire)player->ammo[weaponinfo[player->readyweapon].ammo]-=2;

    P_SetPsprite (player,
		  ps_flash,
		  weaponinfo[player->readyweapon].flashstate);

    if(hellfire){
        P_BulletSlope(player->mo);
        P_HellfireBegin(player->mo);
        /* Five short-range game-space traces using native SSG spread.
         * Preserve the thermal hit policy (one application per victim).
         * 32 map units/metre is our presentation convention, not IWAD scale. */
        hfVisualCount=0;hfVisualSource=player->mo;
        P_HellfirePellets(player->mo,bulletslope,P_Random,P_HellfirePelletTrace);
        P_HellfireEnd();fluidShotDamage=FA_HELLFIRE_DAMAGE;Arcade_EndShot();
        if(R_MuzzleFlash)R_MuzzleFlash(player->mo,player->readyweapon,-1);
        hfVisualSource=NULL;hfVisualCount=0;
        return;
    }
    P_WeakpointBeginShot(player->mo,wp_supershotgun);
    P_BulletSlope (player->mo);
    for (i=0 ; i<20 ; i++)
    {
	damage = 5*(P_Random ()%3+1);
    fluidShotDamage += damage;
	angle = player->mo->angle;
	angle += (P_Random()-P_Random())<<19;
	la_freeaim = bulletfree;
	P_BulletAttack (player->mo,
		      angle,
		      MISSILERANGE,
		      bulletslope + ((P_Random()-P_Random())<<5), damage);
    }
    P_EndShotgunDischarge(player->mo);
    Arcade_EndShot();
    if (R_MuzzleFlash) R_MuzzleFlash(player->mo, player->readyweapon, -1);
}


//
// A_FireCGun
//
void
A_FireCGun
( player_t*	player,
  pspdef_t*	psp ) 
{
    if(!P_WcfPlaySound(player)) S_StartSound (player->mo, sfx_pistol);

    if (!player->ammo[weaponinfo[player->readyweapon].ammo])
	return;
		
    fluidShotDamage = 0;

    P_SetMobjState (player->mo, S_PLAY_ATK2);
    P_PhotoEvent(1,player->mo);
    Arcade_Shot(player);
    player->ammo[weaponinfo[player->readyweapon].ammo]--;

    P_SetPsprite (player,
		  ps_flash,
		  weaponinfo[player->readyweapon].flashstate
		  + psp->state
		  - &states[S_CHAIN1] );

    P_WeakpointBeginShot(player->mo,wp_chaingun);
    P_BulletSlope (player->mo);
	
    P_GunShot (player->mo, !player->refire && P_WcfActive(player)!=4 && P_WcfActive(player)!=5);
    P_WeakpointEndShot();
    Arcade_EndShot();
    if (R_MuzzleFlash) R_MuzzleFlash(player->mo, player->readyweapon, -1);
}



//
// ?
//
void A_Light0 (player_t *player, pspdef_t *psp)
{
    player->extralight = 0;
}

void A_Light1 (player_t *player, pspdef_t *psp)
{
    player->extralight = 1;
}

void A_Light2 (player_t *player, pspdef_t *psp)
{
    player->extralight = 2;
}


//
// A_BFGSpray
// Spawn a BFG explosion on every monster in view
//
void A_BFGSpray (mobj_t* mo) 
{
    mobj_t *groundHits[40];
    int groundHitCount=0;
    int			i;
    int			j;
    int			damage;
    angle_t		an;
    // Old native saves did not preserve projectile ownership.
    if (!mo->target) return;
	
    // offset angles from its attack angle
    for (i=0 ; i<40 ; i++)
    {
	an = mo->angle - ANG90/2 + ANG90/40*i;

	// mo->target is the originator (player)
	//  of the missile
	P_AimLineAttack (mo->target, an, 16*64*FRACUNIT);

	if (!linetarget)
	    continue;

        // Forty spray rays can hit one monster; excavate its support once.
        for(j=0;j<groundHitCount&&groundHits[j]!=linetarget;++j){}
        if(j==groundHitCount){
            groundHits[groundHitCount++]=linetarget;
            SV_ActorGroundImpact(mo,linetarget);
        }
	if (R_BFGHit) R_BFGHit(mo,linetarget);
	P_SpawnMobj (linetarget->x,
		     linetarget->y,
		     linetarget->z + (linetarget->height>>2),
		     MT_EXTRABFG);
	
	damage = 0;
	for (j=0;j<15;j++)
	    damage += (P_Random()&7) + 1;

	Arcade_Impact(mo,mo->target,linetarget);
	P_WeakpointBFGTracer(mo,linetarget,damage);
    }
}


//
// A_BFGsound
//
void
A_BFGsound
( player_t*	player,
  pspdef_t*	psp )
{
    S_StartSound (player->mo, sfx_bfg);
}



//
// P_SetupPsprites
// Called at start of level for each player.
//
void P_SetupPsprites (player_t* player) 
{
    int	i;
	
    // remove all psprites
    for (i=0 ; i<NUMPSPRITES ; i++)
	player->psprites[i].state = NULL;
		
    // spawn the gun
    player->pendingweapon = player->readyweapon;
    P_BringUpWeapon (player);
}




//
// P_MovePsprites
// Called every tic by player thinking routine.
//
void P_MovePsprites (player_t* player) 
{
    int		i;
    pspdef_t*	psp;
    state_t*	state;
	
    psp = &player->psprites[0];
    for (i=0 ; i<NUMPSPRITES ; i++, psp++)
    {
	// a null state means not active
	if ( (state = psp->state) )	
	{
	    // drop tic count and possibly change state

	    // a -1 tic count never changes
	    if (psp->tics != -1)	
	    {
		psp->tics--;
                if(i==ps_weapon)P_WcfTickSound(player);
		if (!psp->tics){
                    statenum_t next=psp->state->nextstate;
                    if(i==ps_weapon)next=(statenum_t)P_WcfNextState(player,(int)(psp->state-states),next);
                    /* A borrowed attack sequence returns to its native host ready
                       state, including if its module was disabled mid-recovery. */
                    if(i==ps_weapon&&psp->state==&states[S_PISTOL4]&&next==S_PISTOL&&player->readyweapon==wp_chaingun)
                        next=weaponinfo[player->readyweapon].readystate;
		    P_SetPsprite (player, i, next);
                }
	    }				
	}
    }
    
    player->psprites[ps_flash].sx = player->psprites[ps_weapon].sx;
    player->psprites[ps_flash].sy = player->psprites[ps_weapon].sy;
}


