#!/usr/bin/env python3
"""Bake the approved Inferno panorama into padded, independent premultiplied plates.
Requires numpy, scipy, Pillow. No runtime Python or external assets.
Visible pixels are never repainted; hidden pixels are approximate edge extensions.
"""
from pathlib import Path
import json,zlib,hashlib
import numpy as np
from PIL import Image
from scipy.ndimage import distance_transform_edt, gaussian_filter
ROOT=Path(__file__).resolve().parents[2]
ART=ROOT/'artwork'; OUT=ROOT/'platform'; VAL=ROOT/'validation'
VAL.mkdir(exist_ok=True)
image=np.array(Image.open(ART/'inferno_original.png').convert('RGB'))
ids=np.array(Image.open(ART/'inferno_layer_ids_refined.png').convert('L'))
H,W=ids.shape
assert image.shape==(724,2172,3) and ids.shape==(724,2172) and set(np.unique(ids))==set(range(11))
# Back-to-front painter order. The topmost original surface is always retained.
order=[1,2,3,5,8,10,4,6,9,7]
radii={1:144000,2:100000,3:72000,5:36000,8:36000,10:24000,4:20000,6:12000,9:8000,7:3600}
# Margins cover bounded translation near the visible boundary, not complete hidden geometry.
margin={1:36,2:44,3:25,5:28,8:16,10:15,4:32,6:145,9:18,7:0}
rank=np.zeros(11,np.int8)
for j,i in enumerate(order,1):rank[i]=j
rng=np.random.default_rng(7367)
items=[]; plates={}; masks={}
# Only sky-facing silhouette edges are feathered; internal depth boundaries
# remain opaque. Distant haze benefits from a wider transition.
inside=distance_transform_edt(ids!=0)
for i in order:
    visible=ids==i
    dist,nearest=distance_transform_edt(~visible,return_indices=True)
    hidden=(rank[ids]>rank[i])&(dist<=margin[i])
    # Fill narrow occluded sky-facing or terrain-facing edges with the closest
    # same-layer texels only. Never borrow visible color from another surface.
    filled=image[nearest[0],nearest[1]].copy()
    if hidden.any():
        # Small bounded source-coordinate offsets decorrelate long edge streaks.
        ny=np.clip(nearest[0]+rng.integers(-3,4,ids.shape),0,H-1)
        nx=np.clip(nearest[1]+rng.integers(-3,4,ids.shape),0,W-1)
        valid=hidden&visible[ny,nx]
        filled[valid]=image[ny[valid],nx[valid]]
    filled[visible]=image[visible]
    edge_width=18.0 if i==1 else 2.0
    edge=np.clip(inside/edge_width,0,1)
    edge=edge*edge*(3-2*edge)
    alpha=np.rint(np.where(visible,edge,np.where(hidden,1.0,0.0))*255).astype(np.uint8)
    # Ensure the closest terrain continues downward, as it already meets the
    # image bottom. Other plates keep transparent pixels outside their crop.
    color=np.dstack((np.rint(filled.astype(np.float32)*alpha[...,None]/255.0).astype(np.uint8),alpha))
    # Authoring estimate of luminous lava, red portals and hot fissures.
    # Store a scalar fraction (premultiplied); shader separates surface/radiance.
    rgb=filled.astype(np.float32)/255
    r,g,b=rgb.transpose(2,0,1)
    warm=np.clip((r-.35)/.52,0,1)*np.clip((r-np.maximum(b,g)*.45-.20)/.48,0,1)
    hot=np.clip((g-.12)/.52,0,1)
    glow=np.clip(warm*(.52+.48*hot),0,1)
    if i in (8,9,10):glow*=.07
    if i==1:glow*=.55
    if i==4:glow=np.maximum(glow,np.clip((r-.38)/.60,0,1)*.65)
    emit=np.rint(glow*alpha).astype(np.uint8)
    plates[i]=color; masks[i]=emit
    yy,xx=np.where(alpha>0);x0,y0=xx.min(),yy.min();x1,y1=xx.max()+1,yy.max()+1
    # Add transparent guard pixels where possible; preserve source x/y exactly.
    x0=max(0,int(x0)-2);y0=max(0,int(y0)-2);x1=min(W,int(x1)+2);y1=min(H,int(y1)+2)
    cw,ch=x1-x0,y1-y0
    pad=16; alloc=lambda n:(n+2*pad+15)//16*16
    items.append(dict(id=i,src=[x0,y0,cw,ch],aw=alloc(cw),ah=alloc(ch),radius=radii[i],visible=int(visible.sum()),reconstructed=int(hidden.sum())))
# Shelf packing, with aligned origins and enough padding for 5 levels.
# Search atlas widths; prefer lowest texel count with dimensions <=4096.
def pack(width):
    shelves=[]; placements={}; height=0
    for item in sorted(items,key=lambda i:(-i['aw'],-i['ah'])):
        w,h=item['aw'],item['ah']; found=False
        for s in shelves:
            if s[2]+w<=width and h<=s[1]:
                placements[item['id']]=(s[2],s[0]);s[2]+=w;found=True;break
        if not found:
            if w>width:return None
            placements[item['id']]=(0,height);shelves.append([height,h,w]);height+=h
    if height>4096:return None
    return width*height,width,height,placements
