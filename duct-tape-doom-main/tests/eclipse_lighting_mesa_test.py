#!/usr/bin/env python3
"""Actual sky and corona shader checks on Mesa. Uses the prior optical fixture.
Native SDL_gpu Vulkan/Metal and level-specific visual validation are separate.
"""
from pathlib import Path
import runpy, math
# The fixture provides a surfaceless context, GL calls and actual optical tests.
globals().update({k:v for k,v in runpy.run_path(str(Path(__file__).with_name('optical_halo_mesa_test.py'))).items() if not k.startswith('__')})
def adapt(name):
    s=expand(root/name)
    s=re.sub(r'^#extension GL_GOOGLE_include_directive : require\s*','',s,flags=re.M)
    s=re.sub(r'\bset\s*=\s*\d+\s*,\s*','',s)
    return re.sub(r'\bpacked\b','packedValue',s).replace('gl_VertexIndex','gl_VertexID')
def make_program(vertex,frag):
    p=createProgram();attach(p,shader_of(0x8B31,vertex));attach(p,shader_of(0x8B30,frag));link(p)
    ok=I();getp(p,0x8B82,c.byref(ok));buf=c.create_string_buffer(4096);getplog(p,len(buf),None,buf);assert ok.value,buf.value
    return p
sky=make_program(adapt('screen.vert'),adapt('sky.frag'))
# A synthetic indexed sky with flat background, clear or opaque cloud noise.
W=256;H=256
texture(0,16,16,[0.,1.,0.,1.]*256)
texture(1,256,1,[.06,.012,.018,1.]*256)
clear=texture(2,8,8,[0.,0.,0.,1.]*64)
cloudy=texture(2,8,8,[1.,1.,1.,1.]*64)
for i in (3,4,5,6):texture(i,16,16,[0.,0.,0.,0.]*256)
out=texture(7,W,H,None);attachFB(0x8D40,0x8CE0,0x0DE1,out,0);assert checkFB(0x8D40)==0x8CD5
f(gl,'glViewport',None,I,I,I,I)(0,0,W,H)
buffers=(U*4)();genBuffers(4,buffers)
def ubo(slot,values):
    data=(F*len(values))(*values);bindBuffer(0x8A11,buffers[slot]);bufferData(0x8A11,c.sizeof(data),data,0x88E8);bindBase(0x8A11,slot,buffers[slot])
# Avoid stale unbound storage in the actual sky shader, even with fog disabled.
ssbo=U();genBuffers(1,c.byref(ssbo));bindBuffer(0x90D2,ssbo);dummy=(F*8)();bufferData(0x90D2,c.sizeof(dummy),dummy,0x88E8);bindBase(0x90D2,7,ssbo)
ubo(1,[0.]*1012);ubo(2,[0.]*8)
# Look directly at the canonical Inferno eclipse. 1.0 projection gives 90° FOV.
center=(.874620,0.,.484810);up=(-.484810,0.,.874620)
def camera(mode=1,mood=.4,transmission=1.,power=1.,animate=1.,time=0.,scatter=1.,ridge=False):
    cam=[0.]*112;cam[4:7]=[0.,1.,0.];cam[8:11]=center;cam[12:15]=up
    if ridge:cam[4:7]=[.788011,.615661,0.];cam[8:11]=[.566719,-.725368,.390731];cam[12:15]=[-.240558,.307900,.920505]
    cam[16:18]=[1.,1.];cam[35]=time;cam[52]=1.;cam[72:76]=[mood,1.,1.,1.]
    cam[104:108]=[mode,scatter,power,animate];return cam

def render(mode=1,mood=.4,transmission=1.,power=1.,animate=1.,time=0.,extraction=0,enabled=True,cloud=False,ridge=False,terrain=False):
    ubo(0,camera(mode,mood,transmission,power,animate,time,ridge=ridge))
    u=[0.]*168;u[0]=4. if cloud or terrain else 0.;u[2]=float(enabled);u[6]=float(ridge);u[7]=-transmission;u[164]=extraction;ubo(3,u)
    activeTex(0x84C2);bindTex(0x0DE1,cloudy if cloud else clear)
    use(sky);draw(4,0,3);arr=(F*(W*H*4))();read(0,0,W,H,0x1908,0x1406,arr)
    assert all(math.isfinite(x) for x in arr);return arr

