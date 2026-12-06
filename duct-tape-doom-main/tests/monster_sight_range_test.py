#!/usr/bin/env python3
"""Focused native C tests for the actual visual acquisition functions.
Run from any directory: python tests/monster_sight_range_test.py [--sanitize]
Requires a GCC/Clang-compatible C compiler (CC environment variable supported).
World LOS, wake transition, and special effects are mocked; no IWAD needed.
"""
import argparse
import os
from pathlib import Path
import shlex
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
ENGINE = ROOT / 'linuxdoom-1.10'


def between(source, start, stop):
    start_index = source.index(start)
    return source[start_index:source.index(stop, start_index)]


PREAMBLE = r'''
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "doomdef.h"
#include "doomstat.h"
#include "p_local.h"
#include "p_gameplay_effects.h"
#include "p_swarm.h"
#include "p_ammunition.h"
#include "p_abyssal.h"
#include "p_weakpoints.h"
#include "p_patrol.h"
#include "p_solid.h"
#include "r_main.h"
#include "r_state.h"
#include "m_argv.h"
#include "sounds.h"
#include "monster_profile.h"
#include "monster_wake_audit.h"

boolean netgame, deathmatch, demoplayback, demorecording;
int arcade_active, lan_session, leveltime, consoleplayer;
player_t players[MAXPLAYERS];
boolean playeringame[MAXPLAYERS];
fixed_t viewx, viewy;
thinker_t thinkercap;
state_t states[NUMSTATES];
static int patched, solid, sightCalls, sightOK=1, flashlightCalls, lit;
static int wakes, soundWakes, swarmWakes, worldChanges, blind, patrol, forced;
static int idleSkip, idleNegatives;
static angle_t facing;
static mobj_t *forcedTarget;
static sector_t sector;
static subsector_t sub;
static mobj_t playerBody, monster;

int P_SwarmDefinitionsPatched(void){return patched;}
void P_SwarmWorldChanged(void){++worldChanges;}
void P_SwarmForget(mobj_t *a){(void)a;}
void P_SwarmSoundWake(void){++swarmWakes;}
int P_SwarmIdleSkip(mobj_t *a){(void)a;return idleSkip;}
void P_SwarmIdleNegative(mobj_t *a,int last){(void)a;(void)last;++idleNegatives;}
boolean P_Unseen(mobj_t *a){return a==NULL;}
boolean P_CheckSight(mobj_t *a,mobj_t *b){assert(a&&b);++sightCalls;return sightOK;}
int SV_MapMode(void){return solid;}
int M_CheckParm(char *p){(void)p;return 0;}
angle_t R_PointToAngle2(fixed_t a,fixed_t b,fixed_t c,fixed_t d){(void)a;(void)b;(void)c;(void)d;return facing;}
fixed_t P_AproxDistance(fixed_t x,fixed_t y){return abs(x)+abs(y);}
static int flashlight(const mobj_t *a){(void)a;++flashlightCalls;return lit;}
int (*R_FlashlightIlluminates)(const mobj_t*)=flashlight;
int P_HellfireBlind(const mobj_t *a){(void)a;return blind;}
int P_WeakpointBlind(mobj_t *a){(void)a;return 0;}
int P_WeakpointEyeRage(mobj_t *a){(void)a;return 0;}
int P_AbyssalFurious(const mobj_t *a){(void)a;return forced;}
void P_AbyssalFuryTarget(mobj_t *a){a->target=forcedTarget;}
void P_WeakpointFrenzyTarget(mobj_t *a){(void)a;}
boolean P_SetMobjState(mobj_t *a,statenum_t state){a->state=&states[state];return true;}
int P_PatrolWalking(const mobj_t *a){(void)a;return patrol;}
void A_Look(mobj_t *a){(void)a;}
void P_MobjThinker(mobj_t *a){(void)a;}
static void P_WakeSeenTarget(mobj_t *a,int soundWake){assert(a->target);++wakes;soundWakes+=soundWake;}

/* The specialized Slimeworm query uses a mocked local candidate collection. */
static mobj_t *ldQueryActors[2];
static unsigned ldLocal(const mobj_t *a,int r){(void)a;(void)r;return 1;}
static int abLive(const mobj_t *a){return a&&a->health>0&&(a->flags&MF_SHOOTABLE);}
static int ldMonster(const mobj_t *a){return abLive(a)&&!a->player;}
static int ldId(const mobj_t *a){(void)a;return 0;}
'''