_,AW,AH,locations=min((p for w in range(2240,4097,128) if (p:=pack(w)) is not None),key=lambda p:p[0])
assert AW%16==AH%16==0
color_atlas=np.zeros((AH,AW,4),np.uint8);emit_atlas=np.zeros((AH,AW),np.uint8)
for item in items:
    i=item['id'];sx,sy,w,h=item['src'];x,y=locations[i];px,py=x+16,y+16
    item['atlas']=[px,py,w,h]
    # Extrude only the actual image boundaries, including alpha. Internal
    # transparent guard pixels remain zero, preventing cross-plate bleeding.
    a=plates[i][sy:sy+h,sx:sx+w];b=masks[i][sy:sy+h,sx:sx+w]
    pad=((16,item['ah']-h-16),(16,item['aw']-w-16))
    color_atlas[y:y+item['ah'],x:x+item['aw']]=np.pad(a,pad+((0,0),),mode='edge')
    emit_atlas[y:y+item['ah'],x:x+item['aw']]=np.pad(b,pad,mode='edge')
    assert np.array_equal(a,color_atlas[py:py+h,px:px+w])
# Source-visible non-sky RGB must survive the composite exactly.
comp=np.zeros_like(image);coverage=np.zeros(ids.shape,bool)
for i in order:
    a=plates[i][...,3]>0;comp[a]=plates[i][a,:3];coverage|=a
assert np.array_equal(coverage,ids!=0)
# Opaque interiors retain exact approved RGB; the intentional alpha matte
# changes only sky-facing edges. The original source remains unchanged.
solid=coverage & (inside>=np.where(ids==1,18.0,2.0))
assert np.array_equal(comp[solid],image[solid])
levels=5
def mips(a):
    parts=[a.tobytes()]
    for _ in range(1,levels):
        h,w=a.shape[:2];a=np.rint(a.reshape(h//2,2,w//2,2,*a.shape[2:]).mean(axis=(1,3))).astype(np.uint8);parts.append(a.tobytes())
    return b''.join(parts)
raws=[mips(color_atlas),mips(emit_atlas)]
def array(name,raw):
    compressed=zlib.compress(raw,9);assert zlib.decompress(compressed)==raw
    chunks=[compressed[i:i+12000] for i in range(0,len(compressed),12000)]
    result=''
    for i,chunk in enumerate(chunks):
        result+=f'inline constexpr char {name}_{i}[] =\n'+''.join('"'+''.join(f'\\{v:03o}' for v in chunk[j:j+128])+'"\n' for j in range(0,len(chunk),128))+';\n'
    return result+f'inline constexpr const char *{name}[]={{'+','.join(f'{name}_{i}' for i in range(len(chunks)))+f'}};\ninline constexpr std::size_t {name}PackedBytes={len(compressed)};\n'
header='#pragma once\n// Generated by tools/inferno/generate_inferno.py; do not edit.\n#include <cstddef>\nnamespace inferno_art {\n'
header+=f'inline constexpr int width={AW}, height={AH}, levels={levels};\ninline constexpr std::size_t colorBytes={len(raws[0])}, emissionBytes={len(raws[1])};\n'
header+=array('color',raws[0])+array('emission',raws[1])+'}\n'
(OUT/'scene3d/inferno_art.generated.h').write_text(header)
glsl='// Generated; ordered from far to near. Pixel coordinates in source and atlas.\n'
glsl+=f'const vec2 infernoSourceSize=vec2({W}.0,{H}.0);\nconst vec2 infernoAtlasSize=vec2({AW}.0,{AH}.0);\nconst int infernoPlateCount={len(items)};\n'
for field,name in [('src','infernoSourceRect'),('atlas','infernoAtlasRect')]:
    glsl+=f'const vec4 {name}[{len(items)}]=vec4[]('+','.join('vec4('+','.join(str(float(v)) for v in item[field])+')' for item in items)+');\n'
glsl+='const float infernoRadii[10]=float[]('+','.join(str(float(item['radius'])) for item in items)+');\n'
(OUT/'shaders/inferno_art.generated.glsl').write_text(glsl)
meta=dict(width=AW,height=AH,levels=levels,source=[W,H],payload_bytes=sum(map(len,raws)),channels=['RGBA8 premultiplied surface','R8 premultiplied emissive fraction'],order=order,plates=items,source_sha256=hashlib.sha256((ART/'inferno_original.png').read_bytes()).hexdigest())
(ART/'inferno_atlas_manifest.json').write_text(json.dumps(meta,indent=2))
# Assets for reviewing real reconstructed edges and exact source pixels.
Image.fromarray(color_atlas).save(VAL/'inferno_atlas.png')
Image.fromarray(emit_atlas).save(VAL/'inferno_emission_atlas.png')
preview=image.copy();preview[ids==0]=[60,12,20];Image.fromarray(preview).save(VAL/'inferno_visible_surfaces.png')
print(json.dumps(meta,indent=2));print('Exact opaque visible surface RGB reconstruction: PASS; sky-facing alpha matte refined')
