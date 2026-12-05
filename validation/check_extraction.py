"""Rasterize actual emission.frag into an RGBA16F depth-tested target using synthetic artwork."""
import ctypes as C,runpy,re
from pathlib import Path
m=runpy.run_path(str(Path(__file__).with_name('check_glsl.py')));G,fn,P,I,U=[m[k] for k in ('G','fn','P','I','U')];F=C.c_float

def gl(n,r,*a):return fn(G,'gl'+n,r,list(a))
def shader(kind,s):
 sh=gl('CreateShader',U,U)(kind);p=C.c_char_p(s.encode());gl('ShaderSource',None,U,I,C.POINTER(C.c_char_p),P)(sh,1,C.byref(p),None);gl('CompileShader',None,U)(sh);st=I();gl('GetShaderiv',None,U,U,C.POINTER(I))(sh,0x8B81,C.byref(st));b=C.create_string_buffer(32768);gl('GetShaderInfoLog',None,U,I,P,P)(sh,len(b),None,b);assert st.value,b.value;return sh
v='''#version 450 core
layout(location=0) out vec2 vUV; layout(location=1) out float vLight;
layout(location=2) out float vDistance;layout(location=3) flat out uint vMode;
layout(location=4) out vec3 vWorld;layout(location=5) flat out vec3 vTint;
layout(location=6) flat out uvec2 vLightMask;layout(location=7) out vec2 vSun;
layout(location=8) flat out uint vStatic;layout(location=9) flat out uint vLampTint;
layout(location=10) out vec3 vToEye;
uniform float depth;uniform uint mode;uniform uint tint;
void main(){vec2 q=vec2((gl_VertexID<<1)&2,gl_VertexID&2);gl_Position=vec4(q*2.-1.,depth,1.);vUV=vec2(.5);vLight=1.;vDistance=128.;vMode=mode;vWorld=vec3(128,0,0);vTint=vec3(1);vLightMask=uvec2(0);vSun=vec2(-1,0);vStatic=0;vLampTint=tint;vToEye=vec3(-128,0,0);}
'''
f=m['flatten']('emission.frag');f=re.sub(r'\bpacked\b','hfPacked',f);f=re.sub(r'^#extension GL_GOOGLE_include_directive.*$','',f,flags=re.M);f=re.sub(r'\bset\s*=\s*\d+\s*,\s*','',f).replace('#version 450','#version 450 core\n#define OPTICAL_GLOW 1',1)
p=gl('CreateProgram',U)();attach=gl('AttachShader',None,U,U);attach(p,shader(0x8B31,v));attach(p,shader(0x8B30,f));gl('LinkProgram',None,U)(p);status=I();gl('GetProgramiv',None,U,U,C.POINTER(I))(p,0x8B82,C.byref(status));b=C.create_string_buffer(32768);gl('GetProgramInfoLog',None,U,I,P,P)(p,len(b),None,b);assert status.value,b.value
gl('UseProgram',None,U)(p);loc=gl('GetUniformLocation',I,U,C.c_char_p);mode=loc(p,b'mode');depth=loc(p,b'depth');tint=loc(p,b'tint')
def tex(unit,w,h,data=None,internal=0x881A):
 t=U();gl('GenTextures',None,I,C.POINTER(U))(1,C.byref(t));gl('ActiveTexture',None,U)(0x84C0+unit);gl('BindTexture',None,U,U)(0x0DE1,t);a=(F*len(data))(*data) if data is not None else None;gl('TexImage2D',None,U,I,I,I,I,I,U,U,P)(0x0DE1,0,internal,w,h,0,0x1908,0x1406,a);param=gl('TexParameteri',None,U,U,I);param(0x0DE1,0x2801,0x2600);param(0x0DE1,0x2800,0x2600);return t
