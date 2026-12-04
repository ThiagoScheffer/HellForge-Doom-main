#!/usr/bin/env python3
"""Optional Mesa syntax validation of the actual equipment vision shader integration.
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
for name,variants in [('world.frag',[(),('OPAQUE',),('CUTOUT',),('COVERAGE',)]),('shadow.frag',[(),('DECAL',)]),('emission.frag',[(),('OPTICAL_GLOW',)]),('present.frag',[(),('OPTICAL_GLOW',)])]:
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


# Execute the production GLSL color functions, with actual mode bits.
profile=expand(root/'vertex_modes.h')+'\n'+expand(root/'equipment_vision.glsl')
cs="""#version 450
layout(local_size_x=1) in;
layout(std430,binding=0) buffer Output {vec4 values[10];};
"""+profile+"""
void main(){
 vec3 base=vec3(.6,.4,.2),dark=vec3(.01);
 values[0]=vec4(equipmentWeaponLift(dark,base),1);
 values[1]=vec4(equipmentWeaponLift(base,base),1);
 values[2]=vec4(equipmentAdaptiveLift(dark,base),1);
 values[3]=vec4(equipmentBlood(dark,base,SPECTRAL_BLOOD_TAG),1);
 values[4]=vec4(equipmentBlood(dark,base,SPECTRAL_CORRUPTED_TAG),1);
 values[5]=vec4(equipmentBleeding(dark,base),1);
 values[6]=vec4(equipmentSpectre(dark,base),1);
 values[7]=vec4(equipmentSpectralActor(MODE_SPRITE|MODE_SPECTRAL_MONSTER|MODE_FUZZ)?1.:0.);
 values[8]=vec4(equipmentSpectralActor(MODE_SPRITE|MODE_SPECTRAL_MONSTER|MODE_SOFT)?1.:0.);
 values[9]=vec4(equipmentSpectralActor(MODE_SPRITE|MODE_SPECTRAL_MONSTER|MODE_SCREEN)?1.:0.);
}
"""
shader=new(0x91B9);b=B(cs.encode());source(shader,1,c.byref(b),None);compile_(shader);ok=I();getiv(shader,0x8B81,c.byref(ok));length=I();getiv(shader,0x8B84,c.byref(length));buf=c.create_string_buffer(max(length.value,1));log(shader,len(buf),None,buf);assert ok.value,buf.value.decode()
program=f(gl,'glCreateProgram',U)();f(gl,'glAttachShader',None,U,U)(program,shader);f(gl,'glLinkProgram',None,U)(program);f(gl,'glGetProgramiv',None,U,U,c.POINTER(I))(program,0x8B82,c.byref(ok));assert ok.value
f(gl,'glUseProgram',None,U)(program);buffer=U();f(gl,'glGenBuffers',None,I,c.POINTER(U))(1,c.byref(buffer));f(gl,'glBindBuffer',None,U,U)(0x90D2,buffer);f(gl,'glBufferData',None,U,c.c_ssize_t,P,U)(0x90D2,160,None,0x88E8);f(gl,'glBindBufferBase',None,U,U,U)(0x90D2,0,buffer);f(gl,'glDispatchCompute',None,U,U,U)(1,1,1);f(gl,'glMemoryBarrier',None,U)(0x2200);out=(c.c_float*40)();f(gl,'glGetBufferSubData',None,U,c.c_ssize_t,c.c_ssize_t,P)(0x90D2,0,160,out)
v=[list(out[i:i+4]) for i in range(0,40,4)]
assert all(abs(x-y)<1e-5 for x,y in zip(v[0][:3],[.468,.312,.156])),v
assert all(abs(x-y)<1e-5 for x,y in zip(v[1][:3],[.6,.4,.2])),v
assert v[2][0]>.35 and v[2][0]<.6,v
assert v[3][2]>v[3][0]>v[3][1] and v[3][2]>.5,v
assert v[4][0]>v[4][2]>v[4][1],v
assert min(v[5][:3])>.1 and v[6][0]>.4 and v[6][0]>3*v[6][1],v
assert v[7][0]==1 and v[8][0]==v[9][0]==0,v
print('PASS executed weapon floor, adaptive lift, semantic biological tint, active bleed and red Spectre relief; hard-sprite guards')

def adapted(name,defines=()):
    src=expand(root/name)
    src=re.sub(r'^#extension GL_GOOGLE_include_directive : require\s*','',src,flags=re.M)
    src=re.sub(r'\bset\s*=\s*\d+\s*,\s*','',src)
    src=re.sub(r'\bpacked\b','packedValue',src)
    return src.replace('#version 450','#version 450'+''.join('\n#define '+x+' 1' for x in defines),1)
def build(stage,s):
    sh=new(stage);b=B(s.encode());source(sh,1,c.byref(b),None);compile_(sh);ok=I();getiv(sh,0x8B81,c.byref(ok));length=I();getiv(sh,0x8B84,c.byref(length));buf=c.create_string_buffer(max(length.value,1));log(sh,len(buf),None,buf);assert ok.value,buf.value.decode();return sh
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
 gl_Position=vec4(p,0.,1.); vUV=vec2(float(phase)/2.,8.);vSun=vec2(16.,16.);vLight=.8;vMode=mode;
 vTint=vec3(.95,.075,.13);vStatic=phase;vWorld=vec3(p,0.);vToEye=vec3(0.,0.,1.);
 vDistance=1.;vLightMask=uvec2(0);vLampTint=0u; }
"""
vs=build(0x8B31,vertex);fs=build(0x8B30,adapted('shadow.frag',('DECAL',)))
program=f(gl,'glCreateProgram',U)();attach=f(gl,'glAttachShader',None,U,U);attach(program,vs);attach(program,fs);f(gl,'glLinkProgram',None,U)(program)
ok=I();f(gl,'glGetProgramiv',None,U,U,c.POINTER(I))(program,0x8B82,c.byref(ok));assert ok.value
f(gl,'glUseProgram',None,U)(program)
vao=U();f(gl,'glGenVertexArrays',None,I,c.POINTER(U))(1,c.byref(vao));f(gl,'glBindVertexArray',None,U)(vao)
tex=U();f(gl,'glGenTextures',None,I,c.POINTER(U))(1,c.byref(tex));bindtex=f(gl,'glBindTexture',None,U,U);texparam=f(gl,'glTexParameteri',None,U,U,I);teximage=f(gl,'glTexImage2D',None,U,I,I,I,I,I,U,U,P)
bindtex(0x0DE1,tex);texparam(0x0DE1,0x2801,0x2601);texparam(0x0DE1,0x2800,0x2601);pixels=(c.c_ubyte*(16*16*2))();
for y in range(16):
 for x in range(16):
  pixels[(y*16+x)*2+1]=255 if 6<=x<12 and 4<=y<12 else 0
