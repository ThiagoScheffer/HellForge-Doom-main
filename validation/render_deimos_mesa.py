"""Standalone shader tests. Full sky syntax compiled by check_glsl_mesa.
Requires Mesa EGL/GL, Pillow, numpy. No game/SDL or WAD needed.
HF_BASELINE_PLATFORM points to extracted updated platform archive.
"""
from check_glsl_mesa import *
import json, numpy as np, zlib, hashlib, math
from PIL import Image
W,H=1120,630
shader_src=flatten('sky_dystopian.glsl')
# Baseline recursive includes, without consulting overlay.
def original_flatten(p):
    return re.sub(r'^\s*#include\s+"([^"]+)".*$',lambda m:original_flatten(p.parent/m[1]),p.read_text(),flags=re.M)
depth=(base/'sky_depth.glsl').read_text();depth=depth[depth.index('vec3 skyDepthEye('):depth.index('vec2 skyShellUV(')]
pre='''#version 450 core
layout(location=0) out vec4 outColor;
layout(binding=0) uniform sampler2D dystopianColorAtlas;
layout(binding=1) uniform sampler2D dystopianEmissionAtlas;
struct Camera { vec4 eye, fog, haze, materials, weather, mood, sun; };
uniform Camera c;
uniform vec4 depthOrigin, dystopian, dystopianOptions, dystopianPass, celestialOptions;
layout(binding=3) uniform sampler2D marsPlanet;
layout(binding=4) uniform sampler2D skyCloudPattern;
vec3 skyEmissionGain(){return 1./max(c.mood.x*c.mood.yzw,vec3(.02));}
vec3 sunDirectionFromAngles(float yaw,float el){return normalize(vec3(cos(yaw)*cos(el),sin(yaw)*cos(el),sin(el)));}
uniform float yaw;
uniform int outputMode;
const float skyTurns=6.2831853;
'''+depth+flatten('sky_mars.glsl')
post='''
void main(){
    vec2 q=gl_FragCoord.xy/vec2(1120,630)*2.-1.;
    vec3 ray=normalize(vec3(cos(yaw),sin(yaw),0)+vec3(sin(yaw),-cos(yaw),0)*q.x+vec3(0,0,q.y*630./1120.));
    float angle=atan(ray.y,ray.x), rise=ray.z/length(ray.xy);
    float fp=max(length(dFdx(ray)),length(dFdy(ray)));
    vec3 air=int(dystopian.x)==3?vec3(.36,.47,.56):vec3(.62,.39,.24),upper=int(dystopian.x)==3?vec3(.12,.18,.25):vec3(.33,.25,.22);
    DystopianSample s=dystopianScene(ray,angle,rise,fp,air);
    vec3 sky=mix(air,upper,smoothstep(-.05,.53,rise));
    // Synthetic red cloud gradient to expose layer edges; not the game sky.
    sky+=vec3(.12,.065,.025)*(.5+.5*sin(angle*11.+sin(rise*30.)+rise*15.))*smoothstep(0.,.3,rise);
    if(celestialOptions.y>0.0)sky=skyMars(sky,ray);
    if(outputMode==1){outColor=vec4(s.emission,s.coverage);return;}
    if(outputMode==2){outColor=vec4(vec3(s.coverage),1);return;}
    outColor=vec4((sky*(1.-s.coverage)+s.color)*c.mood.x+s.emission,1);
}
'''
vert='''#version 450 core
void main(){vec2 p=vec2((gl_VertexID<<1)&2,gl_VertexID&2);gl_Position=vec4(p*2.-1.,0,1);}
'''
def shader(t,s):
    h=create(t);ptr=C.c_char_p(s.encode());source(h,1,C.byref(ptr),None);compile(h);st=I();getiv(h,0x8B81,C.byref(st));length=I();getiv(h,0x8B84,C.byref(length));buf=C.create_string_buffer(max(length.value,1));getlog(h,len(buf),None,buf);assert st.value,buf.value;return h
def link(src):
    p=fn(G,'glCreateProgram',U,[])();attach=fn(G,'glAttachShader',None,[U,U]);attach(p,shader(0x8B31,vert));attach(p,shader(0x8B30,pre+src+post));fn(G,'glLinkProgram',None,[U])(p);st=I();fn(G,'glGetProgramiv',None,[U,U,C.POINTER(I)])(p,0x8B82,C.byref(st));assert st.value;return p
