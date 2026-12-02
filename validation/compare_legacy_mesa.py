# Standalone Mesa execution of exact Dystopian functions (not HELLFORGE gameplay).
from check_glsl_mesa import *
import numpy as np,zlib
from PIL import Image
from math import pi
import sys
sys.path.insert(0,str(root/'tools/dystopian'))
from generate_phobos_depth import parse_header as parse_new
W,H=1280,560
shader_src=flatten('sky_dystopian.glsl')
depth=(base/'sky_depth.glsl').read_text();depth=depth[depth.index('vec3 skyDepthEye('):depth.index('vec2 skyShellUV(')]
frag='''#version 450 core
layout(location=0) out vec4 outColor;
layout(binding=0) uniform sampler2D dystopianColorAtlas;
layout(binding=1) uniform sampler2D dystopianEmissionAtlas;
struct Camera { vec4 eye, fog, haze, materials, weather; };
uniform Camera c;
uniform vec4 depthOrigin, dystopian, dystopianOptions, dystopianPass;
uniform float yaw;
uniform int outputMode;
const float skyTurns=6.2831853;
'''+depth+shader_src+'''
void main(){
  vec2 q=(gl_FragCoord.xy/vec2(1280,560)*2.-1.);
  vec3 ray=normalize(vec3(cos(yaw),sin(yaw),0)+vec3(sin(yaw),-cos(yaw),0)*q.x+vec3(0,0,q.y*560./1280.));
  float angle=atan(ray.y,ray.x), rise=ray.z/length(ray.xy);
  float fp=max(length(dFdx(ray)),length(dFdy(ray)));
  DystopianSample s=dystopianScene(ray,angle,rise,fp,vec3(.38,.23,.13));
  vec3 sky=mix(vec3(.38,.23,.13),vec3(.12,.085,.07),smoothstep(-.12,.5,rise));
  if(outputMode==1){outColor=vec4(s.emission,s.coverage);return;}
  outColor=vec4(sky*(1.-s.coverage)+s.color+s.emission,1);
}
'''
vert='''#version 450 core
void main(){vec2 p=vec2((gl_VertexID<<1)&2,gl_VertexID&2);gl_Position=vec4(p*2.-1.,0,1);}
'''
def shader(t,s):
    h=create(t);ptr=C.c_char_p(s.encode());source(h,1,C.byref(ptr),None);compile(h);st=I();getiv(h,0x8B81,C.byref(st));length=I();getiv(h,0x8B84,C.byref(length));buf=C.create_string_buffer(max(length.value,1));getlog(h,len(buf),None,buf);assert st.value,buf.value;return h
program=fn(G,'glCreateProgram',U,[])();attach=fn(G,'glAttachShader',None,[U,U]);attach(program,shader(0x8B31,vert));attach(program,shader(0x8B30,frag));fn(G,'glLinkProgram',None,[U])(program);st=I();fn(G,'glGetProgramiv',None,[U,U,C.POINTER(I)])(program,0x8B82,C.byref(st));assert st.value;fn(G,'glUseProgram',None,[U])(program)
genTex=fn(G,'glGenTextures',None,[I,C.POINTER(U)]);bindTex=fn(G,'glBindTexture',None,[U,U]);active=fn(G,'glActiveTexture',None,[U]);storage=fn(G,'glTexStorage2D',None,[U,I,U,I,I]);upload=fn(G,'glTexSubImage2D',None,[U,I,I,I,I,I,U,U,P]);param=fn(G,'glTexParameteri',None,[U,U,I]);T=0x0DE1
new=parse_new(root/'duct-tape-doom-main/platform/scene3d/dystopian_art.generated.h')
for ch,data in enumerate(new):
    tex=U();genTex(1,C.byref(tex));active(0x84C0+ch);bindTex(T,tex);storage(T,5,0x8058,2048,2048);off=0
    for l in range(5):
        w=2048>>l;n=w*w*4;a=np.frombuffer(data[off:off+n],np.uint8);upload(T,l,0,0,w,w,0x1908,0x1401,a.ctypes.data);off+=n
    for k,v in [(0x2801,0x2703),(0x2800,0x2601),(0x2802,0x812F),(0x2803,0x812F)]:param(T,k,v)
active(0x84C2);tex=U();genTex(1,C.byref(tex));bindTex(T,tex);storage(T,1,0x8814,W,H)
fbo=U();fn(G,'glGenFramebuffers',None,[I,C.POINTER(U)])(1,C.byref(fbo));fn(G,'glBindFramebuffer',None,[U,U])(0x8D40,fbo);fn(G,'glFramebufferTexture2D',None,[U,U,U,U,I])(0x8D40,0x8CE0,T,tex,0);assert fn(G,'glCheckFramebufferStatus',U,[U])(0x8D40)==0x8CD5
vao=U();fn(G,'glGenVertexArrays',None,[I,C.POINTER(U)])(1,C.byref(vao));fn(G,'glBindVertexArray',None,[U])(vao);fn(G,'glViewport',None,[I,I,I,I])(0,0,W,H)
loc=fn(G,'glGetUniformLocation',I,[U,C.c_char_p]);v4=fn(G,'glUniform4f',None,[I,C.c_float,C.c_float,C.c_float,C.c_float]);v1=fn(G,'glUniform1f',None,[I,C.c_float]);vi=fn(G,'glUniform1i',None,[I,I]);
def set4(name,values):v4(loc(program,name.encode()),*values)
for k,v in [('c.eye',(0,0,41,0)),('c.fog',(0,0,0,0)),('c.haze',(0,0,0,0)),('c.materials',(0,0,1,0)),('c.weather',(0,0,0,0)),('depthOrigin',(0,0,41,0))]:set4(k,v)
v1(loc(program,b'yaw'),-pi/4)
draw=fn(G,'glDrawArrays',None,[U,I,I]);read=fn(G,'glReadPixels',None,[I,I,I,I,U,U,P]);
def render(power=1,lights=1,emonly=0,motion=0,time=0,mode=0,haze=1,intensity=1,fog=1,quality=3,profile=2,atlas=1,eye=(0,0,41,0),angle=-pi/4,weather=0):
    set4('dystopian',(profile,quality,2,power));set4('dystopianOptions',(lights,haze,motion,17));set4('dystopianPass',(emonly,atlas,intensity,0));set4('c.eye',eye);set4('c.materials',(0,0,fog,0));set4('c.weather',(weather,0,0,0));v1(loc(program,b'yaw'),angle);set4('c.fog',(0,0,0,time));vi(loc(program,b'outputMode'),mode);draw(4,0,3);a=np.empty((H,W,4),np.float32);read(0,0,W,H,0x1908,0x1406,a.ctypes.data);assert np.isfinite(a).all();return a

import hashlib
for profile in (3,4,5,6):
 for quality in (1,2,3):
  for mode in (0,1):
   a=render(profile=profile,quality=quality,atlas=int(quality>=2),mode=mode);print(profile,quality,mode,hashlib.sha256(a.tobytes()).hexdigest())