teximage(0x0DE1,0,0x822B,16,16,0,0x8227,0x1401,pixels)
# Offscreen RGBA32F output with no blend (the same shader is used by all three engine batches).
output=U();f(gl,'glGenTextures',None,I,c.POINTER(U))(1,c.byref(output));bindtex(0x0DE1,output);teximage(0x0DE1,0,0x8814,1,1,0,0x1908,0x1406,None);texparam(0x0DE1,0x2801,0x2600)
fb=U();f(gl,'glGenFramebuffers',None,I,c.POINTER(U))(1,c.byref(fb));f(gl,'glBindFramebuffer',None,U,U)(0x8D40,fb);f(gl,'glFramebufferTexture2D',None,U,U,U,U,I)(0x8D40,0x8CE0,0x0DE1,output,0);assert f(gl,'glCheckFramebufferStatus',U,U)(0x8D40)==0x8CD5
bindtex(0x0DE1,tex);f(gl,'glViewport',None,I,I,I,I)(0,0,1,1)
loc=f(gl,'glGetUniformLocation',I,U,B);u=f(gl,'glUniform1ui',None,I,U);draw=f(gl,'glDrawArrays',None,U,I,I);read=f(gl,'glReadPixels',None,I,I,I,I,U,U,P)
def sample(phase,mode):
    clear(0x4000);u(loc(program,b'phase'),phase);u(loc(program,b'mode'),mode);draw(4,0,3);result=(c.c_float*4)();read(0,0,1,1,0x1908,0x1406,result);return list(result)

clearColor=f(gl,'glClearColor',None,c.c_float,c.c_float,c.c_float,c.c_float);clear=f(gl,'glClear',None,U);clearColor(0,0,0,0)
aura=1<<20
near=sample(10,aura);far=sample(4,aura);inside=sample(16,aura);classic=sample(16,0)
assert near[3]>.05 and near[0]>.9 and near[1]<.1,(near,far,inside,classic)
assert far[3]<near[3] and inside[3]<.008 and abs(classic[3]-.8)<.005,(near,far,inside,classic)
print('PASS executed DECAL silhouette aura: red outer coverage, weaker far edge, no opaque interior and unchanged classic decal opacity')