program=link(shader_src)
old_program=link(original_flatten(Path(os.environ['HF_REGRESSION_PLATFORM'])/'shaders/sky_dystopian.glsl'))
genTex=fn(G,'glGenTextures',None,[I,C.POINTER(U)]);bindTex=fn(G,'glBindTexture',None,[U,U]);active=fn(G,'glActiveTexture',None,[U]);storage=fn(G,'glTexStorage2D',None,[U,I,U,I,I]);upload=fn(G,'glTexSubImage2D',None,[U,I,I,I,I,I,U,U,P]);param=fn(G,'glTexParameteri',None,[U,U,I]);T=0x0DE1
fn(G,'glPixelStorei',None,[U,I])(0x0CF5,1)
def decode(path,name):
    s=path.read_text()
    chunks=re.findall(r'inline constexpr char '+name+r'_\d+\[\]\s*=\s*(.*?);',s,re.S)
    if chunks:
        if '\\x' in chunks[0]: packed=b''.join(bytes.fromhex(''.join(re.findall(r'\\x([0-9a-f]{2})',block))) for block in chunks)
        else: packed=b''.join(bytes(int(x,8) for x in re.findall(r'\\([0-7]{3})',block)) for block in chunks)
    else:
        v=re.search(r'\b'+name+r'\[\]\s*=\s*\{(.*?)\};',s,re.S).group(1)
        packed=bytes(int(x,0) for x in v.replace('\n','').split(',') if x.strip())
    raw=zlib.decompress(packed)
    if 'namespace deimos_hd_art' in s:
        m=json.loads((root/'artwork/deimos_hd_atlas_manifest.json').read_text())['hashes'][name]
        assert hashlib.sha256(packed).hexdigest()==m['compressed_sha256']
        assert hashlib.sha256(raw).hexdigest()==m['decoded_sha256']
    return raw
def load_atlas(path,width,height,channels):
    textures=[]
    for ch,name in enumerate(('color','emission')):
        data=decode(path,name);nch=channels[ch];tex=U();genTex(1,C.byref(tex));active(0x84C0+ch);bindTex(T,tex);storage(T,5,0x8058 if nch==4 else 0x8229,width,height);off=0
        for l in range(5):
            w,h=width>>l,height>>l;n=w*h*nch;a=np.frombuffer(data[off:off+n],np.uint8);upload(T,l,0,0,w,h,0x1908 if nch==4 else 0x1903,0x1401,a.ctypes.data);off+=n
        assert off==len(data)
        for k,v in [(0x2801,0x2703),(0x2800,0x2601),(0x2802,0x812F),(0x2803,0x812F),(0x813D,4)]:param(T,k,v)
        textures.append(tex)
    return textures
hell=load_atlas(base.parent/'scene3d/inferno_art.generated.h',2624,2768,[4,1]);old=load_atlas(base.parent/'scene3d/dystopian_art.generated.h',2048,2048,[4,4]);phobos=load_atlas(base.parent/'scene3d/phobos_hd_art.generated.h',2240,3120,[4,4]);m=json.loads((root/'artwork/deimos_hd_atlas_manifest.json').read_text());deimos=load_atlas(root/'platform/scene3d/deimos_hd_art.generated.h',m['width'],m['height'],[4,4])
# Upload actual existing Mars atlas with all eleven mip levels.
data=decode(base.parent/'scene3d/mars_planet.generated.h','packed');mars=U();genTex(1,C.byref(mars));active(0x84C3);bindTex(T,mars);storage(T,11,0x8058,1024,1024);off=0
for level in range(11):
    n=1024>>level;part=np.frombuffer(data[off:off+n*n*4],np.uint8);upload(T,level,0,0,n,n,0x1908,0x1401,part.ctypes.data);off+=n*n*4
