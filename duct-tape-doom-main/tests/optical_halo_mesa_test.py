#!/usr/bin/env python3
"""Optional Linux/Mesa software-rendering test, no SDL3 or IWAD required.
Run from any directory: python3 tests/optical_halo_mesa_test.py
Uses surfaceless EGL and OpenGL 4.5, not the native Vulkan/Metal build.
Only the in-memory shader copies are adapted: descriptor set qualifiers,
include directives and a pre-existing Mesa-reserved identifier (packed).
"""
import ctypes as c, os, re
from pathlib import Path
os.environ['EGL_PLATFORM']='surfaceless'
os.environ['LIBGL_ALWAYS_SOFTWARE']='1'
egl=c.CDLL('libEGL.so.1'); gl=c.CDLL('libGL.so.1')
def f(lib,name,result,*args):
    fn=getattr(lib,name);fn.restype=result;fn.argtypes=args;return fn
P=c.c_void_p; I=c.c_int; U=c.c_uint; B=c.c_char_p
getDisplay=f(egl,'eglGetDisplay',P,P); init=f(egl,'eglInitialize',U,P,c.POINTER(I),c.POINTER(I)); bind=f(egl,'eglBindAPI',U,U)
choose=f(egl,'eglChooseConfig',U,P,c.POINTER(I),c.POINTER(P),I,c.POINTER(I))
create=f(egl,'eglCreateContext',P,P,P,P,c.POINTER(I)); current=f(egl,'eglMakeCurrent',U,P,P,P,P)
d=getDisplay(None); major=I();minor=I();assert init(d,c.byref(major),c.byref(minor));assert bind(0x30A2)
attrs=(I*5)(0x3040,8,0x3033,1,0x3038);config=P();n=I();assert choose(d,attrs,c.byref(config),1,c.byref(n)) and n.value
ctx=create(d,config,None,(I*7)(0x3098,4,0x30FB,5,0x30FD,1,0x3038));assert ctx;assert current(d,None,None,ctx)
getString=f(gl,'glGetString',B,U);print('OpenGL:',getString(0x1F02).decode(),getString(0x1F01).decode())
new=f(gl,'glCreateShader',U,U); source=f(gl,'glShaderSource',None,U,I,c.POINTER(B),c.POINTER(I));compile_=f(gl,'glCompileShader',None,U); getiv=f(gl,'glGetShaderiv',None,U,U,c.POINTER(I)); log=f(gl,'glGetShaderInfoLog',None,U,I,c.POINTER(I),P);delete=f(gl,'glDeleteShader',None,U)
root=Path(__file__).resolve().parents[1]/'platform'/'shaders'
def expand(p):
    s=p.read_text()
    def inc(m):
        local=p.parent/m[1];return expand(local if local.exists() else root/m[1])
    return re.sub(r'^\s*#include\s+"([^"]+)"\s*$',inc,s,flags=re.M)
for name in ['emission.frag','present.frag']:
    orig=expand(root/name)
    # Mesa only accepts OpenGL GLSL, not Vulkan descriptor-set syntax.
    orig=re.sub(r'^#extension GL_GOOGLE_include_directive : require\s*','',orig,flags=re.M)
    orig=re.sub(r'\bset\s*=\s*\d+\s*,\s*','',orig)
    orig=re.sub(r"\bpacked\b", "packedValue", orig) # Mesa reserves this pre-existing GLSL identifier.
    for metal in [False,True]:
        for glow in [False,True]:
            defs=('\n#define METAL 1' if metal else '')+('\n#define OPTICAL_GLOW 1' if glow else '')
            s=orig.replace('#version 450','#version 450'+defs,1)
            shader=new(0x8B30);b=B(s.encode());source(shader,1,c.byref(b),None);compile_(shader);ok=I();getiv(shader,0x8B81,c.byref(ok))
            length=I();getiv(shader,0x8B84,c.byref(length));buf=c.create_string_buffer(max(length.value,1));log(shader,len(buf),None,buf);print(name,'METAL',metal,'OPTICAL_GLOW',glow,'PASS' if ok.value else 'FAIL',buf.value.decode());delete(shader)
            if not ok.value: raise SystemExit(1)
# Render the actual modified presentation shader on synthetic float textures.
# This validates optical compositing, not the SDL_gpu extraction or backend ABI.
F=c.c_float
createProgram=f(gl,'glCreateProgram',U);attach=f(gl,'glAttachShader',None,U,U);link=f(gl,'glLinkProgram',None,U);getp=f(gl,'glGetProgramiv',None,U,U,c.POINTER(I));use=f(gl,'glUseProgram',None,U)
getplog=f(gl,'glGetProgramInfoLog',None,U,I,c.POINTER(I),P)
def shader_of(stage,s):
    sh=new(stage);b=B(s.encode());source(sh,1,c.byref(b),None);compile_(sh);ok=I();getiv(sh,0x8B81,c.byref(ok));assert ok.value;return sh
vs=shader_of(0x8B31,'#version 450\nlayout(location=0) out vec2 vUV; void main(){vec2 p=vec2(float((gl_VertexID<<1)&2),float(gl_VertexID&2));vUV=p;gl_Position=vec4(p*2.-1.,0.,1.);}')
def program(glow):
    s=expand(root/'present.frag');s=re.sub(r'^#extension GL_GOOGLE_include_directive : require\s*','',s,flags=re.M);s=re.sub(r'\bset\s*=\s*\d+\s*,\s*','',s);s=re.sub(r'\bpacked\b','packedValue',s)
    if glow:s=s.replace('#version 450','#version 450\n#define OPTICAL_GLOW 1',1)
    frag=shader_of(0x8B30,s);p=createProgram();attach(p,vs);attach(p,frag);link(p);ok=I();getp(p,0x8B82,c.byref(ok));buf=c.create_string_buffer(4096);getplog(p,len(buf),None,buf);assert ok.value,buf.value;return p
