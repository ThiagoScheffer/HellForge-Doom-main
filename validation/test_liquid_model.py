"""Execute the actual v3.1 shared material GLSL and optional packed maps on Mesa.
Synthetic flat colours and light: not a full game renderer or performance benchmark."""
import ctypes as C, math, random, os, subprocess, tempfile
from pathlib import Path
import numpy as np
exec(Path(__file__).with_name('check_glsl.py').read_text().split('for file,defs in ')[0])
F=C.c_float
def gl(name,res,args):return fn(G,name,res,args)
def shader(kind,src):
    s=create(kind);ptr=C.c_char_p(src.encode());source(s,1,C.byref(ptr),None);compile(s)
    ok=I();getiv(s,0x8B81,C.byref(ok));length=I();getiv(s,0x8B84,C.byref(length));log=C.create_string_buffer(max(1,length.value));getlog(s,len(log),None,log);assert ok.value,log.value.decode();return s
vertex='''#version 450 core
void main(){vec2 p=vec2((gl_VertexID<<1)&2,gl_VertexID&2);gl_Position=vec4(p*2.0-1.0,0,1);}
'''
fragment='''#version 450 core
'''+flatten('vertex_modes.h')+flatten('feature_flags.h')+flatten('living_surfaces.h')+'''
struct Cam {vec4 map,effects,fog,flashlightTint;};Cam c;
uniform uint flags,kind,mode,retro;
uniform vec3 position,eye,face,baseColor;
uniform float time,pixel,viewEffect,preview,lit,useDetail;
layout(binding=0) uniform sampler2D image;
layout(binding=1) uniform sampler2D detailMap;
vec3 vWorld,vToEye;vec2 vUV;uint vMode;
layout(location=0) out vec4 a;
layout(location=1) out vec4 b;
layout(location=2) out vec4 d;
layout(location=3) out vec4 e;
'''+flatten('world/liquid_material.glsl')+'''
void main(){
 c.map=vec4(0,0,0,float(flags));c.effects=vec4(0,0,viewEffect,0);
 c.fog=vec4(0,0,0,time);c.flashlightTint=vec4(0,0,0,float(retro));
 vWorld=position;if(preview>0.0)vWorld.xy+=vec2(gl_FragCoord.x,-gl_FragCoord.y)*.65;
 vToEye=eye-position;vUV=vec2(vWorld.x,-vWorld.y);vMode=mode;
 LiquidSurface s=sampleLiquid(kind,face,vec3(pixel,0,0),vec3(0,pixel,0),vec2(pixel,0),vec2(0,pixel));
 if(useDetail>0.0)liquidMicroDetail(s,detailMap,pixel,flags);
 vec3 base=baseColor;vec3 under=baseColor*.65;
 vec3 paint=liquidPaint(s,base,under,true)*s.tone;
 a=vec4(s.uv-vUV,s.deepUV-vUV);b=vec4(s.slope,s.depthMix,float(s.kind));d=vec4(s.radiance,s.wetness);e=vec4(paint,s.crust);
 if(preview>0.0){
  vec3 n=liquidFloorNormal(vec3(0,0,1),s.slope);
  vec3 v=normalize(vToEye),l=normalize(vec3(-.5,.6,.8));
  float shade=.38+.62*max(dot(n,l),0.0),spec=pow(max(dot(n,normalize(v+l)),0.0),s.sharpness)*s.gloss;
  a=vec4(clamp(paint*shade*lit+vec3(.85,.92,1)*spec*lit*.7+s.radiance,0.0,1.0),1.0);
 }
}
'''
program=gl('glCreateProgram',U,[])();attach=gl('glAttachShader',None,[U,U]);attach(program,shader(0x8B31,vertex));attach(program,shader(0x8B30,fragment));gl('glLinkProgram',None,[U])(program);ok=I();gl('glGetProgramiv',None,[U,U,C.POINTER(I)])(program,0x8B82,C.byref(ok));assert ok.value
use=gl('glUseProgram',None,[U]);use(program);vao=U();gl('glGenVertexArrays',None,[I,C.POINTER(U)])(1,C.byref(vao));gl('glBindVertexArray',None,[U])(vao)
gen=gl('glGenTextures',None,[I,C.POINTER(U)]);bindtex=gl('glBindTexture',None,[U,U]);teximage=gl('glTexImage2D',None,[U,I,I,I,I,I,U,U,P]);texparam=gl('glTexParameteri',None,[U,U,I]);active=gl('glActiveTexture',None,[U]);tex=U();gen(1,C.byref(tex));bindtex(0x0DE1,tex);teximage(0x0DE1,0,0x8058,64,64,0,0x1908,0x1401,None);texparam(0x0DE1,0x2801,0x2601);texparam(0x0DE1,0x2800,0x2601)
fbo=U();gl('glGenFramebuffers',None,[I,C.POINTER(U)])(1,C.byref(fbo));gl('glBindFramebuffer',None,[U,U])(0x8D40,fbo)
attachments=(U*4)(0x8CE0,0x8CE1,0x8CE2,0x8CE3);outputs=(U*4)();gen(4,outputs)
def resize(w,h):
 active(0x84C0)
 for i,tid in enumerate(outputs):
    bindtex(0x0DE1,tid);teximage(0x0DE1,0,0x8814,w,h,0,0x1908,0x1406,None);texparam(0x0DE1,0x2801,0x2600);texparam(0x0DE1,0x2800,0x2600)
    gl('glFramebufferTexture2D',None,[U,U,U,U,I])(0x8D40,attachments[i],0x0DE1,tid,0)
 gl('glDrawBuffers',None,[I,C.POINTER(U)])(4,attachments);assert gl('glCheckFramebufferStatus',U,[U])(0x8D40)==0x8CD5
 bindtex(0x0DE1,tex);gl('glViewport',None,[I,I,I,I])(0,0,w,h)
