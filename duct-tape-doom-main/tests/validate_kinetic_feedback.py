#!/usr/bin/env python3
"""Focused Kinetic Combat Feedback validation (GCC/Clang-compatible CC/CXX).
No IWAD, SDL or native engine build is needed for these isolated checks.
"""
import os
import shlex
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
CC = shlex.split(os.environ.get('CC', 'cc'))
CXX = shlex.split(os.environ.get('CXX', 'c++'))


def run(command):
    subprocess.run([str(a) for a in command], cwd=ROOT, check=True)


def confirmed_hook_fixture():
    source = (ROOT/'linuxdoom-1.10/p_inter.c').read_text()
    begin = source.index('    /* Presentation only: dispatch once after actual loss')
    end = source.index('    if (!acid && target->type==MT_BARREL', begin)
    block = source[begin:end]
    assert source.count('R_ConfirmedImpact(target, source, lost, region, punch);') == 1
    assert source.index('target->health -= damage;', source.index('healthBefore=target->health;')) < begin
    assert end < source.index('P_KillMobj (source, target', end)
    # Compile the production dispatch block with actual engine record definitions;
    # fixture supplies the inputs, not a duplicate implementation of the policy.
    return r'''
#include "p_weakpoints.h"
#include "r_state.h"
#include <assert.h>
#include <stdio.h>
void (*R_ConfirmedImpact)(const mobj_t*,const mobj_t*,int,int,int);
mobj_t *R_PunchPresentationSource;
int p_wp_bleed_damage, p_wp_dot_damage;
static int calls,lastLost,lastRegion,lastPunch;
static void capture(const mobj_t *t,const mobj_t *s,int lost,int region,int punch){
    assert(t&&s);++calls;lastLost=lost;lastRegion=region;lastPunch=punch;
}
static void dispatch(mobj_t *target,mobj_t *source,mobj_t *inflictor,int healthBefore,
                     int acid,int oilFire,const wp_damage_event_t *anatomicalHit){
''' + block + r'''
}
int main(void){
    mobj_t t={0},s={0},projectile={0};player_t player={0};s.player=&player;
    wp_damage_event_t event={0};event.kind=WP_BULLET;event.impact.region=WP_HEAD;event.impact.confidence=100;
    R_ConfirmedImpact=capture;t.health=40;
    dispatch(&t,&s,&s,50,0,0,&event);assert(calls==1&&lastLost==10&&lastRegion==WP_HEAD&&!lastPunch);
    t.health=-200;dispatch(&t,&s,&projectile,40,0,0,&event);assert(calls==2&&lastLost==40);
    dispatch(&t,&s,&s,0,0,0,&event);assert(calls==2);
    t.health=40;dispatch(&t,&s,&s,40,0,0,&event);assert(calls==2);
    dispatch(&t,&s,&s,50,1,0,&event);dispatch(&t,&s,&s,50,0,1,&event);assert(calls==2);
    p_wp_bleed_damage=1;dispatch(&t,&s,&s,50,0,0,&event);p_wp_bleed_damage=0;assert(calls==2);
    p_wp_dot_damage=1;dispatch(&t,&s,&s,50,0,0,&event);p_wp_dot_damage=0;assert(calls==2);
    dispatch(&t,NULL,NULL,50,0,0,&event);dispatch(&t,&projectile,&projectile,50,0,0,&event);assert(calls==2);
    dispatch(&t,&s,&s,50,0,0,NULL);assert(calls==2);
    R_PunchPresentationSource=&s;event.kind=WP_OTHER;event.impact.confidence=50;
    dispatch(&t,&s,&s,50,0,0,&event);assert(calls==3&&lastPunch&&lastRegion==WP_UNKNOWN);
    dispatch(&t,&s,&projectile,50,0,0,&event);assert(calls==4&&!lastPunch);
    R_PunchPresentationSource=NULL;dispatch(&t,&s,&s,50,0,0,&event);assert(calls==5&&!lastPunch);
    R_ConfirmedImpact=NULL;dispatch(&t,&s,&s,50,0,0,&event);assert(calls==5);
    puts("Confirmed-impact production dispatch fixture passed");return 0;
}
'''


def main():
    run([sys.executable, 'tools/generate_kinetic_impact_pcm.py', '--check'])
    with tempfile.TemporaryDirectory(prefix='hellforge-kinetic-') as temp:
        temp = Path(temp)
        suffix = '.exe' if os.name == 'nt' else ''
        policy, pcm, hook = (temp/(name+suffix) for name in ('policy','pcm','hook'))
        common = ['-O2','-Wall','-Wextra','-Werror']
        run(CXX+['-std=c++17']+common+['tests/kinetic_feedback_policy_test.cpp','-o',policy]);run([policy])
        run(CC+['-std=c11']+common+['tests/kinetic_impact_pcm_test.c','-lm','-o',pcm]);run([pcm])
        fixture = temp/'confirmed.c';fixture.write_text(confirmed_hook_fixture())
        run(CC+['-std=gnu11','-Ilinuxdoom-1.10',fixture,'-o',hook]);run([hook])
        # r_main.c in the baseline relies on the I_GetTime declaration from
        # its build environment; supply that same existing public header.
        run(CC+['-std=gnu11','-fsyntax-only','-Ilinuxdoom-1.10','-Iplatform','-include','linuxdoom-1.10/i_system.h',
                'linuxdoom-1.10/p_inter.c','linuxdoom-1.10/p_pspr.c','linuxdoom-1.10/r_main.c'])
        header = temp/'settings.cpp'
        header.write_text('#include <cstring>\n#include "platform/scene3d.h"\n#include "platform/settings_layout.h"\nint main(){doom3d::Settings s;return s.kineticFeedback?0:1;}\n')
        run(CXX+['-std=c++17','-fsyntax-only','-I.','-Ilinuxdoom-1.10','-Iplatform',header])
    settings = (ROOT/'platform/settings_panel.cpp').read_text()
    for key in ('feedback','camera','camera_strength','shotgun','super_shotgun','rocket','bfg','body','body_strength','audio','volume','punch'):
        assert settings.count('"kinetic_'+key+'"') == 1, key
    assert 'if(!strncmp(k,"kinetic_",8))return {"Combat","Feedback"};' in (ROOT/'platform/settings_layout.h').read_text()
    print('Native C syntax, public Settings headers and 12 F4 registrations passed')
    print('Focused checks passed; native SDL3 renderer, audio mixing and gameplay are not covered.')

if __name__ == '__main__':
    main()
