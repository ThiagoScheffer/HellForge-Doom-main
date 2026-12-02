#!/usr/bin/env python3
"""Offline checks for the Phobos pilot. Run against baseline + expanded headers.
No GPU or game assertions are made by this script.
"""
import argparse, math, re, zlib
from pathlib import Path
import numpy as np
from generate_phobos_districts import parse_original, district, RECTS, box_mip

def parse_new(path):
    s=path.read_text(); assert 'width=2048, height=2048, levels=5' in s
    out=[]
    for name in ['color','emission']:
        a=re.search(r'unsigned char '+name+r'\[\]=\{(.*?)\};',s,re.S)
        out.append(zlib.decompress(bytes(int(h,16) for h in re.findall(r'0x([0-9a-fA-F]{2})',a[1]))))
    return out

def check_atlas(old,new):
    tiles=[district(i) for i in range(4)]
    for ch in range(2):
        oldoff=newoff=0
        for l in range(5):
            w=2048>>l; oh=1424>>l; h=w
            on=oh*w*4; nn=h*w*4
            arr=np.frombuffer(new[ch][newoff:newoff+nn],np.uint8).reshape(h,w,4)
            assert arr[:oh].tobytes()==old[ch][oldoff:oldoff+on],(ch,l,'legacy bytes differ')
            for i,(x,y,tw,th) in enumerate(RECTS):
                p=16>>l;x>>=l;y>>=l;tw>>=l;th>>=l
                tile=tiles[i][ch] if l==0 else box_mip(tiles[i][ch],l)
                assert x-p>=0 and y-p>=oh and x+tw+p<=w and y+th+p<=h
                assert np.array_equal(arr[y-p:y+th+p,x-p:x+tw+p],np.pad(tile,((p,p),(p,p),(0,0)),mode='edge'))
                if ch==0: assert np.all(tile[:,:,:3]<=tile[:,:,3:4]) # premultiplied color
            oldoff+=on;newoff+=nn
        assert oldoff==len(old[ch]); assert newoff==len(new[ch])==22347776
    for c,e in tiles:
        assert np.all(e[c[:,:,3]==0]==0)
        assert np.all(c[240:247,3:-3,3]==255)
        for l in range(1,5):
            cm=box_mip(c,l);em=box_mip(e,l);assert np.all(em[cm[:,:,3]==0]==0)
            assert np.all(em<=cm[:,:,3:4])
    print('PASS: 2 atlases, 5 levels, original texels preserved byte-for-byte, 4 new tiles and exact extrusion, premultiplied coverage, mask alignment and level decks.')

def mix(x):
    x&=0xffffffff;x^=x>>16;x=(x*0x7feb352d)&0xffffffff;x^=x>>15;x=(x*0x846ca68b)&0xffffffff;return (x^(x>>16))&0xffffffff

def art_id(index,count,seed,layer):
    ring=mix(seed+layer*131+809*2);key=mix(ring+index*4099);rand=(mix(key+2*0x9e3779b9)&0xffffff)/16777216
    return ((index+ring+layer)%2)*2+int(rand*2)

def check_projection():
    # Verify the exact facet-selection algorithm against a brute-force ray /
    # convex polygon intersection for many angle-eye samples across 3 rings.
    angles=np.linspace(-math.pi,math.pi,4097); ray=np.stack([np.cos(angles),np.sin(angles)],axis=-1)
    samples=0; corrected=0
    for layer,(count,radius) in enumerate([(10,36000),(6,12000),(4,3600)]):
        cell=2*math.pi/count; half=math.tan(cell/2)
        ns=np.stack([np.cos(-(np.arange(count)+.5)*cell),np.sin(-(np.arange(count)+.5)*cell)],axis=-1)
        ts=np.stack([ns[:,1],-ns[:,0]],axis=-1)
        for mag in [0,.04375*3600/radius,.0875*3600/radius]:
            for heading in np.linspace(0,2*math.pi,12,endpoint=False):
                eye=mag*np.array([math.cos(heading),math.sin(heading)])
                proj=ray@eye;dist=np.sqrt(1.-mag*mag+proj*proj)-proj
                cyl=eye+ray*dist[:,None]
                ix=np.floor(np.mod(-np.arctan2(cyl[:,1],cyl[:,0])/(2*math.pi),1)*count).astype(int)%count
                def calc(i):
                    n=ns[i];t=ts[i];den=(ray*n).sum(axis=1);travel=(1-(eye*n).sum(axis=1))/den
                    hit=eye+ray*travel[:,None];return (hit*t).sum(axis=1),travel
                tx,travel=calc(ix);out=np.abs(tx)>half+1e-12;corrected+=np.count_nonzero(out)
                ix=np.where(out,(ix+np.where(tx>0,1,-1))%count,ix);tx,travel=calc(ix)
                den=ray@ns.T; brute=np.min(np.where(den>1e-12,(1-eye@ns.T)/np.maximum(den,1e-12),np.inf),axis=1)
                assert np.max(np.abs(travel-brute))<1e-9
                assert np.max(np.abs(tx))<=half+1e-9
                samples+=len(ray)
        for seed in [0,1,17,65535]:
            ids=[art_id(i,count,seed,layer) for i in range(count)]
            assert all(ids[i]!=ids[(i+1)%count] for i in range(count))
            assert ids==[art_id(i,count,seed,layer) for i in range(count)]
    print(f'PASS: {samples:,} ray/eye samples, {corrected:,} neighbor corrections; exact tangent-plane intersections, wrap seam and no adjacent identical districts.')

def main():
    p=argparse.ArgumentParser();p.add_argument('original_header',type=Path);p.add_argument('new_header',type=Path);a=p.parse_args()
    check_atlas(parse_original(a.original_header),parse_new(a.new_header));check_projection()
if __name__=='__main__':main()
