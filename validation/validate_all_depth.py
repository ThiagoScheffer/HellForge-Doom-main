#!/usr/bin/env python3
"""Validate final atlas against the approved Phobos depth overlay and facet geometry."""
import argparse, re, sys, math
from pathlib import Path
import numpy as np
root=Path(__file__).resolve().parent.parent
sys.path.insert(0,str(root/'tools/dystopian'))
from generate_all_dystopian import PHOBOS, SHAPES, ANCHORS, layout, parse_header
from validate_phobos_depth import hash32

def verify(old_path,new_path,meta):
    old=parse_header(old_path);new=parse_header(new_path);s=meta.read_text();rects=layout()
    def rects_in(name):return [tuple(map(int,q.split(','))) for q in re.findall(r'vec4\(([^)]+)\)',s.split(name)[1].split(');')[0])]
    assert rects_in('const vec4 depthRects[48]=vec4[](')==rects
    assert rects_in('const vec4 phobosDepthRects[17]=vec4[](')==PHOBOS
    assert np.allclose([float(v) for v in s.split('const float depthAnchors[12]=float[](')[1].split(');')[0].split(',')],ANCHORS)
    sources=[tuple(map(float,q.split(','))) for q in re.findall(r'vec3\(([^)]+)\)',s.split('const vec3 depthSmoke[144]=vec3[](')[1].split(');')[0])]
    assert len(sources)==144
    for i,(x,y,t) in enumerate(sources):
        if x>=0:assert 24<=i//3<36 and 0<=x<=1 and 0<=y<=1 and t in (0,1)
        else:assert (x,y,t)==(-1,-1,0)
    off=0
    for l in range(5):
        n=2048>>l;pad=16>>l;length=n*n*4
        c,e=[np.frombuffer(v[off:off+length],np.uint8).reshape(n,n,4) for v in new]
        orig=[np.frombuffer(v[off:off+length],np.uint8).reshape(n,n,4) for v in old];off+=length
        occ=np.zeros((n,n),bool)
        for i,(x,y,w,h) in enumerate(PHOBOS+rects):
            x>>=l;y>>=l;w>>=l;h>>=l;sl=np.s_[y-pad:y+h+pad,x-pad:x+w+pad];assert x>=pad and y>=pad and x+w+pad<=n and y+h+pad<=n and not occ[sl].any();occ[sl]=True
            if i<len(PHOBOS):assert np.array_equal(c[sl],orig[0][sl]) and np.array_equal(e[sl],orig[1][sl]),(i,l)
            else:
                for arr in (c,e):
                    assert np.array_equal(arr[sl],np.pad(arr[y:y+h,x:x+w],((pad,pad),(pad,pad),(0,0)),mode='edge'))
            assert np.all(c[sl][:,:,:3]<=c[sl][:,:,3:4]);assert np.all(e[sl]<=c[sl][:,:,3:4]);
        assert not c[~occ].any() and not e[~occ].any()
    assert all(len(x)==off==22347776 for x in old+new)
    print('PASS: 65 atlas entries; 17 approved Phobos padded regions unchanged in both atlases at all 5 mips; 48 new padded entries, nonoverlap, coverage/mask bounds, metadata and smoke source bounds; 42.625 MiB.')

def geometry():
    # The new profiles use exactly the same tested facet solver, with these ring counts.
    counts=[(8,8,10,6,12),(8,10,10,6,12),(8,8,10,6,12),(8,8,10,6,12)]
    radii=(144000,72000,36000,12000,3600);angles=np.linspace(-math.pi,math.pi,4097);ray=np.stack([np.cos(angles),np.sin(angles)],axis=-1);samples=0
    for profile,cs in enumerate(counts,3):
        for layer,(count,radius) in enumerate(zip(cs,radii)):
            cell=2*math.pi/count;half=math.tan(cell/2);ns=np.stack([np.cos(-(np.arange(count)+.5)*cell),np.sin(-(np.arange(count)+.5)*cell)],axis=-1);ts=np.stack([ns[:,1],-ns[:,0]],axis=-1)
            for mag in (0,.04375*3600/radius,.0875*3600/radius):
                for heading in np.linspace(0,2*math.pi,8,endpoint=False):
                    eye=mag*np.array([math.cos(heading),math.sin(heading)]);proj=ray@eye;dist=np.sqrt(1-mag*mag+proj*proj)-proj;cyl=eye+ray*dist[:,None];ix=np.floor(np.mod(-np.arctan2(cyl[:,1],cyl[:,0])/(2*math.pi),1)*count).astype(int)%count
                    def calc(i):
                        n=ns[i];t=ts[i];den=(ray*n).sum(axis=1);travel=(1-(eye*n).sum(axis=1))/den;hit=eye+ray*travel[:,None];return (hit*t).sum(axis=1),travel
                    tx,travel=calc(ix);out=np.abs(tx)>half+1e-12;ix=np.where(out,(ix+np.where(tx>0,1,-1))%count,ix);tx,travel=calc(ix);den=ray@ns.T;brute=np.min(np.where(den>1e-12,(1-eye@ns.T)/np.maximum(den,1e-12),np.inf),axis=1)
                    assert np.max(np.abs(travel-brute))<1e-9 and np.max(np.abs(tx))<=half+1e-9;samples+=len(ray)
            for seed in range(128):
                ring=hash32(seed+layer*131+809*profile);start=(0,2,4,6,9)[layer];size=(2,2,2,3,2)[layer]
                def select(i):
                    key=hash32(ring+i*4099);parity=(i+ring)%2;rand=(hash32(key+2*0x9e3779b9)&0xffffff)/16777216
                    return start+parity+(2 if parity+2<size and rand>.5 else 0)
                ids=[select(i) for i in range(count)];assert all(start<=i<start+size for i in ids);assert all(ids[i]!=ids[(i+1)%count] for i in range(count));assert ids==[select(i) for i in range(count)]
    print(f'PASS: {samples:,} analytic projection samples, four profile count tables, 128 seeds per ring and wrapped adjacency.')
if __name__=='__main__':
    ap=argparse.ArgumentParser();ap.add_argument('approved_header',type=Path);a=ap.parse_args();p=root/'duct-tape-doom-main/platform';verify(a.approved_header,p/'scene3d/dystopian_art.generated.h',p/'shaders/dystopian_art.generated.glsl');geometry()