assert off==len(data)
for k,v in [(0x2801,0x2703),(0x2800,0x2601),(0x2802,0x812F),(0x2803,0x812F)]:param(T,k,v)
active(0x84C2);tex=U();genTex(1,C.byref(tex));bindTex(T,tex);storage(T,1,0x8814,W,H)
fbo=U();fn(G,'glGenFramebuffers',None,[I,C.POINTER(U)])(1,C.byref(fbo));fn(G,'glBindFramebuffer',None,[U,U])(0x8D40,fbo);fn(G,'glFramebufferTexture2D',None,[U,U,U,U,I])(0x8D40,0x8CE0,T,tex,0);assert fn(G,'glCheckFramebufferStatus',U,[U])(0x8D40)==0x8CD5
vao=U();fn(G,'glGenVertexArrays',None,[I,C.POINTER(U)])(1,C.byref(vao));fn(G,'glBindVertexArray',None,[U])(vao);fn(G,'glViewport',None,[I,I,I,I])(0,0,W,H)
loc=fn(G,'glGetUniformLocation',I,[U,C.c_char_p]);v4=fn(G,'glUniform4f',None,[I,C.c_float,C.c_float,C.c_float,C.c_float]);v1=fn(G,'glUniform1f',None,[I,C.c_float]);vi=fn(G,'glUniform1i',None,[I,I]);draw=fn(G,'glDrawArrays',None,[U,I,I]);read=fn(G,'glReadPixels',None,[I,I,I,I,U,U,P]);use=fn(G,'glUseProgram',None,[U]);
def render(profile=3,quality=3,power=1,lights=1,haze=1,intensity=1,fog=1,motion=0,time=0,emonly=0,mode=0,eye=(0,0,41,0),angle=0,atlas=1,baseline=False,weather=0,mood=.8,sun=.6,hd=1,planet=0):
    p=old_program if baseline else program;use(p)
    for ch,t in enumerate(hell if profile==7 else phobos if profile==2 else deimos if profile==3 and hd and not baseline else old):active(0x84C0+ch);bindTex(T,t)
    for k,v in [('c.eye',eye),('c.fog',(0,0,0,time)),('c.haze',(0,0,0,0)),('c.materials',(0,0,fog,0)),('c.weather',(weather,0,0,0)),('c.mood',(mood,1,1,1)),('c.sun',(1,.91,.81,sun)),('depthOrigin',(0,0,41,0)),('dystopian',(profile,quality,2,power)),('dystopianOptions',(lights,haze,motion,17)),('dystopianPass',(emonly,atlas,intensity,hd if profile==3 and not baseline else 0)),('celestialOptions',(0,planet,1,.85))]:v4(loc(p,k.encode()),*v)
    v1(loc(p,b'yaw'),angle);vi(loc(p,b'outputMode'),mode);draw(4,0,3);a=np.empty((H,W,4),np.float32);read(0,0,W,H,0x1908,0x1406,a.ctypes.data);assert np.isfinite(a).all();return a

def save(a,name):Image.fromarray(np.rint(np.clip(a[::-1,:,:3],0,1)*255).astype(np.uint8)).save(root/'validation'/name)
if __name__=='__main__':
    normal=render(planet=.62);save(normal,'deimos_hd_twilight.png');save(render(mood=.20,sun=0,planet=.62),'deimos_hd_night.png');save(render(mood=1,sun=1,planet=.62),'deimos_hd_day.png');save(render(mood=.20,sun=0,power=3,planet=.62),'deimos_hd_blackout.png');save(render(eye=(350,-250,71,0),planet=.62),'deimos_hd_translated.png');save(render(mode=1,mood=.2,sun=0),'deimos_hd_night_emission.png');save(render(planet=0),'deimos_hd_mars_off.png')
    assert not np.array_equal(render(planet=.62),render(planet=0))
    for q in (1,2,3):
        assert render(quality=q,mode=1)[:,:,:3].max()>0
        assert np.array_equal(render(quality=q,mode=1),render(quality=q,mode=1,emonly=1))
        assert render(quality=q,power=3,mode=1)[:,:,:3].max()==0
        assert render(quality=q,lights=0,mode=1)[:,:,:3].max()==0
    assert np.array_equal(render(time=0),render(time=123))
    assert not np.array_equal(render(motion=1,time=0),render(motion=1,time=123))
    assert np.array_equal(render(haze=0),render(fog=0))
    assert not np.array_equal(render(intensity=.5),render(intensity=2))
    assert not np.array_equal(normal,render(eye=(350,-250,71,0),planet=.62))
    assert render(mood=.2,sun=0,mode=1)[:,:,:3].sum()>render(mood=1,sun=1,mode=1)[:,:,:3].sum()
    for a,b in [(0,2*math.pi),(-math.pi,math.pi)]:
        diff=np.abs(render(angle=a)-render(angle=b));print('wrap',a,b,'mean',diff.mean(),'max',diff.max(),flush=True);assert diff.mean()<.0002 and diff.max()<.04
    print('Deimos HD depth, emission, power, motion, day/night, haze, Mars, wrapping PASS',flush=True)
    n=0
    for p in range(2,8):
        for q in (1,2,3):
            for mode in (0,1):
                params=dict(profile=p,quality=q,mode=mode,eye=(80,30,41,0),angle=.2,hd=0)
                assert np.array_equal(render(**params),render(**params,baseline=True)),(p,q,mode)
                n+=1
        print('Fallback/other profile',p,'unchanged',flush=True)
    print(n,'baseline regression outputs bit-identical',flush=True)
