"""Deterministic HD plate packer. Requires Pillow, scipy, numpy offline only."""
from pathlib import Path
import hashlib,json,zlib
import numpy as np
from PIL import Image
from scipy.ndimage import distance_transform_edt, gaussian_filter
ROOT=Path(__file__).resolve().parents[2]; ART=ROOT/'artwork'; OUT=ROOT/'platform'; VAL=ROOT/'validation'
VAL.mkdir(exist_ok=True)
original=ART/'phobos_original.png'; image=np.array(Image.open(original).convert('RGB')); ids=np.array(Image.open(ART/'phobos_layer_ids.png').convert('L'))
light=np.array(Image.open(ART/'phobos_lighting_control_RGBA.png').convert('RGBA')); em=np.array(Image.open(ART/'phobos_emission_RGB.png').convert('RGB'))
meta=json.loads((ART/'layers.json').read_text()); H,W=ids.shape
assert (W,H)==(2172,724) and image.shape==(H,W,3) and light.shape==(H,W,4) and em.shape==(H,W,3)
assert hashlib.sha256(original.read_bytes()).hexdigest()==meta['source_sha256'] and set(np.unique(ids))==set(range(16))
assert not em[ids==0].any()
order=meta['order_far_to_near']; rank=np.zeros(16,np.int8)
for j,i in enumerate(order,1):rank[i]=j
records={x['id']:x for x in meta['layers']}
# Group visible connected spans with their principal structures. Road/pipeline
# and operations complex share a radius to limit separation of their junctions.
radii={i:records[i]['radius_doom_units'] for i in order};radii.update({7:24000,11:8000,13:8000})
# A bounded camera shift (315 horizontal/90 vertical) can expose 120px near
# the foreground. Fill same-layer occluded edges, not the sky. Large unknown
# regions are approximate texture extrapolations, not recovered geometry.
margin={1:38,2:56,3:64,5:28,4:145,6:48,7:52,8:50,9:50,10:70,11:95,12:92,13:86,14:76,15:0}
rng=np.random.default_rng(127); inside=distance_transform_edt(ids!=0); items=[]; plates={}; masks={}
for i in order:
    visible=ids==i; dist,nearest=distance_transform_edt(~visible,return_indices=True)
    hidden=(rank[ids]>rank[i])&(dist<=margin[i]);
    # Occluded mountains must not inherit a foreground tower's vertical
    # silhouette. Interpolate their visible ridge across blocked columns and
    # only extend below that estimated ridge, never upward into the sky.
    if i in (1,2,3):
        exists=visible.any(axis=0); xs=np.flatnonzero(exists)
        ridge=np.interp(np.arange(W),xs,visible[:,exists].argmax(axis=0))
        hidden&=np.arange(H)[:,None]>=ridge[None,:]-3.0
    # Continuous underlying terrain across the authored basin; avoid sky
    # holes when foreground infrastructure moves. Do not cover visible sky.
    if i==4:
        hidden|=(rank[ids]>rank[i])&(np.indices(ids.shape)[0]>=int(np.where(visible)[0].min())+75)
    filled=image[nearest[0],nearest[1]].copy()
    if hidden.any():
        ny=np.clip(nearest[0]+rng.integers(-5,6,ids.shape),0,H-1);nx=np.clip(nearest[1]+rng.integers(-5,6,ids.shape),0,W-1)
        v=hidden&visible[ny,nx];filled[v]=image[ny[v],nx[v]]
    filled[visible]=image[visible]
    edge_width=5.0 if i in (1,2) else 1.5
    edge=np.clip(inside/edge_width,0,1);edge=edge*edge*(3-2*edge)
    alpha=np.rint(np.where(visible,edge,np.where(hidden,1.,0.))*255).astype(np.uint8)
    color=np.dstack((np.rint(filled.astype(np.float32)*alpha[...,None]/255.).astype(np.uint8),alpha))
    # RGB independent emission fractions; A warm direct-light response.
    # Hidden support does not invent light sources. Use existing candidate
    # masks, enhanced modestly for narrow LED cores and bright lamps.
    controls=np.zeros_like(color); candidate=em.astype(np.float32)/255.
    candidate=np.clip(candidate*np.array([1.35,1.65,1.65]),0,1)
    controls[visible,:3]=np.rint(candidate[visible]*alpha[visible,None]).astype(np.uint8)
    response=(.55*light[...,0]+.45*light[...,1])
    controls[...,3]=np.rint(response[nearest[0],nearest[1]]*alpha/255.).astype(np.uint8)
    plates[i]=color;masks[i]=controls
    yy,xx=np.where(alpha>0);x0=max(0,int(xx.min())-2);y0=max(0,int(yy.min())-2);x1=min(W,int(xx.max())+3);y1=min(H,int(yy.max())+3)
    cw,ch=x1-x0,y1-y0;alloc=lambda n:(n+32+15)//16*16
    items.append(dict(id=i,name=records[i]['name'],src=[x0,y0,cw,ch],aw=alloc(cw),ah=alloc(ch),radius=radii[i],visible=int(visible.sum()),reconstructed=int(hidden.sum())))
# Pack on 16px aligned shelves, preserving five isolated mip levels.
def pack(width):
    shelves=[];pos={};height=0
    for item in sorted(items,key=lambda x:(-x['aw'],-x['ah'])):
        w,h=item['aw'],item['ah'];found=False
        for s in shelves:
            if s[2]+w<=width and h<=s[1]:pos[item['id']]=(s[2],s[0]);s[2]+=w;found=True;break
        if not found:
            if w>width:return None
            pos[item['id']]=(0,height);shelves.append([height,h,w]);height+=h
    if height>4096:return None
    return width*height,width,height,pos
