#!/usr/bin/env python3
"""Validate preserved legacy texels, isolated mips, deterministic facet projection."""
import argparse, math, re
from pathlib import Path
import numpy as np
from generate_phobos_depth import parse_header, make_tiles, RECTS, ROLES, ANCHORS, box_mip


def check_atlas(pilot_header,pilot_glsl,new_header,new_glsl):
    old=parse_header(pilot_header);new=parse_header(new_header);tiles=make_tiles()
    def rects(p):return [tuple(int(float(v)) for v in q.split(',')) for q in re.findall(r'vec4\(([^)]+)\)',p.read_text().split('const vec4 artTraits')[0])]
    legacy=rects(pilot_glsl);assert legacy==rects(new_glsl) and len(legacy)==18
    s=new_glsl.read_text();meta=s.split('const vec4 phobosDepthRects[17]=vec4[](')[1].split(');')[0]
    assert [tuple(map(int,q.split(','))) for q in re.findall(r'vec4\(([^)]+)\)',meta)]==RECTS
    anchors=list(map(float,s.split('const float phobosDepthAnchors[17]=float[](')[1].split(');')[0].split(',')));assert np.allclose(anchors,ANCHORS)
    for ch in range(2):
        off=0
        for l in range(5):
            n=2048>>l;p=16>>l;size=n*n*4
            a=np.frombuffer(old[ch][off:off+size],np.uint8).reshape(n,n,4);b=np.frombuffer(new[ch][off:off+size],np.uint8).reshape(n,n,4);off+=size
            occ=np.zeros((n,n),bool)
            for x,y,w,h in legacy:
                sl=np.s_[(y>>l)-p:((y+h+(1<<l)-1)>>l)+p,(x>>l)-p:((x+w+(1<<l)-1)>>l)+p]
                assert np.array_equal(a[sl],b[sl]);occ[sl]=True
            for i,(x,y,w,h) in enumerate(RECTS):
                x>>=l;y>>=l;w>>=l;h>>=l;sl=np.s_[y-p:y+h+p,x-p:x+w+p];assert x>=p and y>=p and x+w+p<=n and y+h+p<=n and not occ[sl].any()
                tile=tiles[i][ch] if not l else box_mip(tiles[i][ch],l)
                assert np.array_equal(b[sl],np.pad(tile,((p,p),(p,p),(0,0)),mode='edge'));occ[sl]=True
            for c,e in tiles:
                c=c if not l else box_mip(c,l);e=e if not l else box_mip(e,l)
                assert np.all(c[:,:,:3]<=c[:,:,3:4]);assert np.all(e<=c[:,:,3:4])
        assert off==len(old[ch])==len(new[ch])==22347776
    print('PASS: 18 legacy asset footprints at every mip unchanged; 17 new assets and five mips; metadata, padding, mask and coverage alignment; 42.63 MiB combined.')


def hash32(x):
    x&=0xffffffff;x^=x>>16;x=(x*0x7feb352d)&0xffffffff;x^=x>>15;x=(x*0x846ca68b)&0xffffffff;return (x^(x>>16))&0xffffffff

def art_id(index,seed,layer):
    start=(0,3,6,9,13)[layer];size=(3,3,3,4,3)[layer];ring=hash32(seed+layer*131+1618);key=hash32(ring+index*4099);parity=(index+ring)%2;rand=(hash32(key+2*0x9e3779b9)&0xffffff)/16777216
    return start+parity+(2 if parity+2<size and rand>.5 else 0)


def check_projection():
    angles=np.linspace(-math.pi,math.pi,4097);ray=np.stack([np.cos(angles),np.sin(angles)],axis=-1);samples=0;corrected=0
    for layer,(count,radius) in enumerate([(8,144000),(8,72000),(10,36000),(6,12000),(12,3600)]):
        cell=2*math.pi/count;half=math.tan(cell/2);ns=np.stack([np.cos(-(np.arange(count)+.5)*cell),np.sin(-(np.arange(count)+.5)*cell)],axis=-1);ts=np.stack([ns[:,1],-ns[:,0]],axis=-1)
        for mag in [0,.04375*3600/radius,.0875*3600/radius]:
            for heading in np.linspace(0,2*math.pi,12,endpoint=False):
                eye=mag*np.array([math.cos(heading),math.sin(heading)]);proj=ray@eye;dist=np.sqrt(1.-mag*mag+proj*proj)-proj;cyl=eye+ray*dist[:,None];ix=np.floor(np.mod(-np.arctan2(cyl[:,1],cyl[:,0])/(2*math.pi),1)*count).astype(int)%count
                def calc(i):
                    n=ns[i];t=ts[i];den=(ray*n).sum(axis=1);travel=(1-(eye*n).sum(axis=1))/den;hit=eye+ray*travel[:,None];return (hit*t).sum(axis=1),travel
                tx,travel=calc(ix);out=np.abs(tx)>half+1e-12;corrected+=np.count_nonzero(out);ix=np.where(out,(ix+np.where(tx>0,1,-1))%count,ix);tx,travel=calc(ix);den=ray@ns.T;brute=np.min(np.where(den>1e-12,(1-eye@ns.T)/np.maximum(den,1e-12),np.inf),axis=1)
                assert np.max(np.abs(travel-brute))<1e-9;assert np.max(np.abs(tx))<=half+1e-9;samples+=len(ray)
        for seed in range(128):
            ids=[art_id(i,seed,layer) for i in range(count)];assert all(ids[i]!=ids[(i+1)%count] for i in range(count));assert ids==[art_id(i,seed,layer) for i in range(count)]
    print(f'PASS: {samples:,} analytic projection samples, {corrected:,} facet neighbor corrections, bounded five-ring projection and deterministic adjacent selection.')

if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('pilot_header',type=Path);p.add_argument('pilot_glsl',type=Path);p.add_argument('new_header',type=Path);p.add_argument('new_glsl',type=Path);a=p.parse_args();check_atlas(a.pilot_header,a.pilot_glsl,a.new_header,a.new_glsl);check_projection()
