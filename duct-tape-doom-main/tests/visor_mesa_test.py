#!/usr/bin/env python3
"""Actual presentation shader: authored stains, color, anchored runoff, wet optics.
Optional Linux/Mesa EGL test; not a Vulkan/Metal or gameplay validation.
"""
from pathlib import Path
import runpy,re,math
# Existing optical regression also compiles both presentation variants.
globals().update({k:v for k,v in runpy.run_path(str(Path(__file__).with_name('optical_halo_mesa_test.py'))).items() if not k.startswith('__')})
# Bind exact generated atlas in its native R8 representation.
header=(root.parent/'scene3d/blood_contamination.generated.h').read_text()
aw,ah=260,528;atlas=bytearray(aw*ah)
for n,(w,h) in enumerate([(128,128),(128,128),(256,128),(64,64)]):
    mask=bytes(map(int,re.findall(r'\d+',re.search(rf'mask{n}\[\]=\{{(.*?)\}};',header,re.S).group(1))))
    assert len(mask)==w*h
    for y in range(h): atlas[(n*132+2+y)*aw+2:(n*132+2+y)*aw+2+w]=mask[y*w:(y+1)*w]
t=U();genTex(1,c.byref(t));activeTex(0x84C0+5);bindTex(0x0DE1,t)
tex2(0x0DE1,0,0x8229,aw,ah,0,0x1903,0x1401,(c.c_ubyte*len(atlas)).from_buffer(atlas))
for k,v in [(0x2801,0x2601),(0x2800,0x2601),(0x2802,0x812F),(0x2803,0x812F)]:param(0x0DE1,k,v)
# Higher resolution to resolve individual water lenses and BCONT details.
W,H=320,240
out=texture(7,W,H,None);attachFB(0x8D40,0x8CE0,0x0DE1,out,0);assert checkFB(0x8D40)==0x8CD5
f(gl,'glViewport',None,I,I,I,I)(0,0,W,H)
texture(0,W,H,[v for y in range(H) for x in range(W) for v in (.22+.55*x/(W-1),.22+.55*y/(H-1),.43,1.)])
def render_visor(curve=0,edge=0,wet=0,stain=0,enabled=1,crimson=0,quality=2,ref=.65,runoff=1,layers=(),time=2.7,supply=2.7,art=1,variant=0):
    cam=[0.]*112;ubo(1,cam);photo=[0.]*76;photo[12:16]=[0,0,W,H]
    photo[28:32]=[curve,edge,wet,stain];photo[32:36]=[time,0,.2,enabled+crimson if enabled else 0]
    photo[36:40]=[quality,ref,art,runoff];photo[40:44]=[time,supply,0,0]
    for j,(pos,data) in enumerate(layers):photo[44+4*j:48+4*j]=pos;photo[60+4*j:64+4*j]=data
    ubo(2,photo);use(progs[variant]);draw(4,0,3);arr=(F*(W*H*4))();read(0,0,W,H,0x1908,0x1406,arr);return arr

def diff(a,b):return max(abs(x-y) for x,y in zip(a,b))
def layer(x=-.65,y=-.4,kind=0,tint=0,age=0,amount=.85,flip=False):
    return ([x,y,-.36 if flip else .36,.36],[amount,age,kind,tint])
