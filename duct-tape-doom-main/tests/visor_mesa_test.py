#!/usr/bin/env python3
"""Synthetic presentation test using the actual visor shader and existing Mesa harness."""
from pathlib import Path
import runpy
# Includes the original disabled optical baseline and independent signals tests.
globals().update({k:v for k,v in runpy.run_path(str(Path(__file__).with_name('optical_halo_mesa_test.py'))).items() if not k.startswith('__')})
texture(0,W,H,[v for y in range(H) for x in range(W) for v in (x/(W-1),y/(H-1),.4,1.)])
def render_visor(curve=0,edge=0,wet=0,stain=0,enabled=1,crimson=0):
    cam=[0.]*112;ubo(1,cam);photo=[0.]*36;photo[12:16]=[0,0,W,H]
    photo[28:32]=[curve,edge,wet,stain];photo[32:36]=[.6,0,.2,enabled+crimson if enabled else 0];ubo(2,photo)
    use(progs[0]);draw(4,0,3);arr=(F*(W*H*4))();read(0,0,W,H,0x1908,0x1406,arr);return arr
base=render_visor(enabled=0);clean=render_visor();curved=render_visor(curve=.04);edge=render_visor(edge=1);wet=render_visor(wet=1);red=render_visor(wet=1,crimson=1);stain=render_visor(stain=1)
assert max(abs(a-b) for a,b in zip(base,clean))<1e-6
assert max(abs(a-b) for a,b in zip(base,curved))>.005
center=(H//2*W+W//2)*4
assert max(abs(base[center+i]-curved[center+i]) for i in range(4))<1e-6
assert max(abs(base[center+i]-stain[center+i]) for i in range(4))<1e-6
assert edge[(W-1)*4]<base[(W-1)*4]
assert max(abs(a-b) for a,b in zip(clean,wet))>.005
assert max(abs(a-b) for a,b in zip(red,wet))>.005
assert max(abs(a-b) for a,b in zip(clean,stain))>.005
assert render_visor(.04,1,1,1,enabled=0)[:]==base[:]
print('PASS visor: clean parity, curvature, stable center, glass shading, water/crimson tracks, peripheral contamination and master off')
