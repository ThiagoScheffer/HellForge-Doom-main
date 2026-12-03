#!/usr/bin/env python3
"""Run DROPITEMS policy and actual native registry fixture. No IWAD or SDL SDK needed."""
import argparse, os, shlex, subprocess, sys, tempfile
from pathlib import Path
root=Path(__file__).resolve().parents[1]
a=argparse.ArgumentParser();a.add_argument('--ubsan',action='store_true');a.add_argument('--mesa',action='store_true',help='also run unchanged Abyssal shader regressions');opt=a.parse_args()
cc=shlex.split(os.environ.get('CC','gcc'));cxx=shlex.split(os.environ.get('CXX','g++'));inc=['-Ilinuxdoom-1.10','-Iplatform']
sanit=['-fsanitize=undefined','-fno-sanitize-recover=all'] if opt.ubsan else []
def run(cmd):subprocess.run(cmd,cwd=root,check=True)
files=['p_mobj','p_inter','p_map','p_enemy','p_tick','p_setup','g_game','p_fluid']
for f in files:run(cc+['-std=gnu11','-fsyntax-only']+inc+['linuxdoom-1.10/'+f+'.c'])
for f in ['p_weakpoints','p_encounter']:run(cxx+['-std=c++17','-fsyntax-only']+inc+['linuxdoom-1.10/'+f+'.cpp'])
print('PASS: 8 native C and 2 native C++ syntax checks',flush=True)
with tempfile.TemporaryDirectory() as d:
    for name,compiler,std,ext in [('dropitems_policy_test',cc,'gnu11','c'),('dropitems_native_test',cc,'gnu11','c'),('dropitems_visual_test',cxx,'c++17','cpp'),('dropitems_legacy_night_test',cxx,'c++17','cpp')]:
        exe=str(Path(d)/(name+('.exe' if os.name=='nt' else '')))
        run(compiler+['-std='+std]+inc+sanit+[f'tests/{name}.{ext}','-o',exe]);run([exe])
if opt.mesa:run([sys.executable,'tests/dropitems_legacy_shader_test.py'])
