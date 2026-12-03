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
for name,variants in [('world.frag',[(),('OPAQUE',),('CUTOUT',),('COVERAGE',)]),('emission.frag',[(),('OPTICAL_GLOW',)]),('present.frag',[(),('OPTICAL_GLOW',)])]:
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

# Execute the actual profile functions (not a Python reimplementation).
# This checks color-channel semantics and the hard-sprite guard in isolation.
profile=expand(root/'vertex_modes.h')+'\n'+expand(root/'abyssal.glsl')
visor=expand(root/'visor.glsl')
tint=re.search(r'vec3 bcontTint\(int tint\)\s*\{[^}]*\}',visor).group()
cs='''#version 450
layout(local_size_x=1) in;
layout(std430,binding=0) buffer Output {vec4 values[25];};
'''+profile+'\n'+tint+'''
void main(){
 vec3 warm=vec3(1.,.6,.08),neutral=vec3(.3);
 values[0]=vec4(abyssalRadiance(warm,MODE_ABYSSAL_SOUL),1);
 values[1]=vec4(abyssalRadiance(warm,MODE_ABYSSAL_CRIMSON),1);
 values[2]=vec4(abyssalRadiance(warm,MODE_ABYSSAL_PORTAL),1);
 values[3]=vec4(abyssalPaint(neutral,MODE_ABYSSAL_GHOUL),1);
 values[4]=vec4(abyssalRadiance(neutral,MODE_ABYSSAL_GHOUL),1);
 values[5]=vec4(abyssalSprite(MODE_SPRITE|MODE_ABYSSAL_GHOUL)?1.:0.);
 values[6]=vec4(abyssalSprite(MODE_SPRITE|MODE_SOFT|MODE_ABYSSAL_GHOUL)?1.:0.);
 values[7]=vec4(abyssalSprite(MODE_ABYSSAL_GHOUL)?1.:0.);
 values[8]=vec4(bcontTint(4),1);
 values[9]=vec4(abyssalRadiance(warm),1);
 values[10]=vec4(abyssalRadiance(warm,MODE_ABYSSAL_BLOODY),1);
 values[11]=vec4(abyssalRadiance(vec3(0.),MODE_ABYSSAL_BLOODY),1);
 values[12]=vec4(abyssalRadiance(warm,MODE_ABYSSAL_BLOOD_SHOT),1);
 values[13]=vec4(bcontTint(5),1);
 values[14]=vec4(abyssalSprite(MODE_SPRITE|MODE_ABYSSAL_BLOODY)?1.:0.);
 uint h=MODE_ABYSSAL_INDEXED|(1u<<MODE_ABYSSAL_PROFILE_SHIFT),m=MODE_ABYSSAL_INDEXED|(2u<<MODE_ABYSSAL_PROFILE_SHIFT);
 values[15]=vec4(abyssalPaint(neutral,h),1);
 values[16]=vec4(abyssalRadiance(warm,h),1);
 values[17]=vec4(abyssalPaint(neutral,m),1);
 values[18]=vec4(abyssalRadiance(warm,MODE_ABYSSAL_INDEXED|(3u<<MODE_ABYSSAL_PROFILE_SHIFT)),1);
 values[19]=vec4(abyssalRadiance(warm,MODE_ABYSSAL_INDEXED|(4u<<MODE_ABYSSAL_PROFILE_SHIFT)),1);
 values[20]=vec4(abyssalRadiance(warm,MODE_ABYSSAL_INDEXED|(5u<<MODE_ABYSSAL_PROFILE_SHIFT)),1);
 values[21]=vec4(abyssalSprite(MODE_SPRITE|h)?1.:0.);
 values[22]=vec4(abyssalSprite(MODE_SPRITE|MODE_SOFT|h)?1.:0.);
 values[23]=vec4(abyssalRadiance(vec3(0),h),1);
 values[24]=vec4(abyssalRadiance(neutral,m),1);
}
'''
shader=new(0x91B9); b=B(cs.encode()); source(shader,1,c.byref(b),None);compile_(shader);ok=I();getiv(shader,0x8B81,c.byref(ok));length=I();getiv(shader,0x8B84,c.byref(length));buf=c.create_string_buffer(max(length.value,1));log(shader,len(buf),None,buf);assert ok.value,buf.value.decode()
program=f(gl,'glCreateProgram',U)();f(gl,'glAttachShader',None,U,U)(program,shader);f(gl,'glLinkProgram',None,U)(program);f(gl,'glGetProgramiv',None,U,U,c.POINTER(I))(program,0x8B82,c.byref(ok));assert ok.value
f(gl,'glUseProgram',None,U)(program);buffer=U();f(gl,'glGenBuffers',None,I,c.POINTER(U))(1,c.byref(buffer));f(gl,'glBindBuffer',None,U,U)(0x90D2,buffer);f(gl,'glBufferData',None,U,c.c_ssize_t,P,U)(0x90D2,400,None,0x88E8);f(gl,'glBindBufferBase',None,U,U,U)(0x90D2,0,buffer);f(gl,'glDispatchCompute',None,U,U,U)(1,1,1);f(gl,'glMemoryBarrier',None,U)(0x2200);out=(c.c_float*100)();f(gl,'glGetBufferSubData',None,U,c.c_ssize_t,c.c_ssize_t,P)(0x90D2,0,400,out)
v=[list(out[i:i+4]) for i in range(0,100,4)]
assert v[0][2]>v[0][0]>v[0][1] and v[0]==v[9],v
assert v[1][0]>v[1][1]>v[1][2] and v[1][0]>.8,v
assert v[2][2]>v[2][0]>v[2][1] and v[2][2]>.8,v
assert max(v[3][:3])<.15 and max(v[4][:3])<.001,v
assert v[5][0]==1 and v[6][0]==v[7][0]==0,v
assert max(v[8][:3])<.1 and min(v[8][:3])>0,v
print('PASS: executed legacy violet parity, crimson/portal color, charcoal non-emission, hard-sprite guard, pitch visor tint')

assert v[10][0]>.4 and v[10][0]>v[10][2]>v[10][1],v
assert max(v[11][:3])==0,v
assert v[12][0]>.5 and v[12][0]>v[12][2],v
assert v[13][0]>v[13][2]>v[13][1] and v[14][0]==1,v
print('PASS: actual corrupted skull/projectile emission, dark texel rejection, visor tint and sprite mode')

assert max(v[15][:3])<.15 and max(v[17][:3])<.15,v
assert v[16][0]>v[16][2]>v[16][1] and v[16][0]>.1,v
assert v[18][0]>v[18][2]>v[18][1] and v[19][1]>v[19][2]>v[19][0],v
assert v[20][0]>v[20][2]>v[20][1] and v[21][0]==1 and v[22][0]==0,v
assert max(v[23][:3])==max(v[24][:3])==0,v
print('PASS: indexed HellRevenant/Marine armor, crimson-violet fire, green plasma, portal, hard-sprite guards and non-emissive neutral/dark texels')
