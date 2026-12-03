#!/usr/bin/env python3
"""Compile the changed world/sky shaders and execute the actual fog and optical
functions with synthetic geometry on Mesa OpenGL. Requires the 2.0 optical
regression harness; native Vulkan/Metal compilation remains a separate check.
"""
from pathlib import Path
import runpy
# Reuse the previous regression harness's EGL context and texture fixtures.
globals().update({k:v for k,v in runpy.run_path(str(Path(__file__).with_name('optical_halo_mesa_test.py'))).items() if not k.startswith('__')})

def adapted(name,defines=()):
    s=expand(root/name)
    s=re.sub(r'^#extension GL_GOOGLE_include_directive : require\s*','',s,flags=re.M)
    s=re.sub(r'\bset\s*=\s*\d+\s*,\s*','',s)
    s=re.sub(r'\bpacked\b','packedValue',s)
    return s.replace('#version 450','#version 450\n'+'\n'.join('#define '+d+' 1' for d in defines),1)

def compile_variant(name,defines):
    s=adapted(name,defines)
    sh=new(0x8B30); b=B(s.encode());source(sh,1,c.byref(b),None);compile_(sh)
    ok=I();getiv(sh,0x8B81,c.byref(ok));length=I();getiv(sh,0x8B84,c.byref(length))
    buf=c.create_string_buffer(max(length.value,1));log(sh,len(buf),None,buf);delete(sh)
    print(name,defines,'PASS' if ok.value else 'FAIL',buf.value.decode(),flush=True)
    if not ok.value:raise SystemExit(1)

for metal in [(),('METAL',)]:
    for variant in [(),('OPAQUE',),('CUTOUT',),('COVERAGE',),('OVERLAY',)]:
        compile_variant('world.frag',metal+variant)
    for variant in [(),('SURFACE',)]:
        compile_variant('sky.frag',metal+variant)
    compile_variant('glass.frag',metal)
    compile_variant('mist.frag',metal)

# Test that the weather uniform changes the real presentation shader and
# that the two optical controls still independently respect the off state.
def optical_render(air,mode,bi,gi,variant):
    cam=[0.]*108;cam[25]=mode;cam[101]=air;ubo(1,cam)
    photo=[0.]*28;photo[5]=bi;photo[6]=gi;photo[12:16]=[0.,0.,W,H];ubo(2,photo)
    use(progs[variant]);draw(4,0,3);arr=(F*(W*H*4))();read(0,0,W,H,0x1908,0x1406,arr);return arr
cold=optical_render(0,1,.65,0,0);humid=optical_render(1.6,1,.65,0,0)
assert max(humid[i]-cold[i] for i in range(0,len(cold),4))>.02
assert optical_render(1.6,0,0,0,0)[:]==base[:]
assert optical_render(1.6,2,.65,0,0)[:]==legacy[:]
# Restore the original LED input into the broad-glow slot to test spread.
activeTex(0x84C0+5);bindTex(0x0DE1,bloom)
a=optical_render(0,0,0,.65,1);b=optical_render(1.6,0,0,.65,1)
assert max(b[i]-a[i] for i in range(0,len(a),4))>.02
print('PASS: adaptive selective bloom and broad glow; Legacy and Off unchanged',flush=True)

# Run the actual shared lighting code, with a single cool light and a ray
# crossing its volume. Supply a real std430 blocker record to verify that
# an opaque wall suppresses enhanced scattering while an opening passes it.
fragment='#version 450\n'+expand(root/'common.glsl')+'''
layout(std140,binding=0) uniform Camera CAMERA_BLOCK c;
layout(std140,binding=1) uniform Lights FLASH_BLOCK;
layout(std140,binding=2) uniform Fog FOG_BLOCK;
layout(std430,binding=0) readonly buffer Blockers {uvec4 lightWords[];};
#define BLOCKERS
'''+expand(root/'lighting.glsl')+'''
layout(location=0) out vec4 outColor;
void main(){outColor=fogAlong(vec3(160.0,0.0,32.0),vUV.x>0.5,vUV.y>0.5?0.0:2000.0);}
'''
fragment=re.sub(r'\bpacked\b','packedValue',fragment)
frag=shader_of(0x8B30,fragment);prog=createProgram();attach(prog,vs);attach(prog,frag);link(prog);ok=I();getp(prog,0x8B82,c.byref(ok));buf=c.create_string_buffer(4096);getplog(prog,len(buf),None,buf);assert ok.value,buf.value
# Camera x/y/z = 0/0/32; lamp lies to the side of the view ray.
# A horizontal wall between ray and lamp blocks every local sample.
import struct
ssbo=U();genBuffers(1,c.byref(ssbo));bindBuffer(0x90D2,ssbo);bindBase(0x90D2,0,ssbo)
def fog_render(air,wall,quality=1,power=1,fog_on=True):
    cam=[0.]*108;cam[2]=32.;cam[26]=float(fog_on);cam[32:36]=[.0001575,.012,32.,0.];cam[100]=air;cam[103]=quality;ubo(0,cam)
    words=bytearray(4048);struct.pack_into('4I',words,0,1,0,0,0)
    struct.pack_into('5f2If8f',words,16,80.,48.,32.,128.,power,0,1,0.,.3,.6,1.,.35,0.,0.,-1.,0.)
    data=c.create_string_buffer(bytes(words));bindBuffer(0x8A11,buffers[1]);bufferData(0x8A11,len(words),data,0x88E8);bindBase(0x8A11,1,buffers[1])
    data=c.create_string_buffer(struct.pack('8I',1,0,0,0,0,0,0,0));bindBuffer(0x8A11,buffers[2]);bufferData(0x8A11,32,data,0x88E8);bindBase(0x8A11,2,buffers[2])
    data=c.create_string_buffer(struct.pack('8f',-256.,24.,256.,24.,1. if wall else -128.,-1. if wall else 128.,0.,0.))
    bindBuffer(0x90D2,ssbo);bufferData(0x90D2,32,data,0x88E8);use(prog);draw(4,0,3)
    arr=(F*(W*H*4))();read(0,0,W,H,0x1908,0x1406,arr);return arr

def pixel(a,x,y):return tuple(a[(y*W+x)*4+k] for k in range(4))
for quality in range(3):
    dry=fog_render(0,False,quality);wet=fog_render(1,False,quality);blocked=fog_render(1,True,quality)
    off=fog_render(1,False,quality,0);no_fog=fog_render(1,False,quality,1,False)
    assert pixel(wet,8,8)[2]>pixel(dry,8,8)[2]+.02,(quality,pixel(wet,8,8),pixel(dry,8,8))
    assert pixel(wet,8,8)[2]>pixel(wet,8,8)[1]>pixel(wet,8,8)[0]>0
    assert max(pixel(blocked,8,8)[:3])<1e-6,pixel(blocked,8,8)
    assert max(pixel(off,8,8)[:3])<1e-6
    assert pixel(no_fog,8,8)==(0.,0.,0.,1.)
    assert max(pixel(dry,48,8)[:3])<1e-6 # sky has no legacy local glow
    assert pixel(wet,48,8)[2]>.02 # sky has local scattering when humid
    assert max(pixel(wet,48,48)[:3])<1e-6 # local ray terminated at surface
print('PASS: shader scattering, light hue, closed-wall occlusion, light power, sky depth and fog controls at all three quality levels',flush=True)