progs=[program(False),program(True)]
genTex=f(gl,'glGenTextures',None,I,c.POINTER(U));activeTex=f(gl,'glActiveTexture',None,U);bindTex=f(gl,'glBindTexture',None,U,U);param=f(gl,'glTexParameteri',None,U,U,I);tex2=f(gl,'glTexImage2D',None,U,I,I,I,I,I,U,U,P);genMips=f(gl,'glGenerateMipmap',None,U)
def texture(unit,w,h,values,mips=False):
    t=U();genTex(1,c.byref(t));activeTex(0x84C0+unit);bindTex(0x0DE1,t);data=(F*len(values))(*values) if values is not None else None
    tex2(0x0DE1,0,0x8814,w,h,0,0x1908,0x1406,data)
    for k,v in [(0x2801,0x2703 if mips else 0x2601),(0x2800,0x2601),(0x2802,0x812F),(0x2803,0x812F)]:param(0x0DE1,k,v)
    if mips:genMips(0x0DE1)
    return t
W=64; H=64
texture(0,W,H,[.2,.2,.2,1.]*(W*H));
# A small LED core, nonzero only in the middle. Optical diffusion comes from mip sampling.
bloom=texture(1,32,32,[v for y in range(32) for x in range(32) for v in ((1.,.8,.05,1.) if 11<=x<21 and 14<=y<18 else (0.,0.,0.,1.))],True)
texture(2,1,3,[0.,0.,0.,0.]*3);texture(4,1,1,[1.,1.,1.,1.]);
# Separate dense glow input triggers strong global suppression.
texture(6,32,32,[.5,.4,.1,1.]*(32*32),True)
texture(5,1,1,[0.,0.,0.,1.])
# Output texture on unused unit 7, FBO.
out=texture(7,W,H,None);genFB=f(gl,'glGenFramebuffers',None,I,c.POINTER(U));bindFB=f(gl,'glBindFramebuffer',None,U,U);attachFB=f(gl,'glFramebufferTexture2D',None,U,U,U,U,I);checkFB=f(gl,'glCheckFramebufferStatus',U,U)
fb=U();genFB(1,c.byref(fb));bindFB(0x8D40,fb);attachFB(0x8D40,0x8CE0,0x0DE1,out,0);assert checkFB(0x8D40)==0x8CD5
# UBO slots 0 HUD, 1 Camera, 2 Photo; set qualifiers stripped above.
genBuffers=f(gl,'glGenBuffers',None,I,c.POINTER(U));bindBuffer=f(gl,'glBindBuffer',None,U,U);bufferData=f(gl,'glBufferData',None,U,c.c_ssize_t,P,U);bindBase=f(gl,'glBindBufferBase',None,U,U,U)
buffers=(U*3)();genBuffers(3,buffers)
def ubo(slot,values):
    data=(F*len(values))(*values);bindBuffer(0x8A11,buffers[slot]);bufferData(0x8A11,c.sizeof(data),data,0x88E8);bindBase(0x8A11,slot,buffers[slot])
ubo(0,[0.,0.,1.,1.,0.,0.,0.,0.]);
vao=U();f(gl,'glGenVertexArrays',None,I,c.POINTER(U))(1,c.byref(vao));f(gl,'glBindVertexArray',None,U)(vao)
f(gl,'glViewport',None,I,I,I,I)(0,0,W,H);draw=f(gl,'glDrawArrays',None,U,I,I);read=f(gl,'glReadPixels',None,I,I,I,I,U,U,P)
def render(mode,bi,gi,variant):
    cam=[0.]*112;cam[25]=float(mode);ubo(1,cam);photo=[0.]*76;photo[5]=bi;photo[6]=gi;photo[12:16]=[0.,0.,W,H];ubo(2,photo);use(progs[variant]);draw(4,0,3);arr=(F*(W*H*4))();read(0,0,W,H,0x1908,0x1406,arr);return arr
import math
base=render(0,0,0,0);legacy=render(2,.65,0,0);selective=render(1,.65,0,0);bloom_variant=render(1,.65,0,1);glow=render(0,0,1.,1);both=render(1,.65,1.,1)
assert max(abs(base[i]-.2) for i in range(0,len(base),4))<1e-6
assert max(abs(selective[i]-bloom_variant[i]) for i in range(len(base)))<1e-6
# Pixel just outside the LED. Legacy has no halo there; selective mip shoulder does.
i=(32*W+19)*4
assert selective[i]>legacy[i]+.005,(selective[i],legacy[i])
# Independent signals add in optical depth, not directly in display RGB.
def depth(value):return -math.log(max(1e-8,(1-value)/.8))
assert max(abs(depth(both[i])-depth(selective[i])-depth(glow[i])) for i in range(0,len(base),4))<1e-5
assert all(both[i]>=selective[i]-1e-6 and both[i]>=glow[i]-1e-6 for i in range(0,len(base),4))
print('PASS: synthetic offscreen presentation — Off baseline, mip shoulder outside LED, variant parity, independent optical depth, monotonic combination')