def rgb(a,x,y):return tuple(a[(y*W+x)*4+k] for k in range(3))
def row_max(a,lo,hi):return max(max(rgb(a,x,H//2)) for x in range(lo,hi))
classic=render(0);enhanced=render();horror=render(2)
assert max(rgb(enhanced,128,128))<.01,rgb(enhanced,128,128)
assert row_max(enhanced,143,149)>row_max(classic,143,149)+.25
assert row_max(enhanced,160,177)>row_max(classic,160,177)+.02
assert row_max(horror,177,195)>row_max(classic,177,195)+.005
near=render(extraction=2);broad=render(extraction=3);off=render(extraction=2,enabled=False)
assert max(rgb(near,128,128))==0 and max(rgb(broad,128,128))==0
assert max(off[0::4])==0 and max(off[1::4])==0 and max(off[2::4])==0
assert row_max(near,143,149)>.2 and row_max(broad,143,149)>0
assert row_max(broad,143,149)<row_max(near,143,149)
assert max(rgb(near,0,128))==0
assert max(render(extraction=2,transmission=0)[0::4])==0
assert max(render(extraction=2,power=.5)[0::4])<max(near[0::4])
# Brightness independence in a clear sky, allowing for the dimmed background.
night=render(mood=.10);day=render(mood=.70)
assert abs(row_max(day,143,149)-row_max(night,143,149))<.12
covered=render(extraction=2,cloud=True)
assert row_max(covered,143,149)<row_max(near,143,149)*.7
frozen=render(extraction=2,animate=0,time=0);frozen_later=render(extraction=2,animate=0,time=40)
assert max(abs(a-b) for a,b in zip(frozen,frozen_later))<1e-6
moving=render(extraction=2,time=40)
assert max(abs(a-b) for a,b in zip(near,moving))>.005
ridge=render(extraction=2,ridge=True)
assert max(rgb(ridge,128,128))==0 and row_max(ridge,143,149)>.2
terrain=render(extraction=2,terrain=True)
assert any(near[i]>.05 and terrain[i]<near[i]*.5 for i in range(0,len(near),4))
# Near the negative angular axis the integer harmonics join continuously.
# Use adjacent pixel pairs straddling the axis and allow for finite sampling.
for x in (101,103,105):
    assert abs(rgb(near,x,127)[0]-rgb(near,x,128)[0])<.30
print('PASS: both canonical centers, procedural terrain masking and angular seam continuity',flush=True)
print('PASS: actual sky shader — dark disc, bright extended corona, Horror extent, selective near/broad extraction, off/zero transmission, source intensity, mood independence, cloud masking and animation',flush=True)
# Compile both actual world-vertex variants against the changed Camera ABI.
for variant in ('','REFLECT'):
    src=adapt('world.vert')
    if variant:src=src.replace('#version 450','#version 450\n#define '+variant,1)
    shader_of(0x8B31,src)
print('PASS: world vertex shaders, normal and REFLECT',flush=True)
# Exercise the actual selective post compositor with the actual sky output
# and downsampled source buffers. Emulates mip diffusion, not the SDL blur pass.
def reduce_rgba(a,w,h,factor):
    return [sum(a[((y*factor+dy)*w+x*factor+dx)*4+k] for dy in range(factor) for dx in range(factor))/(factor*factor)
            for y in range(h//factor) for x in range(w//factor) for k in range(4)]
scene_small=reduce_rgba(enhanced,W,H,2)
texture(0,128,128,[min(1.,max(0.,v)) for v in scene_small]);texture(1,64,64,reduce_rgba(near,W,H,4),True)
texture(5,64,64,reduce_rgba(broad,W,H,4),True);texture(2,1,3,[0.,0.,0.,0.]*3);texture(4,1,1,[1.,1.,1.,1.])
out=texture(7,128,128,None);attachFB(0x8D40,0x8CE0,0x0DE1,out,0);assert checkFB(0x8D40)==0x8CD5
f(gl,'glViewport',None,I,I,I,I)(0,0,128,128)
ubo(0,[0.,0.,1.,1.,0.,0.,0.,0.]);cam=camera();cam[25]=1.;cam[101]=1.8;ubo(1,cam)
photo=[0.]*36;photo[5]=.85;photo[6]=.55;photo[12:16]=[0.,0.,128.,128.];ubo(2,photo)
use(progs[1]);draw(4,0,3);result=(F*(128*128*4))();read(0,0,128,128,0x1908,0x1406,result)
core=max(result[(64*128+64)*4+k] for k in range(3));print('Synthetic low-resolution post-composite center:',core,flush=True)
assert core<.22,core
assert max(result[0::4])>.8
print('PASS: combined post-composite retains dark center at reduced resolution and strong weather diffusion',flush=True)
# Execute the shared angular-scattering function in the actual GLSL compiler.
common=expand(root/'common.glsl')
common=re.sub(r'\bpacked\b','packedValue',common)
probe=make_program(adapt('screen.vert'),'#version 450\n'+common+'''
layout(location=0) out vec4 outColor;
void main(){float angle=clamp(vUV.x*2.0-1.0,-1.0,1.0);
 float base=volcanicForwardScatter(angle,.7);
 float enhanced=eclipseForwardScatter(angle,.7,vec4(1,1,1,1));
 float horror=eclipseForwardScatter(angle,.7,vec4(2,1,1,1));
 float disabled=eclipseForwardScatter(angle,.7,vec4(2,0,1,1));
 float unpowered=eclipseForwardScatter(angle,0,vec4(2,2,1,1));
 outColor=vec4(base,enhanced,horror,abs(base-disabled)+unpowered);}
''')
use(probe);draw(4,0,3);values=(F*(128*128*4))();read(0,0,128,128,0x1908,0x1406,values)
i=(64*128+127)*4
assert 0<values[i]<values[i+1]<values[i+2]<1
assert max(values[3::4])<1e-6
assert values[(64*128)*4+2]<.001
print('PASS: shared eclipse directional scattering, zero gain and zero source energy',flush=True)
