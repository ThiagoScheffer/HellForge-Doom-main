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
struct Camera {vec4 forward,sun,outdoor,fx2,equipmentVision;};
Camera c;
float celestialVisual;
float saturate(float x){return clamp(x,0.0,1.0);}
'''
# Use actual implementations from the overlay.
for file,name in [('common.glsl','sunDirectionFromAngles'),('sky.frag','skySunDirection'),('sky.frag','solarOpticalGaze'),('sky.frag','skyLunarShare'),('sky.frag','solarOpticalRadiance'),('world/surface_light.glsl','solarReflectionGlare'),('present.frag','solarVeilStrength')]:
    # skyLunarShare first occurrence is a forward declaration; select definition.
    if name=='skyLunarShare':
        s=flatten(file); at=s.index('float skyLunarShare() {'); code+=s[at:s.index('}',at)+1]+'\n'
    else: code+=function(file,name)+'\n'
code+='''
float direct(float elevation,float angle,float visibility,float strength,float disc,float moon,float sourceAngle) {
    c.outdoor.w=elevation;c.fx2.z=0.;c.fx2.w=disc;c.sun.rgb=vec3(1.);
    c.equipmentVision.z=strength;celestialVisual=moon;
    vec3 sun=skySunDirection();c.forward.xyz=sun*cos(angle)+vec3(0,1,0)*sin(angle);
    vec3 ray=sun*cos(sourceAngle)+vec3(0,1,0)*sin(sourceAngle),broad;
    vec3 rad=solarOpticalRadiance(ray,visibility,broad);
    return rad.r;
}
void main(){
    uint i=gl_GlobalInvocationID.x;
    if(i==0)result[i]=direct(.1,0.,1.,.65,1.,0.,0.);
    else if(i==1)result[i]=direct(.1,0.,0.,.65,1.,0.,0.);
    else if(i==2)result[i]=direct(.1,0.,.5,.65,1.,0.,0.);
    else if(i==3)result[i]=direct(.1,0.,1.,0.,1.,0.,0.);
    else if(i==4)result[i]=direct(.1,0.,1.,.65,0.,0.,0.);
    else if(i==5)result[i]=direct(.1,0.,1.,.65,1.,1.,0.);
    else if(i==6)result[i]=direct(.1,1.57,1.,.65,1.,0.,0.);
    else if(i==7)result[i]=direct(.1,.78,1.,.65,1.,0.,0.);
    else if(i==8)result[i]=direct(.8,0.,1.,.65,1.,0.,0.);
    else if(i==9)result[i]=direct(.1,0.,1.,.65,1.,0.,.3);
    else if(i==10)result[i]=solarReflectionGlare(.5,1.,.8,.1,1.,.55);
    else if(i==11)result[i]=solarReflectionGlare(0.,1.,.8,.1,1.,.55);
    else if(i==12)result[i]=solarReflectionGlare(.5,1.,0.,.1,1.,.55);
    else if(i==13)result[i]=solarReflectionGlare(.5,0.,.8,.1,1.,.55);
    else if(i==14)result[i]=solarReflectionGlare(.5,1.,.8,.1,1.,0.);
    else if(i==15)result[i]=solarReflectionGlare(.5,1.,.8,1.,1.,.55);
    else if(i==16)result[i]=solarVeilStrength(.025,0.);
    else if(i==17)result[i]=solarVeilStrength(0.,0.);
    else if(i==18)result[i]=solarVeilStrength(.025,1.);
    else if(i==19)result[i]=solarVeilStrength(100.,0.);
    else {float x=float(i-20u)/999.0; result[i]=solarVeilStrength(x*.04,0.);}
}'''
create=m['create']; source=m['source']; compile=m['compile']; getiv=m['getiv']; getlog=m['getlog']; shader=create(0x91B9); b=C.c_char_p(code.encode());source(shader,1,C.byref(b),None);compile(shader);st=I();getiv(shader,0x8B81,C.byref(st));buf=C.create_string_buffer(8192);getlog(shader,8192,None,buf);assert st.value,buf.value.decode()
program=fn(G,'glCreateProgram',U,[])();fn(G,'glAttachShader',None,[U,U])(program,shader);fn(G,'glLinkProgram',None,[U])(program);fn(G,'glGetProgramiv',None,[U,U,C.POINTER(I)])(program,0x8B82,C.byref(st));assert st.value
fn(G,'glUseProgram',None,[U])(program);buffer=U();fn(G,'glGenBuffers',None,[I,C.POINTER(U)])(1,C.byref(buffer));bind=fn(G,'glBindBuffer',None,[U,U]);bind(0x90D2,buffer);N=1020;arr=(C.c_float*N)();fn(G,'glBufferData',None,[U,C.c_ssize_t,P,U])(0x90D2,C.sizeof(arr),None,0x88E8);fn(G,'glBindBufferBase',None,[U,U,U])(0x90D2,0,buffer);fn(G,'glDispatchCompute',None,[U,U,U])(N,1,1);fn(G,'glMemoryBarrier',None,[U])(0xffffffff);fn(G,'glGetBufferSubData',None,[U,C.c_ssize_t,C.c_ssize_t,P])(0x90D2,0,C.sizeof(arr),C.cast(arr,P));a=list(arr)
assert a[0]>0 and abs(a[2]/a[0]-.5)<1e-5
assert all(abs(a[i])<1e-7 for i in [1,3,4,5,6,11,12,13,14,17,18])
assert 0<a[7]<a[0] and 0<a[8]<a[0] and 0<a[9]<a[0]
assert 0<a[15]<a[10]<=.55*.55+1e-6
assert 0<a[16]<.42 and abs(a[19]-.42)<1e-6
assert all(0<=x<=.42+1e-6 and math.isfinite(x) for x in a[20:])
assert all(a[i]<=a[i+1]+1e-7 for i in range(20,N-1))
print('Actual GLSL compute: 1020 cases passed.')
print('Direct core, half transmission, edge gaze, high sun:',*[round(a[i],6) for i in (0,2,7,8)])
print('Reflected glint grazing, head-on:',*[round(a[i],6) for i in (10,15)])
print('Veil 0.025 meter, protected HUD, cap:',*[round(a[i],6) for i in (16,18,19)])
