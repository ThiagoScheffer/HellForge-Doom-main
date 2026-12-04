#!/usr/bin/env python3
"""Focused native and optional Mesa validation; no SDL3/IWAD required."""
import argparse, os, subprocess, sys, tempfile
from pathlib import Path
root=Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser();parser.add_argument('--ubsan',action='store_true');parser.add_argument('--mesa',action='store_true');args=parser.parse_args()
cc=os.environ.get('CC','gcc');cxx=os.environ.get('CXX','g++')
flags=['-fsanitize=undefined','-fno-sanitize-recover=all'] if args.ubsan else []
def run(*cmd):
    print('+',' '.join(map(str,cmd)),flush=True);subprocess.run(cmd,cwd=root,check=True)
for f in ['p_user.c','p_map.c','p_inter.c']:
    run(cc,'-std=gnu11','-fsyntax-only','-Ilinuxdoom-1.10','-Iplatform','linuxdoom-1.10/'+f)
with tempfile.TemporaryDirectory() as d:
    for name,compiler,std,include in [('inventory',cc,'gnu11','linuxdoom-1.10'),('scanner',cc,'gnu11','linuxdoom-1.10'),('hud',cxx,'c++17','platform')]:
        src='tests/equipment_rework_'+name+'_test.'+('cpp' if name=='hud' else 'c');exe=str(Path(d)/name)
        run(compiler,'-std='+std,'-I'+include,*flags,src,'-lm','-o',exe);run(exe)
if args.mesa:run(sys.executable,'tests/equipment_rework_shader_test.py')
print('PASS focused equipment rework validation')
