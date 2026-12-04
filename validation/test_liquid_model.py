"""Execute the actual liquid material GLSL on Mesa. Synthetic inputs, not game frames."""
import ctypes as C, math, random
from pathlib import Path
# Reuse the EGL context/compiler setup, without running the compile matrix.
exec(Path(__file__).with_name('check_glsl.py').read_text().split('for file,defs in ')[0])
F=C.c_float

def gl(name,res,args):return fn(G,name,res,args)
def shader(kind,src):
    s=create(kind); ptr=C.c_char_p(src.encode()); source(s,1,C.byref(ptr),None);compile(s)
    ok=I();getiv(s,0x8B81,C.byref(ok));length=I();getiv(s,0x8B84,C.byref(length));log=C.create_string_buffer(max(1,length.value));getlog(s,len(log),None,log)
    assert ok.value,log.value.decode();return s
vertex='''#version 450 core
void main(){vec2 p=vec2((gl_VertexID<<1)&2,gl_VertexID&2);gl_Position=vec4(p*2.0-1.0,0,1);}
'''
fragment='''#version 450 core
'''+flatten('vertex_modes.h')+flatten('feature_flags.h')+flatten('living_surfaces.h')+'''
struct Cam {vec4 map,effects,fog,flashlightTint;};Cam c;
uniform uint flags,kind,mode,retro;
uniform vec3 position,eye,face;
uniform float time,pixel,viewEffect;
layout(binding=0) uniform sampler2D image;
vec3 vWorld,vToEye;vec2 vUV;uint vMode;
layout(location=0) out vec4 a;
layout(location=1) out vec4 b;
layout(location=2) out vec4 d;
'''+flatten('world/liquid_material.glsl')+'''
void main(){
 c.map=vec4(0,0,0,float(flags));c.effects=vec4(0,0,viewEffect,0);
 c.fog=vec4(0,0,0,time);c.flashlightTint=vec4(0,0,0,float(retro));
 vWorld=position;vToEye=eye-position;vUV=vec2(position.x,-position.y);vMode=mode;
 LiquidSurface s=sampleLiquid(kind,face,vec3(pixel,0,0),vec3(0,pixel,0),vec2(pixel,0),vec2(0,pixel));
 a=vec4(s.uv-vUV,s.deepUV-vUV);b=vec4(s.slope,s.depthMix,float(s.kind));d=vec4(s.tone,s.glow,s.gloss,s.reflectionGain);
}
'''
program=gl('glCreateProgram',U,[])(); attach=gl('glAttachShader',None,[U,U]);attach(program,shader(0x8B31,vertex));attach(program,shader(0x8B30,fragment));gl('glLinkProgram',None,[U])(program);ok=I();gl('glGetProgramiv',None,[U,U,C.POINTER(I)])(program,0x8B82,C.byref(ok));assert ok.value
use=gl('glUseProgram',None,[U]);use(program)
vao=U();gl('glGenVertexArrays',None,[I,C.POINTER(U)])(1,C.byref(vao));gl('glBindVertexArray',None,[U])(vao)
gen=gl('glGenTextures',None,[I,C.POINTER(U)]);bindtex=gl('glBindTexture',None,[U,U]);teximage=gl('glTexImage2D',None,[U,I,I,I,I,I,U,U,P]);texparam=gl('glTexParameteri',None,[U,U,I]);tex=U();gen(1,C.byref(tex));bindtex(0x0DE1,tex);teximage(0x0DE1,0,0x8058,64,64,0,0x1908,0x1401,None)
fbo=U();gl('glGenFramebuffers',None,[I,C.POINTER(U)])(1,C.byref(fbo));gl('glBindFramebuffer',None,[U,U])(0x8D40,fbo)
attachments=(U*3)(0x8CE0,0x8CE1,0x8CE2);outputs=(U*3)();gen(3,outputs)
for i,tid in enumerate(outputs):
    bindtex(0x0DE1,tid);teximage(0x0DE1,0,0x8814,1,1,0,0x1908,0x1406,None);texparam(0x0DE1,0x2801,0x2600);texparam(0x0DE1,0x2800,0x2600)
    gl('glFramebufferTexture2D',None,[U,U,U,U,I])(0x8D40,attachments[i],0x0DE1,tid,0)