CASES = r'''
static const mobjtype_t combat[]={MT_POSSESSED,MT_SHOTGUY,MT_VILE,MT_UNDEAD,
    MT_FATSO,MT_CHAINGUY,MT_TROOP,MT_SERGEANT,MT_SHADOWS,MT_HEAD,MT_BRUISER,
    MT_KNIGHT,MT_SKULL,MT_SPIDER,MT_BABY,MT_CYBORG,MT_PAIN,MT_WOLFSS};
static void setup(mobjtype_t type,int distance){
    memset(&monster,0,sizeof monster);memset(&playerBody,0,sizeof playerBody);
    memset(players,0,sizeof players);memset(playeringame,0,sizeof playeringame);
    memset(&sector,0,sizeof sector);sub.sector=&sector;
    monster.type=type;monster.info=&mobjinfo[type];monster.health=monster.info->spawnhealth;
    monster.flags=monster.info->flags;monster.subsector=&sub;monster.lastlook=0;
    monster.state=&states[monster.info->spawnstate];monster.state->action.acp1=(actionf_p1)A_Look;
    monster.thinker.function.acp1=(actionf_p1)P_MobjThinker;
    thinkercap.next=thinkercap.prev=&monster.thinker;monster.thinker.next=monster.thinker.prev=&thinkercap;
    playerBody.player=&players[0];playerBody.health=100;playerBody.flags=MF_SHOOTABLE;
    playerBody.subsector=&sub;playerBody.x=distance*FRACUNIT;
    players[0].health=100;players[0].mo=&playerBody;players[0].playerstate=PST_LIVE;playeringame[0]=true;
    netgame=deathmatch=demoplayback=demorecording=false;arcade_active=lan_session=patched=0;
    sightCalls=flashlightCalls=wakes=soundWakes=swarmWakes=lit=blind=patrol=forced=idleSkip=idleNegatives=0;
    sightOK=1;facing=0;leveltime=0;P_SmartAIConfigure(1,0,0);P_SmartAIReset();
}
static void test_species_and_boundaries(void){
    static const int radii[]={512,1024,2048,4096};
    for(unsigned i=0;i<sizeof combat/sizeof combat[0];++i){
        for(int mode=1;mode<=4;++mode){
            const int radius=radii[mode-1];setup(combat[i],radius);P_SmartAIConfigure(mode,0,0);
            assert(P_SmartAIVisualRange(&monster,&playerBody));
            ++playerBody.x;assert(!P_SmartAIVisualRange(&monster,&playerBody));
            playerBody.x=-radius*FRACUNIT;assert(P_SmartAIVisualRange(&monster,&playerBody));
            --playerBody.x;assert(!P_SmartAIVisualRange(&monster,&playerBody));
            playerBody.x=radius*FRACUNIT;playerBody.y=1;assert(!P_SmartAIVisualRange(&monster,&playerBody));
            playerBody.x=0;playerBody.y=radius*FRACUNIT;playerBody.z=INT32_MAX;
            assert(P_SmartAIVisualRange(&monster,&playerBody));
            monster.x=INT32_MIN;playerBody.x=INT32_MAX;assert(!P_SmartAIVisualRange(&monster,&playerBody));
            P_SmartAIConfigure(0,0,0);assert(P_SmartAIVisualRange(&monster,&playerBody));
        }
    }
    setup(MT_TROOP,513);monster.flags&=~MF_COUNTKILL;assert(!P_SmartAIVisualRange(&monster,&playerBody));
    setup(MT_BOSSSPIT,10000);assert(P_SmartAIVisualRange(&monster,&playerBody));
    setup(MT_BOSSBRAIN,10000);assert(P_SmartAIVisualRange(&monster,&playerBody));
    setup(MT_KEEN,10000);assert(P_SmartAIVisualRange(&monster,&playerBody));
    setup(MT_BARREL,10000);assert(P_SmartAIVisualRange(&monster,&playerBody));
    setup(MT_TROOP,513);playerBody.player=NULL;assert(P_SmartAIVisualRange(&monster,&playerBody));
}
static void test_acquisition_paths(void){
    for(solid=0;solid<=1;++solid){
        for(unsigned i=0;i<sizeof combat/sizeof combat[0];++i){
            setup(combat[i],513);P_LookAction(&monster);assert(!wakes&&!sightCalls&&!flashlightCalls&&!monster.target);
            assert(P_SmartAIStats().rangeRejected>0);
            setup(combat[i],512);P_LookAction(&monster);assert(wakes==1&&sightCalls==1&&monster.target==&playerBody);
            setup(combat[i],513);assert(!P_LookForPlayers(&monster,true));assert(!sightCalls&&!monster.target);
            playerBody.x=512*FRACUNIT;assert(P_LookForPlayers(&monster,true));assert(sightCalls==1);
            setup(combat[i],513);monster.flags|=MF_AMBUSH;sector.soundtarget=&playerBody;P_LookAction(&monster);
            assert(!wakes&&!sightCalls&&!monster.target);
            setup(combat[i],512);monster.flags|=MF_AMBUSH;sector.soundtarget=&playerBody;P_LookAction(&monster);
            assert(wakes==1&&soundWakes==1&&sightCalls==1);
            setup(combat[i],513);monster.flags&=~MF_AMBUSH;sector.soundtarget=&playerBody;P_LookAction(&monster);
            assert(wakes==1&&soundWakes==1&&!sightCalls);
            setup(combat[i],513);lit=1;P_LookAction(&monster);assert(!wakes&&!sightCalls&&!flashlightCalls);
            setup(combat[i],512);lit=1;assert(P_FlashlightAwarenessTarget(&monster,NULL,&(look_sight_t){0},&(int){0})==&playerBody);
            assert(sightCalls==1&&flashlightCalls==1);
            setup(combat[i],513);P_RevealStealthAttack(&playerBody);assert(!wakes&&!sightCalls);
            playerBody.x=512*FRACUNIT;P_RevealStealthAttack(&playerBody);assert(wakes==1&&sightCalls==1);
        }
        setup(MT_TROOP,513);patrol=1;P_PatrolAwareness(&monster);assert(!wakes&&!sightCalls);
        playerBody.x=512*FRACUNIT;P_PatrolAwareness(&monster);assert(wakes==1&&sightCalls==1);
        setup(MT_CYBORG,512);sightOK=0;P_LookAction(&monster);assert(!wakes&&sightCalls==2); /* native two-attempt search */
        setup(MT_CYBORG,513);P_SmartAIConfigure(0,0,0);P_LookAction(&monster);assert(wakes==1&&sightCalls==1);
        setup(MT_BOSSSPIT,5000);P_LookAction(&monster);assert(wakes==1&&sightCalls==1);
        setup(MT_TROOP,513);forced=1;forcedTarget=&playerBody;P_LookAction(&monster);assert(monster.target==&playerBody&&!sightCalls);
        setup(MT_TROOP,512);monster.flags|=MF_AMBUSH;sector.soundtarget=&playerBody;sightOK=0;
        P_LookAction(&monster);assert(!wakes&&sightCalls==1); /* actual false LOS reused */
    }
}
static void test_compatibility_and_independence(void){
    for(int mode=0;mode<6;++mode){
        setup(MT_CYBORG,513);
        switch(mode){case 0:netgame=true;break;case 1:lan_session=1;break;case 2:deathmatch=true;break;
            case 3:demoplayback=true;break;case 4:demorecording=true;break;case 5:arcade_active=1;break;}
        assert(P_SmartAIVisualRange(&monster,&playerBody));
    }
    setup(MT_CYBORG,513);patched=1;assert(P_SmartAIVisualRange(&monster,&playerBody));
    setup(MT_CYBORG,2000);P_SmartAIConfigure(0,1,1);int deferred=0;
    assert(smartVisual(&monster,&playerBody,&deferred)&&!deferred);
    P_SmartAIConfigure(1,1,1);assert(!smartVisual(&monster,&playerBody,&deferred)&&!deferred);
    setup(MT_TROOP,2000);P_SmartAIConfigure(0,1,0);smart_sight_t *entry=&smartSight[smartBucket(&monster)];
    entry->actor=&monster;entry->checked=1;entry->last=1;leveltime=2;deferred=0;
    assert(!smartVisual(&monster,&playerBody,&deferred)&&deferred);
    /* Public reacquisition still bypasses optional idle scheduling. */
    assert(P_LookForPlayers(&monster,true)&&sightCalls==1);
    setup(MT_TROOP,2000);monster.spawnpoint.type=monster.info->doomednum;P_SmartAIConfigure(0,0,1);
    smartPopulation=1001;smart_group_t *group=&smartGroups[smartCell(&monster.spawnpoint)];group->population=4;group->admitted=1;
    deferred=0;assert(!smartVisual(&monster,&playerBody,&deferred)&&deferred);
    P_SmartAIConfigure(1,0,0);assert(!P_SmartAIVisualRange(&monster,&playerBody));
    const int old=worldChanges;P_SmartAIConfigure(4,0,0);assert(worldChanges==old+1);
    assert(P_SmartAIVisualRange(&monster,&playerBody));
    P_SmartAIConfigure(99,0,0);assert(P_SmartAIVisualRange(&monster,&playerBody));
    setup(MT_TROOP,512);ldQueryActors[0]=&playerBody;++playerBody.x;
    ldWormTarget(&monster);assert(!monster.target&&!sightCalls);
    --playerBody.x;ldWormTarget(&monster);assert(monster.target==&playerBody&&sightCalls==1);
    ++playerBody.x;ldWormTarget(&monster);assert(monster.target==&playerBody&&sightCalls==2);
}
int main(void){test_species_and_boundaries();test_acquisition_paths();test_compatibility_and_independence();
    puts("PASS: 18 stock species, 4 radii, classic/solid paths, compatibility, scheduling and Slimeworm");return 0;}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--sanitize', action='store_true')
    args = parser.parse_args()
    enemy = (ENGINE / 'p_enemy.c').read_text()
    env = (ENGINE / 'p_abyssal_environment.inc').read_text()
    info = (ENGINE / 'info.c').read_text()
    pieces = [PREAMBLE, info[info.index('mobjinfo_t mobjinfo[NUMMOBJTYPES] = {'):],
              between(enemy, '// A negative sight result lives only', '// Data.'),
              between(enemy, 'static boolean P_LookBehind(', '//\n// A_KeenDie'),
              between(enemy, 'static mobj_t *P_FlashlightAwarenessTarget(', '// Shared wake transition:'),
              between(enemy, 'static void P_PatrolAwareness(', 'void A_Chase(mobj_t *actor);'),
              between(enemy, 'static void P_RevealStealthAttack(mobj_t *target)\n{', '//\n// A_Chase'),
              between(env, 'static int64_t ldDistance2(', 'static int ldMonster('),
              between(env, 'static void ldWormTarget(', '/* Corpse movement'), CASES]
    with tempfile.TemporaryDirectory() as tmp:
        src, exe = Path(tmp) / 'sight_test.c', Path(tmp) / 'sight_test'
        src.write_text('\n'.join(pieces))
        command = shlex.split(os.environ.get('CC', 'cc')) + ['-std=gnu11', '-DDOOM_PORTABLE', '-O1', '-g',
            '-I', str(ENGINE), '-I', str(ROOT / 'platform')]
        if args.sanitize:
            command += ['-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-fno-sanitize-recover=all']
        subprocess.run(command + [str(src), '-o', str(exe)], check=True)
        subprocess.run([str(exe)], check=True)


if __name__ == '__main__':
    main()
