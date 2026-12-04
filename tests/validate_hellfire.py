#!/usr/bin/env python3
"""Focused isolated regression suite; not a full native engine build."""
import argparse, os, pathlib, shlex, subprocess, tempfile
p=argparse.ArgumentParser();p.add_argument('--ubsan',action='store_true');a=p.parse_args()
root=pathlib.Path(__file__).resolve().parents[1];os.chdir(root)
cc=shlex.split(os.environ.get('CC','cc'));cxx=shlex.split(os.environ.get('CXX','c++'))
flags=['-Ilinuxdoom-1.10','-Iplatform'];san=['-fsanitize=undefined','-fno-sanitize-recover=all'] if a.ubsan else []
def run(cmd):subprocess.run(cmd,check=True)
for name in ['p_pspr','p_user','p_map','p_enemy','p_tick','p_setup','p_mobj','p_inter','g_game']:
 run(cc+['-std=gnu11','-w','-fsyntax-only']+flags+['linuxdoom-1.10/'+name+'.c']);print('PASS: syntax '+name,flush=True)
for name in ['linuxdoom-1.10/p_ammunition.cpp','platform/fluid_weapons.cpp']:
 run(cxx+['-std=c++17','-fsyntax-only']+flags+[name]);print('PASS: syntax '+name,flush=True)
with tempfile.TemporaryDirectory() as d:
 for name,cpp,extra in [('hellfire_native_test',True,['linuxdoom-1.10/p_ammunition.cpp']),('hellfire_animation_test',True,['platform/fluid_weapons.cpp']),('hellfire_dropitems_test',False,[]),('hellfire_legacy_drop_policy_test',False,[]),('hellfire_legacy_night_test',True,[]),('hellfire_legacy_drop_visual_test',True,[])]:
  target=str(pathlib.Path(d)/name);src='tests/'+name+('.cpp' if cpp else '.c')
  run((cxx if cpp else cc)+(['-std=c++17'] if cpp else ['-std=gnu11','-w'])+flags+san+[src]+extra+['-o',target,'-lm']);run([target])
print('PASS: all focused Hellfire and legacy fixtures')