resize(1,1)
loc=gl('glGetUniformLocation',I,[U,C.c_char_p]);unui=gl('glUniform1ui',None,[I,U]);unf=gl('glUniform1f',None,[I,F]);un3=gl('glUniform3f',None,[I,F,F,F]);draw=gl('glDrawArrays',None,[U,I,I]);readbuf=gl('glReadBuffer',None,[U]);read=gl('glReadPixels',None,[I,I,I,I,U,U,P]);
L={name:loc(program,name.encode()) for name in ['flags','kind','mode','retro','position','eye','face','baseColor','time','pixel','viewEffect','preview','lit','useDetail']}
baseColors={1:(.08,.30,.44),2:(.22,.43,.045),3:(.25,.28,.09),4:(.36,.043,.06),5:(.65,.16,.025),6:(.31,.24,.18)}
maptex=U();gen(1,C.byref(maptex))
with tempfile.TemporaryDirectory() as tmp:
 exe=Path(tmp)/'gen';subprocess.run(['g++','-std=c++17','-O2','-I',str(root/'platform/scene3d'),str(Path(__file__).with_name('test_material_map.cpp')),'-o',str(exe)],check=True);subprocess.run([str(exe),tmp],check=True)
 maps={k:(Path(tmp)/f'material_{k}.rgba').read_bytes() for k in range(1,7)}
def loadmap(k):
 active(0x84C1);bindtex(0x0DE1,maptex);data=maps[k];offset=0
 for lev in range(9):
    n=256>>lev;sz=n*n*4;arr=C.create_string_buffer(data[offset:offset+sz]);teximage(0x0DE1,lev,0x8058,n,n,0,0x1908,0x1401,C.cast(arr,P));offset+=sz
 texparam(0x0DE1,0x2801,0x2703);texparam(0x0DE1,0x2800,0x2601);texparam(0x0DE1,0x2802,0x2901);texparam(0x0DE1,0x2803,0x2901);active(0x84C0)
def uniforms(kind=1,quality=3,motion=7,depth=7,time=2.4,pos=(32,64,0),eye=(60,90,52),face=(0,0,1),mode=(1<<15)|16,retro=0,pixel=1,viewEffect=0,preview=0,lit=1,detail=0):
 for n,v in [('kind',kind),('flags',(quality<<11)|(motion<<13)|(depth<<17)),('mode',mode),('retro',retro)]:unui(L[n],v)
 for n,v in [('position',pos),('eye',eye),('face',face),('baseColor',baseColors.get(kind&7,(.3,.3,.3)))]:un3(L[n],*v)
 for n,v in [('time',time),('pixel',pixel),('viewEffect',viewEffect),('preview',preview),('lit',lit),('useDetail',detail)]:unf(L[n],v)
def run(**kw):
 uniforms(**kw);draw(4,0,3);r=[]
 for att in attachments:
    readbuf(att);b=(F*4)();read(0,0,1,1,0x1908,0x1406,b);r+=list(b)
 assert all(math.isfinite(x) for x in r),r
 return np.array(r)
