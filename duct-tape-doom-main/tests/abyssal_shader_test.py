#!/usr/bin/env python3
"""Optional Mesa syntax validation of the actual Abyssal shader integration.
Vulkan layout qualifiers and a pre-existing reserved identifier are adapted in memory.
This is not a native shader build.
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

count=0
for name,variants in [('world.frag',[(),('OPAQUE',),('CUTOUT',),('COVERAGE',)]),('emission.frag',[(),('OPTICAL_GLOW',)])]:
    orig=expand(root/name)
    orig=re.sub(r'^#extension GL_GOOGLE_include_directive : require\s*','',orig,flags=re.M)
    orig=re.sub(r'\bset\s*=\s*\d+\s*,\s*','',orig)
    orig=re.sub(r'\bpacked\b','packedValue',orig)
    for variant in variants:
        for metal in [False,True]:
            defs=variant+ (('METAL',) if metal else ())
            s=orig.replace('#version 450','#version 450'+''.join('\n#define '+x+' 1' for x in defs),1)
            shader=new(0x8B30);b=B(s.encode());source(shader,1,c.byref(b),None);compile_(shader);ok=I();getiv(shader,0x8B81,c.byref(ok))
            length=I();getiv(shader,0x8B84,c.byref(length));buf=c.create_string_buffer(max(length.value,1));log(shader,len(buf),None,buf);print(name,defs,'PASS' if ok.value else 'FAIL',buf.value.decode());delete(shader)
            if not ok.value: raise SystemExit(1)
            count+=1
print(f'PASS: {count} adapted GLSL variants')
