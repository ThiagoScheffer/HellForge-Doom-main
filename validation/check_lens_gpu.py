"""Actual GLSL visibility reducer and optical shape functions on Mesa 4.5 compute."""
import ctypes as C, runpy
from pathlib import Path
m=runpy.run_path(str(Path(__file__).with_name('check_glsl.py')))
G,fn,P,I,U=[m[k] for k in ('G','fn','P','I','U')]
base=m['base']; s=(base/'blur.frag').read_text(); reducer=s[s.index('vec4 lensVisibilitySample('):s.index('void main()')]
code='''#version 450 core
layout(local_size_x=1) in;
layout(binding=0) uniform sampler2D image;
layout(std430,binding=0) buffer Output { vec4 result[]; };
'''+reducer+(base/'lens_flare.glsl').read_text()+'''
void main(){
 uint i=gl_GlobalInvocationID.x;
 if(i<9u){
    vec4 probe=vec4((float(i)*5.+2.5)/45.,.5,1./45.,1./5.);
    vec2 expected=i==0u||i==1u||i==5u?vec2(-1,0):vec2(128,i>=6u?-5:5);
    result[i]=lensVisibilitySample(image,probe,expected);return;
 }
 vec2 src=vec2(.2,.3);vec3 c=vec3(1,.7,.4);vec3 ctrl=vec3(0,.3,.5);
 if(i==9u)result[i]=vec4(lensOptics(src,src,1.6,vec3(0),true,ctrl),1);
 if(i==10u)result[i]=vec4(lensOptics(src,src,1.6,c,true,ctrl),1);
 if(i==11u)result[i]=vec4(lensOptics(src,src,1.6,c*.5,true,ctrl),1);
 if(i==12u)result[i]=vec4(lensOptics(src+vec2(.15,0),src,1.6,c,true,vec3(2,1,.5)),1);
 if(i==13u)result[i]=vec4(lensOptics(src+vec2(.15,0),src,1.6,c,true,vec3(0,1,.5)),1);
 if(i==14u)result[i]=vec4(lensGhost(vec2(.04,0),.04,c,.025),1);
 if(i==15u)result[i]=vec4(lensGhost(vec2(.4,0),.04,c,.025),1);
 if(i==16u)result[i]=vec4(lensRing(vec2(.038,0),.04,.003),lensRing(vec2(.042,0),.04,.003),0,1);
 if(i==17u)result[i]=vec4(lensOptics(src,src,1.6,c,false,ctrl),1);
}
'''
create,source,compile,getiv,getlog=[m[k] for k in ('create','source','compile','getiv','getlog')];sh=create(0x91B9);b=C.c_char_p(code.encode());source(sh,1,C.byref(b),None);compile(sh);st=I();getiv(sh,0x8B81,C.byref(st));buf=C.create_string_buffer(8192);getlog(sh,8192,None,buf);assert st.value,buf.value.decode()
program=fn(G,'glCreateProgram',U,[])();fn(G,'glAttachShader',None,[U,U])(program,sh);fn(G,'glLinkProgram',None,[U])(program);fn(G,'glGetProgramiv',None,[U,U,C.POINTER(I)])(program,0x8B82,C.byref(st));assert st.value
fn(G,'glUseProgram',None,[U])(program)
tex=U();fn(G,'glGenTextures',None,[I,C.POINTER(U)])(1,C.byref(tex));fn(G,'glBindTexture',None,[U,U])(0x0DE1,tex)
# Six adjacent 3x3 blocks. Solar: all, partial, fully blocked. Lamps: right depth, mixed wrong tags, wrong depth.
data=[]
for y in range(5):
 for x in range(45):
  block=x//5
  tag=[-1.,-1. if y==2 else 0.,.125,.125 if y==2 else -1.,.25,0.,2.125, .125, 2.25][block]
  data.extend((.9,.6,.3,tag) if tag else (0,0,0,0))
arr=(C.c_float*len(data))(*data)
fn(G,'glTexImage2D',None,[U,I,I,I,I,I,U,U,P])(0x0DE1,0,0x881A,45,5,0,0x1908,0x1406,C.cast(arr,P))
param=fn(G,'glTexParameteri',None,[U,U,I]);param(0x0DE1,0x2801,0x2600);param(0x0DE1,0x2800,0x2600)
buffer=U();fn(G,'glGenBuffers',None,[I,C.POINTER(U)])(1,C.byref(buffer));fn(G,'glBindBuffer',None,[U,U])(0x90D2,buffer);N=18;out=(C.c_float*(4*N))();fn(G,'glBufferData',None,[U,C.c_ssize_t,P,U])(0x90D2,C.sizeof(out),None,0x88E8);fn(G,'glBindBufferBase',None,[U,U,U])(0x90D2,0,buffer);fn(G,'glDispatchCompute',None,[U,U,U])(N,1,1);fn(G,'glMemoryBarrier',None,[U])(0xffffffff);fn(G,'glGetBufferSubData',None,[U,C.c_ssize_t,C.c_ssize_t,P])(0x90D2,0,C.sizeof(out),C.cast(out,P));a=[list(out[i*4:i*4+4]) for i in range(N)]
for i,coverage in enumerate([1,1/3,1,1/5,0,0,1,0,0]):
 assert abs(a[i][3]-coverage)<.0001,(i,a[i]);assert abs(a[i][0]-.9*(coverage if i in (0,1,5) else coverage**.5))<.001,(i,a[i]);
assert a[9][:3]==[0,0,0]; assert a[10][0]>0 and abs(a[10][0]*.5-a[11][0])<1e-5
assert a[12][0]>a[13][0]>0;assert a[14][0]>0 and a[15][:3]==[0,0,0];assert abs(a[16][0]-a[16][1])<1e-4;assert a[17][0]>0
print('Actual GLSL reducer and shape functions: 18 cases PASS (RGBA16F input)',a)