tex(0,1,1,[.5,1,.8,.5]);tex(1,256,1,[.9,.7,.4,1]*256);tex(2,1,1,[.5,1,.8,.5]);tex(3,1,1,[0]*4);tex(4,1,1,[0]*4);tex(5,1,1,[1,0,0,1]);tex(6,1,1,[1,0,0,1]);target=tex(8,5,5)
fb=U();gl('GenFramebuffers',None,I,C.POINTER(U))(1,C.byref(fb));gl('BindFramebuffer',None,U,U)(0x8D40,fb);gl('FramebufferTexture2D',None,U,U,U,U,I)(0x8D40,0x8CE0,0x0DE1,target,0);rb=U();gl('GenRenderbuffers',None,I,C.POINTER(U))(1,C.byref(rb));gl('BindRenderbuffer',None,U,U)(0x8D41,rb);gl('RenderbufferStorage',None,U,U,I,I)(0x8D41,0x81A6,5,5);gl('FramebufferRenderbuffer',None,U,U,U,U)(0x8D40,0x8D00,0x8D41,rb);assert gl('CheckFramebufferStatus',U,U)(0x8D40)==0x8CD5
vao=U();gl('GenVertexArrays',None,I,C.POINTER(U))(1,C.byref(vao));gl('BindVertexArray',None,U)(vao);gl('Viewport',None,I,I,I,I)(0,0,5,5);gl('Enable',None,U)(0x0B71);gl('DepthFunc',None,U)(0x0203)
def ubo(idx,vals):
 b=U();gl('GenBuffers',None,I,C.POINTER(U))(1,C.byref(b));gl('BindBuffer',None,U,U)(0x8A11,b);a=(F*len(vals))(*vals);gl('BufferData',None,U,C.c_ssize_t,P,U)(0x8A11,C.sizeof(a),a,0x88E8);gl('BindBufferBase',None,U,U,U)(0x8A11,idx,b);return b
camera=[0.]*112;camera[8]=1;camera[24]=1;camera[110]=-1;ubo(1,camera);blend=ubo(0,[0]*8)
def draw(flags=0,coeff=(0,0,0,-1,0,0,0,1),z=0,t=0xffffffff):
 gl('Uniform1ui',None,I,U)(mode,flags);gl('Uniform1f',None,I,F)(depth,z);gl('Uniform1ui',None,I,U)(tint,t);gl('BindBuffer',None,U,U)(0x8A11,blend);a=(F*8)(*coeff);gl('BufferSubData',None,U,C.c_ssize_t,C.c_ssize_t,P)(0x8A11,0,C.sizeof(a),a);gl('DrawArrays',None,U,I,I)(4,0,3)
def read():
 a=(F*4)();gl('ReadPixels',None,I,I,I,I,U,U,P)(2,2,1,1,0x1908,0x1406,a);return tuple(a)
def clear():gl('ClearColor',None,F,F,F,F)(0,0,0,0);gl('ClearDepth',None,C.c_double)(1.);gl('Clear',None,U)(0x4100)
def check(name,tag,flags=0,coeff=(0,0,0,-1,0,0,0,1),t=0xffffffff):
 clear();draw(flags,coeff,t=t);a=read();assert abs(a[3]-tag)<.001,(name,a);assert (max(a[:3])>0)==(tag>0),(name,a);print(name,a,'PASS')
check('Architectural emissive mask',.125)
check('Dedicated named fixture mask',.125,coeff=(0,0,0,-1,1,1,0,1))
check('Unqualified bright wall',0,coeff=(0,0,0,0,0,0,0,0))
check('Switched off wall',0,16384)
check('Destroyed wall',0,8192)
check('Eligible lamp sprite',2.125,2|(1<<20),t=0)
check('Eligible pickup sprite',2.125,2|64|(1<<20))
check('Eligible voxel sprite',2.125,2|16384|(1<<20))
check('Unselected sprite',0,2|32)
check('Screen/weapon excluded',0,2|1|(1<<20))
check('Fuzz excluded',0,2|4|(1<<20))
check('Animated next-frame eligibility',.125,coeff=(.5,0,0,0,0,0,0,1))
clear();draw();draw(coeff=(0,0,0,0,0,0,0,0),z=-.5);assert read()==(0,0,0,0),read();print('Opaque foreground occlusion PASS')
clear();draw(2|(1<<20));draw(coeff=(0,0,0,0,0,0,0,0),z=-.5);assert read()==(0,0,0,0),read();print('Sprite occlusion PASS')
print('14 rasterized emission/depth cases PASS')
