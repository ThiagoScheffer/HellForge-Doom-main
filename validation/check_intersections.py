"""Run actual solar GLSL math in a Mesa compute shader. No game assets required."""
import ctypes as C, os, runpy, math
from pathlib import Path
m=runpy.run_path(str(Path(__file__).with_name('check_glsl.py')))
G=m['G']; fn=m['fn']; P=m['P']; I=m['I']; U=m['U']; base=m['base']; flatten=m['flatten']
def function(file,name):
    s=flatten(file); at=s.index(name+'('); start=s.rfind('\n',0,at)+1; brace=s.index('{',at); depth=1; end=brace+1
    while depth:
        depth+=(s[end]=='{')-(s[end]=='}');end+=1
    return s[start:end]
code='''#version 450 core
layout(local_size_x=1) in;
layout(std430,binding=0) buffer Output { float result[]; };
'''
for name in ('solarSlab','solarCoordinates','solarInterval'):code+=function('mist.frag',name)+'\n'
code+='''
void main(){
    uint i=gl_GlobalInvocationID.x;
    vec3 o=vec3(8,8,-10),d=vec3(0,0,1);vec2 size=vec2(16);float extent=100,lo=0,hi=200;vec2 slope=vec2(0);
    if(i==1u)hi=30.; // scene-depth clamp
    if(i==2u)hi=5.; // opaque scene before entry
    if(i==3u)o.x=20.; // outside prism
    if(i==4u)o.z=20.; // camera inside beam
    if(i==5u){extent=20.;slope=vec2(0,2);} // inclined plane
    if(i==6u)o.x=16.; // half-open internal boundary
    if(i==7u){vec3 u=vec3(0,1,0),v=vec3(0,0,1),axis=vec3(-.8,0,-.6),n=cross(u,v);vec3 p=u*8.+v*8.-axis*10.;o=solarCoordinates(p,u,v,axis,n,1./dot(axis,n));d=solarCoordinates(axis,u,v,axis,n,1./dot(axis,n));}
    result[i]=solarInterval(o,d,size,extent,slope,lo,hi)?hi-lo:0.;
}
'''
create=m['create']; source=m['source']; compile=m['compile']; getiv=m['getiv']; getlog=m['getlog']; shader=create(0x91B9); b=C.c_char_p(code.encode());source(shader,1,C.byref(b),None);compile(shader);st=I();getiv(shader,0x8B81,C.byref(st));buf=C.create_string_buffer(8192);getlog(shader,8192,None,buf);assert st.value,buf.value.decode()
program=fn(G,'glCreateProgram',U,[])();fn(G,'glAttachShader',None,[U,U])(program,shader);fn(G,'glLinkProgram',None,[U])(program);fn(G,'glGetProgramiv',None,[U,U,C.POINTER(I)])(program,0x8B82,C.byref(st));assert st.value
fn(G,'glUseProgram',None,[U])(program);buffer=U();fn(G,'glGenBuffers',None,[I,C.POINTER(U)])(1,C.byref(buffer));bind=fn(G,'glBindBuffer',None,[U,U]);bind(0x90D2,buffer);N=8;arr=(C.c_float*N)();fn(G,'glBufferData',None,[U,C.c_ssize_t,P,U])(0x90D2,C.sizeof(arr),None,0x88E8);fn(G,'glBindBufferBase',None,[U,U,U])(0x90D2,0,buffer);fn(G,'glDispatchCompute',None,[U,U,U])(N,1,1);fn(G,'glMemoryBarrier',None,[U])(0xffffffff);fn(G,'glGetBufferSubData',None,[U,C.c_ssize_t,C.c_ssize_t,P])(0x90D2,0,C.sizeof(arr),C.cast(arr,P));a=list(arr)
expected=[100,20,0,0,80,36,0,100]
assert all(abs(x-y)<1e-4 for x,y in zip(a,expected)),(a,expected)
print('Actual GLSL intersection: 8 cases PASS',a)
