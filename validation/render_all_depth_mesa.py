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
  vec3 air=vec3(.38,.23,.13),upper=vec3(.12,.085,.07);
  if(dystopian.x==3.0){air=vec3(.32,.42,.51);upper=vec3(.08,.13,.20);}
  if(dystopian.x==4.0){air=vec3(.18,.37,.40);upper=vec3(.035,.13,.16);}
  if(dystopian.x==5.0){air=vec3(.35,.36,.27);upper=vec3(.11,.13,.10);}
  if(dystopian.x==6.0){air=vec3(.015,.02,.035);upper=vec3(.005,.008,.015);}
  DystopianSample s=dystopianScene(ray,angle,rise,fp,air);
  vec3 sky=mix(air,upper,smoothstep(-.12,.5,rise));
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

if __name__=='__main__':
    import hashlib
    names={2:'phobos',3:'deimos',4:'earth_megacity',5:'earth_industrial',6:'lunar'}
    def save(a,path):Image.fromarray(np.rint(np.clip(a[::-1,:,:3],0,1)*255).astype(np.uint8)).save(path)
    hashes=[]
    for q in (1,2,3):
        for mode in (0,1):
            for intensity in (.5,1.,2.):
                a=render(quality=q,mode=mode,intensity=intensity)
                hashes.append(hashlib.sha256(a.tobytes()).hexdigest())
    (root/'validation/phobos_hashes.txt').write_text('\n'.join(hashes)+'\n')
    if os.environ.get('HF_PHOBOS_ONLY'):sys.exit(0)
    for profile,name in names.items():
        print('testing',name,flush=True)
        def r(**kw):return render(profile=profile,**kw)
        for q in (1,2,3):
            a=r(quality=q,mode=1);b=r(quality=q,mode=1,emonly=1);assert np.array_equal(a,b),(name,q,'pass mismatch');assert a[:,:,:3].max()>0,(name,q,'no emission')
            assert r(quality=q,power=3,mode=1)[:,:,:3].max()==0;assert r(quality=q,lights=0,mode=1)[:,:,:3].max()==0
        assert np.array_equal(r(time=0),r(time=123)),name
        assert not np.array_equal(r(motion=1,time=0),r(motion=1,time=123)),name
        assert np.array_equal(r(haze=0),r(fog=0)),name
        assert not np.array_equal(r(haze=0),r(haze=1)),name
        assert not np.array_equal(r(intensity=.5),r(intensity=2)),name
        assert np.array_equal(r(haze=0,intensity=.5),r(haze=0,intensity=2)),name
        assert not np.array_equal(r(quality=1),r(quality=2)),name
        assert not np.array_equal(r(quality=2),r(quality=3)),name
        assert not np.array_equal(r(),r(eye=(200,150,41,0))),name
        a=r(angle=-pi);b=r(angle=pi);delta=np.abs(a-b);print('wrap',delta.mean(),delta.max(),flush=True);assert delta.mean()<.0002 and delta.max()<.025,name
        assert r(atlas=0,mode=1)[:,:,:3].max()>0,name
        if profile==5:
            a=r(power=0,mode=1);b=r(power=3,mode=1);assert np.max(a[:,:,3]-b[:,:,3])>.001,'industrial plume coverage'
            assert np.array_equal(r(power=0,haze=0,mode=1)[:,:,3],r(power=3,haze=0,mode=1)[:,:,3])
        if profile!=6:assert not np.array_equal(r(),r(weather=1)),name
        else:
            # No haze-induced background coverage outside the localized mine dust.
            a=r(haze=0,mode=1);b=r(haze=1,mode=1);assert np.mean(np.abs(a[:,:,3]-b[:,:,3]))<.002,name
        for suffix,params in [('balanced',{}),('dense',dict(intensity=1.5)),('haze_off',dict(haze=0)),('other_heading',dict(angle=.18))]:save(r(**params),root/f'validation/{name}_{suffix}.png')
        print('PASS',name,flush=True)