gl('glDrawBuffers',None,[I,C.POINTER(U)])(3,attachments);assert gl('glCheckFramebufferStatus',U,[U])(0x8D40)==0x8CD5
bindtex(0x0DE1,tex);gl('glViewport',None,[I,I,I,I])(0,0,1,1)
loc=gl('glGetUniformLocation',I,[U,C.c_char_p]);unui=gl('glUniform1ui',None,[I,U]);unf=gl('glUniform1f',None,[I,F]);un3=gl('glUniform3f',None,[I,F,F,F]);draw=gl('glDrawArrays',None,[U,I,I]);readbuf=gl('glReadBuffer',None,[U]);read=gl('glReadPixels',None,[I,I,I,I,U,U,P]);
L={name:loc(program,name.encode()) for name in ['flags','kind','mode','retro','position','eye','face','time','pixel','viewEffect']}
def run(kind=1,quality=3,motion=7,depth=5,time=2.4,pos=(32,64,0),eye=(60,90,52),face=(0,0,1),mode=(1<<15)|16,retro=0,pixel=1,viewEffect=0):
    for n,v in [('kind',kind),('flags',(quality<<11)|(motion<<13)|(depth<<17)),('mode',mode),('retro',retro)]:unui(L[n],v)
    for n,v in [('position',pos),('eye',eye),('face',face)]:un3(L[n],*v)
    for n,v in [('time',time),('pixel',pixel),('viewEffect',viewEffect)]:unf(L[n],v)
    draw(4,0,3);r=[]
    for att in attachments:
        readbuf(att);b=(F*4)();read(0,0,1,1,0x1908,0x1406,b);r+=list(b)
    assert all(math.isfinite(x) for x in r),r
    return r
identity=[0,0,0,0,0,0,0,0,1,1,0,1]
assert run(quality=0)==identity
for mode in [1,2,0,16,(1<<15)|16|128,(1<<15)|16|256,(1<<15)|16|512]:assert run(mode=mode)==identity
assert run(viewEffect=32)==identity
assert run(face=(0,0,-1))==identity
assert run(kind=0)==identity
for k in range(1,6):
    assert run(kind=k)[7]==k
    assert run(kind=k,quality=1)[6]==0
    assert run(kind=k,depth=0)[6]==0
    assert run(kind=k,motion=0)[4:6]==[0,0]
    assert run(kind=k,time=0)!=run(kind=k,time=4)
    assert run(kind=k,eye=(100000,100000,1000))[4:6]==[0,0]
    assert run(kind=k,pixel=10000)[4:6]==[0,0]
    assert run(kind=k,quality=1)!=run(kind=k,quality=3)
    if k in [2,5]:assert run(kind=k)[6]==0 and .78<=run(kind=k)[9]<=1.00001
    else:assert run(kind=k)[9]==1
assert run()[6]>0
for k in [9,10,11,12,13]:
    a=run(kind=k,face=(1,0,0),mode=1<<15,time=0);b=run(kind=k,face=(1,0,0),mode=1<<15,time=1)
    assert a[7]==k and b[7]==k and a[6]==b[6]==0 and b[1]<a[1]
    assert run(kind=k,face=(0,0,1),mode=1<<15)==identity
# Grazing/zero view, arbitrary coordinates, all quality/material presets.
rng=random.Random(2026)
for i in range(240):
    p=(rng.uniform(-15000,15000),rng.uniform(-15000,15000),0)
    k=rng.randint(1,5);e=(p[0]+rng.uniform(-1000,1000),p[1]+rng.uniform(-1000,1000),rng.choice([0,0.00001,1,40,500]))
    a=run(kind=k,quality=rng.randint(1,3),motion=rng.randint(0,10),depth=rng.randint(0,10),time=rng.uniform(0,20000),pos=p,eye=e,pixel=rng.uniform(0,50))
    assert max(abs(x) for x in a[:2])<=5.51 and 0<=a[6]<=.381 and 0.78-1e-5<=a[9]<=1.00001,a
print('PASS: exact inactive state, mode gates, five material presets, three quality levels, zero motion/depth, distance and footprint filtering, animated fall direction, 240 finite grazing/large-coordinate cases.')