_,AW,AH,locations=min((p for w in range(2240,4097,64) if (p:=pack(w)) is not None),key=lambda p:p[0]);assert AW%16==AH%16==0
atlas=np.zeros((AH,AW,4),np.uint8);mask_atlas=np.zeros_like(atlas)
for it in items:
    i=it['id'];sx,sy,w,h=it['src'];x,y=locations[i];px,py=x+16,y+16;it['atlas']=[px,py,w,h]
    pad=((16,it['ah']-h-16),(16,it['aw']-w-16),(0,0))
    for dest,src in [(atlas,plates[i]),(mask_atlas,masks[i])]:
        a=src[sy:sy+h,sx:sx+w];dest[y:y+it['ah'],x:x+it['aw']]=np.pad(a,pad,mode='edge');assert np.array_equal(a,dest[py:py+h,px:px+w])
# Validate exact original opaque RGB after back-to-front compositing; deliberate
# sky-facing feathering is confined to a narrow band.
comp=np.zeros_like(image);coverage=np.zeros_like(ids,dtype=bool)
for i in order:
    a=plates[i][...,3]>0;comp[a]=plates[i][a,:3];coverage|=a
assert np.array_equal(coverage,ids!=0)
solid=coverage&(inside>=np.where(np.isin(ids,[1,2]),5.,1.5));assert np.array_equal(comp[solid],image[solid])
levels=5
def mips(a):
    parts=[a.tobytes()]
    for _ in range(1,levels):
        h,w=a.shape[:2];a=np.rint(a.reshape(h//2,2,w//2,2,4).mean(axis=(1,3))).astype(np.uint8);parts.append(a.tobytes())
    return b''.join(parts)
raws=[mips(atlas),mips(mask_atlas)]
# Each string is a separate array (< MSVC's single-string limit). Never
# concatenate the entire compressed stream into a single string expression.
# Explicit lengths exclude the implicit NUL; embedded NUL bytes are allowed.
def chunks(name,raw):
    packed=zlib.compress(raw,9);assert zlib.decompress(packed)==raw
    blocks=[packed[i:i+4096] for i in range(0,len(packed),4096)]
    s=[]
    for i,b in enumerate(blocks):
        s.append(f'inline constexpr char {name}_{i:04d}[] =\n')
        for k in range(0,len(b),128):s.append('    "'+''.join(f'\\x{v:02x}' for v in b[k:k+128])+'"\n')
        s.append(';\n')
    s.append(f'inline constexpr Chunk {name}[] = {{\n')
    for i,b in enumerate(blocks):s.append(f'    {{{name}_{i:04d}, sizeof({name}_{i:04d})-1}},\n')
    s.append('};\n');s.append(f'inline constexpr std::size_t {name}PackedBytes={len(packed)};\n')
    return ''.join(s),hashlib.sha256(packed).hexdigest()
header='#pragma once\n// Generated by tools/phobos/generate_phobos.py. Binary-safe chunked strings.\n#include <cstddef>\nnamespace phobos_hd_art {\nstruct Chunk {const char *data; std::size_t size;};\n'
header+=f'inline constexpr int width={AW}, height={AH}, levels={levels};\ninline constexpr std::size_t colorBytes={len(raws[0])}, emissionBytes={len(raws[1])};\n'
hashes={}
for name,raw in zip(('color','emission'),raws):
    s,h=chunks(name,raw);header+=s;hashes[name]=dict(compressed_sha256=h,decoded_sha256=hashlib.sha256(raw).hexdigest(),decoded_bytes=len(raw))
(OUT/'scene3d/phobos_hd_art.generated.h').write_text(header+'}\n')
glsl=f'// Generated; pixel coordinates in source and atlas.\nconst vec2 phobosSourceSize=vec2({W}.0,{H}.0);\nconst vec2 phobosAtlasSize=vec2({AW}.0,{AH}.0);\nconst int phobosPlateCount={len(items)};\n'
for f,n in [('src','phobosSourceRect'),('atlas','phobosAtlasRect')]:glsl+=f'const vec4 {n}[{len(items)}]=vec4[]('+','.join('vec4('+','.join(str(float(v)) for v in it[f])+')' for it in items)+');\n'
for f,n,t in [('radius','phobosRadii','float'),('id','phobosIds','int')]:glsl+=f'const {t} {n}[{len(items)}]={t}[]('+','.join(str(float(it[f])) if t=='float' else str(it[f]) for it in items)+');\n'
(OUT/'shaders/phobos_hd_art.generated.glsl').write_text(glsl)
manifest=dict(width=AW,height=AH,levels=levels,source=[W,H],payload_bytes=sum(map(len,raws)),channels=['RGBA8 premultiplied original RGB and coverage','RGBA8 premultiplied warm, teal, red and daylight response'],order=order,plates=items,source_sha256=meta['source_sha256'],hashes=hashes)
(ART/'phobos_hd_atlas_manifest.json').write_text(json.dumps(manifest,indent=2));Image.fromarray(atlas).save(VAL/'phobos_color_atlas.png');Image.fromarray(mask_atlas).save(VAL/'phobos_material_atlas.png');print('Atlas',AW,AH,'payload MiB',sum(map(len,raws))/2**20,'compressed hashes',hashes,flush=True)