for k in range(1,7):
 loadmap(k)
 off=run(kind=k,quality=0);assert np.all(off[:12]==0),off
 assert np.allclose(off[12:15],baseColors[k])
 a=run(kind=k,detail=1);assert a[7]==k
 assert run(kind=k,depth=0)[6]==0
 assert run(kind=k,eye=(1e5,1e5,1e3))[7]==0
 assert run(kind=k,pixel=10000)[7]==0
 assert np.allclose(run(kind=k,motion=0,time=0,detail=1),run(kind=k,motion=0,time=10,detail=1))
 if k!=6:assert not np.allclose(run(kind=k,time=0),run(kind=k,time=8))
 if k not in [2,5]:assert np.all(a[8:11]==0)
 if k==6:
    # Ground coverage and colour must not move as the eye changes direction.
    other=run(kind=k,detail=1,eye=(15,125,90));assert np.allclose(a[8:],other[8:])
    b=run(kind=k,time=9,detail=1);assert np.allclose(a[:4],0) and np.allclose(a[8:],b[8:])
    assert run(kind=k,mode=1<<15)[7]==6
    assert run(kind=k,face=(0,0,-1))[7]==0
for k in [9,10,11,12,13]:
 a=run(kind=k,face=(1,0,0),mode=1<<15,time=0);b=run(kind=k,face=(1,0,0),mode=1<<15,time=1);assert a[7]==k and b[1]<a[1] and a[6]==0,(k,a,b)
# The new emission is independent of the painted base texture. Ensure actual
# regions exist with strong heat and others with near-zero heat.
for k in (2,5):
 vals=[run(kind=k,pos=(i*7.3,j*11.1,0),eye=(i*7.3+30,j*11.1+10,52))[8:11].max() for i in range(12) for j in range(12)]
 assert max(vals)>(1.0 if k==5 else .35) and min(vals)<.06,(k,min(vals),max(vals))
 print('Material',k,'radiance range',min(vals),max(vals),'median',float(np.median(vals)))
 if k==2:
    assert max(vals)<.61 and np.mean(np.array(vals)>.40)<.30
    print('PASS: acid highlights remain localized on sampled grid; fraction > .40:',float(np.mean(np.array(vals)>.40)))
rng=random.Random(2026)
for i in range(300):
 p=(rng.uniform(-15000,15000),rng.uniform(-15000,15000),0);k=rng.randint(1,6);eye=(p[0]+rng.uniform(-1000,1000),p[1]+rng.uniform(-1000,1000),rng.choice([0,.00001,1,40,500]))
 r=run(kind=k,quality=rng.randint(1,3),motion=rng.randint(0,10),depth=rng.randint(0,10),time=rng.uniform(0,20000),pos=p,eye=eye,pixel=rng.uniform(0,50))
 assert np.max(np.abs(r[:2]))<=5.001 and 0<=r[6]<=.641 and np.max(np.abs(r[2:4]))<25 and np.max(r[8:11])<=1.751,r
print('PASS: six profiles, Off identity, frozen motion, static mud, distant fallback, directional falls, localized emission and 300 finite grazing cases.')
if os.environ.get('HF_PREVIEW'):
 from PIL import Image,ImageDraw,ImageFont
 w,h=384,256;resize(w,h);sheet=Image.new('RGB',(w*3,h*2+60),(24,26,30));d=ImageDraw.Draw(sheet)
 names={1:'WATER',2:'NUKAGE',3:'SLIME',4:'BLOOD',5:'LAVA',6:'MUD'}
 for idx,k in enumerate([5,2,1,4,6,3]):
    loadmap(k);uniforms(kind=k,detail=1,preview=1,depth=9,motion=7,pos=(0,0,0),eye=(75,40,100),pixel=.65,lit=.85);draw(4,0,3);readbuf(attachments[0]);data=(F*(w*h*4))();read(0,0,w,h,0x1908,0x1406,data);rgb=np.ctypeslib.as_array(data).reshape(h,w,4)[::-1,:,:3];im=Image.fromarray(np.uint8(np.clip(rgb,0,1)*255));x=idx%3*w;y=idx//3*(h+30);sheet.paste(im,(x,y+30));d.text((x+10,y+8),names[k],fill='white')
 sheet.save(os.environ['HF_PREVIEW']);print('Saved actual shader material study with synthetic palette and lighting:',os.environ['HF_PREVIEW'])
