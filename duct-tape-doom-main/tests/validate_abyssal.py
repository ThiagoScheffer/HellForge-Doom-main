#!/usr/bin/env python3
"""Focused native syntax/registry validation; optional adapted Mesa GLSL compilation.
Requires GCC/G++ (or CC/CXX overrides), no SDK, IWAD or root build registration.
"""
import argparse, os, shlex, subprocess, sys, tempfile
from pathlib import Path
root=Path(__file__).resolve().parents[1]
args=argparse.ArgumentParser();args.add_argument('--mesa',action='store_true');args.add_argument('--ubsan',action='store_true');opt=args.parse_args()
cc=shlex.split(os.environ.get('CC','gcc'));cxx=shlex.split(os.environ.get('CXX','g++'))
inc=['-Ilinuxdoom-1.10','-Iplatform']
def run(cmd):subprocess.run(cmd,cwd=root,check=True)
files=['p_mobj','p_inter','p_map','p_enemy','p_tick','p_setup','g_game','p_fluid']
for f in files:run(cc+['-std=gnu11','-fsyntax-only']+inc+['linuxdoom-1.10/'+f+'.c'])
run(cxx+['-std=c++17','-fsyntax-only']+inc+['linuxdoom-1.10/p_weakpoints.cpp'])
run(cxx+['-std=c++17','-fsyntax-only']+inc+['linuxdoom-1.10/p_encounter.cpp'])
print(f'PASS: {len(files)} native C units and two C++ units syntax',flush=True)
with tempfile.TemporaryDirectory() as td:
    exe=str(Path(td)/('abyssal.exe' if os.name=='nt' else 'abyssal'))
    sanit=['-fsanitize=undefined','-fno-sanitize-recover=all'] if opt.ubsan else []
    run(cc+['-std=gnu11']+inc+sanit+['tests/abyssal_native_test.c','-o',exe]);run([exe])
    policy=str(Path(td)/('night.exe' if os.name=='nt' else 'night'))
    run(cxx+['-std=c++17']+inc+sanit+['tests/abyssal_night_policy_test.cpp','-o',policy]);run([policy])
if opt.mesa:run([sys.executable,'tests/abyssal_shader_test.py'])
