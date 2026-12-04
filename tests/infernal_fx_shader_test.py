#!/usr/bin/env python3
"""Optional Mesa compilation and pixel test of the actual Infernal FX decal shader.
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

def adapted(name,defines=()):
    src=expand(root/name)
    src=re.sub(r'^#extension GL_GOOGLE_include_directive : require\s*','',src,flags=re.M)
    src=re.sub(r'\bset\s*=\s*\d+\s*,\s*','',src)
    src=re.sub(r'\bpacked\b','packedValue',src)
    return src.replace('#version 450','#version 450'+''.join('\n#define '+x+' 1' for x in defines),1)
def build(stage,s):
    sh=new(stage);b=B(s.encode());source(sh,1,c.byref(b),None);compile_(sh);ok=I();getiv(sh,0x8B81,c.byref(ok));length=I();getiv(sh,0x8B84,c.byref(length));buf=c.create_string_buffer(max(length.value,1));log(sh,len(buf),None,buf);assert ok.value,buf.value.decode();return sh
count=0
for defs in [(),('DECAL',),('METAL',),('DECAL','METAL')]:
    sh=build(0x8B30,adapted('shadow.frag',defs));delete(sh);count+=1
for defs in [(),('REFLECT',),('METAL',),('REFLECT','METAL')]:
    sh=build(0x8B31,adapted('world.vert',defs));delete(sh);count+=1
print(f'PASS: {count} adapted shadow/decal/world vertex shader configurations')
# Feed actual fragment shader a two-texel RG coverage texture and a known
# interpolation value. This tests frame-to-frame blending and classic parity.
vertex = """#version 450
layout(location=0) out vec2 vUV;
layout(location=1) out float vLight;
layout(location=2) out float vDistance;
layout(location=3) flat out uint vMode;
layout(location=4) out vec3 vWorld;
layout(location=5) flat out vec3 vTint;
layout(location=6) flat out uvec2 vLightMask;
layout(location=7) out vec2 vSun;
layout(location=8) flat out uint vStatic;
layout(location=9) flat out uint vLampTint;
layout(location=10) out vec3 vToEye;
uniform uint phase; uniform uint mode;
void main(){ vec2 p=vec2(gl_VertexID==1?3.:-1.,gl_VertexID==2?3.:-1.);
 gl_Position=vec4(p,0.,1.); vUV=vec2(.5,.5);vSun=vec2(1.,0.);vLight=.8;vMode=mode;
 if((mode&64u)!=0u){vSun=vec2(.25,.5);vTint=vec3(.25,.35,.10);}else vTint=vec3(.75,.35,.10);vStatic=phase;vWorld=vec3(p,0.);vToEye=vec3(0.,0.,1.);
 vDistance=1.;vLightMask=uvec2(0);vLampTint=0u; }
"""
vs=build(0x8B31,vertex);fs=build(0x8B30,adapted('shadow.frag',('DECAL',)))
program=f(gl,'glCreateProgram',U)();attach=f(gl,'glAttachShader',None,U,U);attach(program,vs);attach(program,fs);f(gl,'glLinkProgram',None,U)(program)
ok=I();f(gl,'glGetProgramiv',None,U,U,c.POINTER(I))(program,0x8B82,c.byref(ok));assert ok.value
f(gl,'glUseProgram',None,U)(program)
vao=U();f(gl,'glGenVertexArrays',None,I,c.POINTER(U))(1,c.byref(vao));f(gl,'glBindVertexArray',None,U)(vao)
tex=U();f(gl,'glGenTextures',None,I,c.POINTER(U))(1,c.byref(tex));bindtex=f(gl,'glBindTexture',None,U,U);texparam=f(gl,'glTexParameteri',None,U,U,I);teximage=f(gl,'glTexImage2D',None,U,I,I,I,I,I,U,U,P)
bindtex(0x0DE1,tex);texparam(0x0DE1,0x2801,0x2601);texparam(0x0DE1,0x2800,0x2601);pixels=(c.c_ubyte*4)(0,64,0,192);teximage(0x0DE1,0,0x822B,2,1,0,0x8227,0x1401,pixels)
# Offscreen RGBA32F output with no blend (the same shader is used by all three engine batches).
output=U();f(gl,'glGenTextures',None,I,c.POINTER(U))(1,c.byref(output));bindtex(0x0DE1,output);teximage(0x0DE1,0,0x8814,1,1,0,0x1908,0x1406,None);texparam(0x0DE1,0x2801,0x2600)
fb=U();f(gl,'glGenFramebuffers',None,I,c.POINTER(U))(1,c.byref(fb));f(gl,'glBindFramebuffer',None,U,U)(0x8D40,fb);f(gl,'glFramebufferTexture2D',None,U,U,U,U,I)(0x8D40,0x8CE0,0x0DE1,output,0);assert f(gl,'glCheckFramebufferStatus',U,U)(0x8D40)==0x8CD5
bindtex(0x0DE1,tex);f(gl,'glViewport',None,I,I,I,I)(0,0,1,1)
loc=f(gl,'glGetUniformLocation',I,U,B);u=f(gl,'glUniform1ui',None,I,U);draw=f(gl,'glDrawArrays',None,U,I,I);read=f(gl,'glReadPixels',None,I,I,I,I,U,U,P)
def sample(phase,mode):
    u(loc(program,b'phase'),phase);u(loc(program,b'mode'),mode);draw(4,0,3);result=(c.c_float*4)();read(0,0,1,1,0x1908,0x1406,result);return list(result)
for phase in [0,16384,32768,49152,65535]:
    value=sample(phase,32);expected=(64+(192-64)*phase/65535)/255*.8
    assert abs(value[3]-expected)<.005 and all(abs(a-b)<.005 for a,b in zip(value[:3],[.75,.35,.10])),(value,expected)
value=sample(65535,0);assert abs(value[3]-64/255*.8)<.005,value
print('PASS: actual DECAL fragment execution, five frame blend phases, unchanged classic opacity and runtime tint')
hot=sample(0,64|128);cooled=sample(32768,64|128);base=sample(32768,64)
assert hot[3]>.1 and hot[0]>.8 and cooled[3]==0 and base[3]>.1,(hot,cooled,base)
# Discard leaves the previous framebuffer value, so clear before these tests.
clearColor=f(gl,'glClearColor',None,c.c_float,c.c_float,c.c_float,c.c_float);clear=f(gl,'glClear',None,U)
clearColor(0,0,0,0);clear(0x4000);assert sample(65535,64)[3]==0
pixels=(c.c_ubyte*4)(0,0,0,192);teximage(0x0DE1,0,0x822B,2,1,0,0x8227,0x1401,pixels)
clear(0x4000);assert sample(0,64|128)[3]==0
print('PASS: executed thermal body shader, hot-to-cool transition, expired mark and transparent sprite coverage')
