#!/usr/bin/env python3
"""Focused validation of Infernal Particle FX. Does not build the SDL3 executable."""
import argparse, os, pathlib, shlex, subprocess, sys, tempfile
p=argparse.ArgumentParser();p.add_argument('--ubsan',action='store_true');p.add_argument('--mesa',action='store_true');a=p.parse_args()
root=pathlib.Path(__file__).resolve().parents[1];os.chdir(root)
cc=shlex.split(os.environ.get('CC','cc'));cxx=shlex.split(os.environ.get('CXX','c++'))
flags=['-Ilinuxdoom-1.10','-Iplatform'];san=['-fsanitize=undefined','-fno-sanitize-recover=all'] if a.ubsan else []
def run(cmd):subprocess.run(cmd,check=True)
with tempfile.TemporaryDirectory() as d:
    for name,cpp in [('infernal_fx_test',True),('infernal_fx_renderer_test',True),('infernal_pellets_test',False),('hellfire_impact_test',True)]:
        target=str(pathlib.Path(d)/name);src='tests/'+name+('.cpp' if cpp else '.c')
        run((cxx if cpp else cc)+(['-std=c++17'] if cpp else ['-std=gnu11'])+['-O1']+flags+san+[src,'-o',target,'-lm']);run([target])
run([sys.executable,'tests/validate_hellfire.py']+(['--ubsan'] if a.ubsan else []))
if a.mesa:run([sys.executable,'tests/infernal_fx_shader_test.py'])
print('PASS: Infernal FX and Fluid Ammunition 2.0 regression suite')
