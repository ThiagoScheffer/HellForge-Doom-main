#!/usr/bin/env python3
"""Run focused C/C++ fixtures and optionally Mesa shader regressions.
Usage: python tests/validate_visor_equipment.py [--mesa]
Requires GCC-compatible cc/c++ (or set CC/CXX); Mesa is optional, not Vulkan/MSL.
"""
from pathlib import Path
import argparse, os, shlex, subprocess, sys, tempfile
root=Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--mesa',action='store_true')
args=parser.parse_args()
cc=shlex.split(os.environ.get('CC','gcc'));cxx=shlex.split(os.environ.get('CXX','g++'))
def run(cmd):subprocess.run(cmd,cwd=root,check=True)
with tempfile.TemporaryDirectory(prefix='hellforge-visor-') as tmp:
    for source,compiler,flags in [('equipment_inventory_test.c',cc,['-std=gnu11']),('equipment_scanner_test.c',cc,['-std=gnu11']),('visor_policy_test.cpp',cxx,['-std=c++17'])]:
        output=str(Path(tmp)/Path(source).stem)
        run(compiler+flags+['-Wall','-Wextra','-fsanitize=undefined','-Ilinuxdoom-1.10','tests/'+source,'-lm','-o',output]);run([output])
    for file in ('p_user','p_inter','g_game','p_map','r_main','d_main'):
        extra=['-include','linuxdoom-1.10/i_system.h'] if file=='r_main' else ['-include','unistd.h','-include','stdlib.h','-include','sys/stat.h'] if file=='d_main' else []
        run(cc+['-std=gnu11','-Werror=implicit-function-declaration','-fsyntax-only','-Ilinuxdoom-1.10','-Iplatform']+extra+['linuxdoom-1.10/'+file+'.c'])
    header=Path(tmp)/'abi.cpp';header.write_text('#include "platform/scene3d.h"\nint main(){static_assert(sizeof(doom3d::Uniforms)==448);}\n')
    run(cxx+['-std=c++17','-I.','-Ilinuxdoom-1.10','-Iplatform',str(header),'-fsyntax-only'])
if args.mesa:
    for file in ('atmospheric_light_mesa_test.py','eclipse_lighting_mesa_test.py','visor_mesa_test.py'):
        run([sys.executable,'tests/'+file])
print('PASS focused visor/equipment validation; native engine build and WAD playtest remain separate')