base=render_visor(enabled=0);clean=render_visor();assert diff(base,clean)<1e-6
assert diff(base,render_visor(curve=.04,edge=1,wet=1,layers=[layer()],enabled=0))<1e-6
assert diff(clean,render_visor(curve=.04))>.005
center=(H//2*W+W//2)*4
assert max(abs(base[center+i]-render_visor(curve=.04,layers=[layer(0,0)])[center+i]) for i in range(4))<1e-6
stamps=[render_visor(layers=[layer(kind=i)],runoff=0) for i in range(4)]
for stamp in stamps:assert diff(clean,stamp)>.10
for i in range(4):
    for j in range(i):assert diff(stamps[i],stamps[j])>.05
fresh=render_visor(layers=[layer(age=0)],runoff=1);aged=render_visor(layers=[layer(age=3.5)],runoff=1)
assert diff(fresh,stamps[0])<1e-6;assert diff(aged,fresh)>.05
assert diff(fresh,render_visor(layers=[layer(age=3.5)],runoff=0))<1e-6
# A second layer does not erase the first; inspect the opposite side.
right=render_visor(layers=[layer(x=.65,tint=2,kind=1)],runoff=0)
both=render_visor(layers=[layer(),layer(x=.65,tint=2,kind=1)],runoff=0)
left_pixels=[(y*W+x)*4+k for y in range(H) for x in range(W//2-5) for k in range(3)]
right_pixels=[(y*W+x)*4+k for y in range(H) for x in range(W//2+5,W) for k in range(3)]
assert max(abs(both[i]-fresh[i]) for i in left_pixels)<1e-6
assert max(abs(both[i]-right[i]) for i in right_pixels)<1e-6
for tint in (1,2):assert diff(stamps[0],render_visor(layers=[layer(tint=tint)],runoff=0))>.05
assert diff(stamps[0],render_visor(layers=[layer(flip=True)],runoff=0))>.05
assert diff(base,render_visor(layers=[layer()],art=0))<1e-6
assert diff(base,render_visor(stain=1,art=0))>.05
wet=[render_visor(wet=1,quality=q) for q in (1,2,3)]
for r in wet:assert diff(clean,r)>.03
assert diff(wet[0],wet[1])>.02 and diff(wet[1],wet[2])>.02
assert diff(wet[1],render_visor(wet=1,quality=2,ref=0))>.0005
assert diff(wet[1],render_visor(wet=1,crimson=1))>.04
assert diff(clean,render_visor(wet=0,quality=3))<1e-6
assert diff(wet[1],render_visor(wet=1,variant=1))<1e-6
# Verify no new runner birth after lastSupply, and anchored stationary beads,
# by evaluating the actual shared liquid functions independently.
code=expand(root/'liquid_glass.glsl')
frag=shader_of(0x8B30,'#version 450\nlayout(location=0) in vec2 vUV;layout(location=0) out vec4 o;\n'+code+'''\nlayout(location=0) uniform float now;
layout(location=1) uniform float supply;
layout(location=2) uniform int mode;
void main(){vec4 r=mode==0?liquidVisorRunner(vec2(vUV.x*30.,vUV.y),now,supply,0x6b43a9b5u,1.):liquidVisorBeads(vUV*vec2(35.,26.),min(now,supply),0x46ab513du,1.);o=vec4(r.zw,0,1);}
''')
p=createProgram();attach(p,vs);attach(p,frag);link(p);ok=I();getp(p,0x8B82,c.byref(ok));assert ok.value
uniformf=f(gl,'glUniform1f',None,I,F);uniformi=f(gl,'glUniform1i',None,I,I)
def render_liquid(now,supply,mode):
    use(p);uniformf(0,now);uniformf(1,supply);uniformi(2,mode);draw(4,0,3);arr=(F*(W*H*4))();read(0,0,W,H,0x1908,0x1406,arr);return arr
assert diff(render_liquid(2,2,1),render_liquid(5,2,1))<1e-6
assert max(render_liquid(20,2,0)[0::4])==0
assert max(render_liquid(20,2,0)[1::4])==0
assert max(render_liquid(2,2,0)[0::4])>.01
print('PASS visor 2.0: four authored masks, independent layers, color, anchored runoff, curvature, fallback, all wet qualities, refraction, crimson, optical parity and shelter gating')

# Regression oracle: original window functions from the uploaded baseline,
# with only names and the time parameter adapted for isolated evaluation.
reference = r"""
float referenceHash(vec2 p,uint seed) {
    uvec2 q=uvec2(ivec2(floor(p))+32768);
    uint h=q.x*73856093u^q.y*19349663u^seed;
    // Chris Wellons' lowbias32 (referenceHash-prospector, public domain).
    h^=h>>16u;h*=0x7feb352du;h^=h>>15u;h*=0x846ca68bu;h^=h>>16u;
    return float(h&0xffffffu)/16777216.0;
}
float referenceBead(vec2 cell,float t,uint seed,float wet,out vec2 at) {
    at=vec2(-1e4);
    if(referenceHash(cell,seed^0x2a1d64f3u)>wet*0.22) return 0.0;
    float period=4.0+5.0*referenceHash(cell,seed^0x6b43a9b5u),clock=t+referenceHash(cell,seed^0x1e3779b1u)*period;
    float cycle=floor(clock/period);
    if(clock-cycle*period>period*0.85) return 0.0;
    at=cell*vec2(5,6)+floor(vec2(referenceHash(cell+cycle*13.0,seed^0x4cf5ad43u)*5.0,1.0+referenceHash(cell+cycle*17.0,seed^0x7a2b3c4du)*5.0));
    return 1.0;
}
float referenceRunner(float x,float y,float top,float t,uint seed,float wet) {
    float column=floor(x/7.0);
    for(int k=-1;k<=1;++k) {
        float col=column+float(k);
        if(referenceHash(vec2(col,7),seed)>wet*0.7) continue;
        float period=3.0+5.0*referenceHash(vec2(col,8),seed),clock=t+referenceHash(vec2(col,9),seed)*period;
        float cycle=floor(clock/period),age=clock-cycle*period;
        float speed=12.0+14.0*referenceHash(vec2(col,cycle),seed^0x5d0f1a2bu);
        float head=top-1.0-floor(age*speed);
        if(head<-2.0) continue;
        float shift=floor(referenceHash(vec2(col,floor(y/5.0)+cycle*31.0),seed^0x3c1f9e77u)*3.0)-1.0;
        float base=col*7.0+1.0+floor(referenceHash(vec2(col,cycle+50.0),seed)*5.0);
        if(x!=base+shift) continue;
        if(y==head) return 1.0;
        if(y==head-1.0) return -1.0;
        if(y>head&&y<head+10.0&&referenceHash(vec2(x,y+cycle*7.0),seed^0x18a4c3e9u)<0.5*(1.0-(y-head)/10.0)) return 0.5;
    }
    return 0.0;
}
float referenceRainOnGlass(vec2 texel,vec2 extent,bool flipped,uint seed,float wet,float time) {
    float x=floor(flipped?extent.x-texel.x:texel.x),y=floor(texel.y);
    float t=floor(time*35.0)/35.0;
    float run=referenceRunner(x,y,floor(extent.y),t,seed,wet);
    if(run!=0.0) return run;
    vec2 at;
    if(referenceBead(floor(vec2(x/5.0,y/6.0)),t,seed,wet,at)>0.0&&at==vec2(x,y)) return 1.0;
    if(referenceBead(floor(vec2(x/5.0,(y+1.0)/6.0)),t,seed,wet,at)>0.0&&at==vec2(x,y+1.0)) return -1.0;
    return 0.0;
}
"""
window_frag=shader_of(0x8B30,'#version 450\nlayout(location=0) in vec2 vUV;layout(location=0) out vec4 o;\n'+code+reference+"""
layout(location=0) uniform float now;
layout(location=1) uniform float wet;
void main(){vec2 extent=vec2(112,84),texel=floor(vUV*extent)+.5;
    bool flip=vUV.x>.5;uint seed=0x8c71a2b3u;
    float a=referenceRainOnGlass(texel,extent,flip,seed,wet,now);
    float b=liquidRainOnGlass(texel,extent,flip,seed,wet,now);
    o=vec4(abs(a-b),abs(a),abs(b),1.0);
}
""")
win=createProgram();attach(win,vs);attach(win,window_frag);link(win);ok=I();getp(win,0x8B82,c.byref(ok));assert ok.value
use(win);count=0
for tm in (0.,.3,1.7,3.1,5.4,9.3,21.7):
    for amount in (0.,.1,.3,.6,1.):
        uniformf(0,tm);uniformf(1,amount);draw(4,0,3);arr=(F*(W*H*4))();read(0,0,W,H,0x1908,0x1406,arr)
        assert max(arr[0::4])==0
        if amount==1:assert max(arr[1::4])>0
        count+=1
print(f'PASS original window wet-glass output parity in {count} time/wetness combinations (both flipped and unflipped panes)')
