#!/usr/bin/env python3
"""Focused Visor 2.0 tests. --mesa runs optional Linux/Mesa actual GLSL tests.
Root engine build and actual SDL3/Vulkan/Metal tests are separate.
"""
from pathlib import Path
import argparse, os, shlex, subprocess, sys, tempfile, hashlib
root=Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--mesa',action='store_true');args=parser.parse_args()
cc=shlex.split(os.environ.get('CC','gcc'));cxx=shlex.split(os.environ.get('CXX','g++'))
def run(cmd):subprocess.run(cmd,cwd=root,check=True)
with tempfile.TemporaryDirectory(prefix='hellforge-liquid-') as tmp:
    tmp=Path(tmp)
    run(cxx+['-std=c++17','-O2','-Wall','-Wextra','-fsanitize=undefined','tests/visor_policy_test.cpp','-o',str(tmp/'policy')]);run([str(tmp/'policy')])
    # Exact source structures, compile without the unavailable SDL3 headers.
    frame=(root/'platform/gpu3d/frame.cpp').read_text();a=frame.index('struct alignas(16) PresentUniforms');b=frame.index('static void present(',a)
    abi=tmp/'abi.cpp';abi.write_text('#include "platform/scene3d.h"\n#include <cstddef>\n'+frame[a:b]+'''\nint main(){static_assert(sizeof(doom3d::Uniforms)==448);static_assert(sizeof(PresentUniforms)==304);static_assert(offsetof(PresentUniforms,visorStainPos)==176);static_assert(offsetof(PresentUniforms,visorStainData)==240);}\n''')
    run(cxx+['-std=c++17','-I.','-Ilinuxdoom-1.10','-Iplatform',str(abi),'-fsyntax-only'])
    for file in ('p_map','p_inter','r_main'):
        run(cc+['-std=gnu11','-Werror=implicit-function-declaration','-fsyntax-only','-Ilinuxdoom-1.10','-Iplatform','-include','linuxdoom-1.10/i_system.h','linuxdoom-1.10/'+file+'.c'])
    # The baseline weakpoint TU relies on stdio declarations provided by the
    # native build environment; force cstdio for the standalone GCC check.
    run(cxx+['-std=c++17','-include','cstdio','-fsyntax-only','-Ilinuxdoom-1.10','-Iplatform','linuxdoom-1.10/p_weakpoints.cpp'])
    # Exercise the actual blood image builder and cache switch with a mock
    # palette/GPU upload. No geometry, renderer or WAD claim is made here.
    blood=(root/'platform/scene3d/blood.cpp').read_text()
    a=blood.index('template<class PutPixel>\nstatic void paintFootprintMask');b=blood.index('// Bounded, reusable sprite composites',a)
    fixture=tmp/'world.cpp';fixture.write_text('''#include <algorithm>
#include <vector>
#include <unordered_map>
#include <cstdint>
#include <cmath>
#include <cassert>
#include <cstdio>
#include "platform/scene3d/blood_contamination.generated.h"
using byte=unsigned char;
constexpr float doomPi=3.14159265f;
constexpr int bloodKeyBase=-0x40000000,bloodPool=0,bloodSplats=4,bloodSpeckFirst=5,bloodSpecks=3,bloodDrip=8,bloodSmear=9,bloodFootHeavy=10,bloodFootMedium=11,bloodFootFaint=12,LIQUID_TINT_ACID=3;
struct Image{int width,height;std::vector<byte> pixels;};
std::unordered_map<int,Image> images;
struct{int bloodBcont=1;} settings;
static uint32_t hash32(uint32_t h){h^=h>>16;h*=0x7feb352du;h^=h>>15;h*=0x846ca68bu;return h^(h>>16);}
static float hashUnit(int x,int y,uint32_t s){return float(hash32(uint32_t(x)*73856093u^uint32_t(y)*19349663u^s)>>8)/16777216.f;}
static float valueNoise(float x,float y,float scale,uint32_t seed){return hashUnit(int(x/scale),int(y/scale),seed);}
static byte bloodIndex(float s){return byte(std::clamp(int(s*60),0,60));}
static byte bloodTintIndex(byte i,int t){return byte(i+t*64);}
static Image upload(int w,int h,const byte* p){return {w,h,std::vector<byte>(p,p+w*h*2)};}
'''+blood[a:b]+'''
int main(){
    refreshBloodArtwork();
    auto pool=bloodImage(0).pixels,acid=bloodImage(97).pixels,foot=bloodImage(10).pixels,drip=bloodImage(8).pixels;
    for(int n=0;n<4;++n)for(int tint=0;tint<3;++tint){
        auto& im=bloodImage(n+1+tint*32);assert(im.width==32&&im.height==32);
        for(int i=0;i<1024;++i){const bool visible=doom_bcont::worldMasks[n][i]>0;assert(im.pixels[2*i+1]==(visible?255:0));if(visible)assert(im.pixels[2*i]>=64*tint&&im.pixels[2*i]<64*(tint+1));}
    }
    auto authored=bloodImage(1).pixels;settings.bloodBcont=0;refreshBloodArtwork();assert(bloodImage(1).pixels!=authored);
    assert(bloodImage(0).pixels==pool&&bloodImage(97).pixels==acid&&bloodImage(10).pixels==foot&&bloodImage(8).pixels==drip);
    settings.bloodBcont=1;refreshBloodArtwork();assert(bloodImage(1).pixels==authored);
    puts("PASS world authored cutout masks, tint policy, classic toggle and pool/acid/footprint/drip preservation");
}
''')
    run(cxx+['-std=c++17','-O2','-I.','-fsanitize=undefined',str(fixture),'-o',str(tmp/'world')]);run([str(tmp/'world')])
# Check consecutive sampled-image bindings in both variants and their host counts.
shader=(root/'platform/shaders/present.frag').read_text();pipelines=(root/'platform/gpu3d/pipelines.cpp').read_text()
assert 'binding=5) uniform sampler2D visorAtlas' in shader and 'binding=6) uniform sampler2D opticalGlow' in shader
assert 'present_frag,6,0,3' in pipelines and 'present_glow_frag,7,0,3' in pipelines and 'glowActive?7:6' in frame
print('PASS presentation buffer layout and texture binding contract')
if args.mesa:
    for name in ('visor_mesa_test.py','atmospheric_light_mesa_test.py','eclipse_lighting_mesa_test.py'):
        run([sys.executable,'tests/'+name])
print('PASS focused Visor 2.0 validation; native engine and WAD playtest remain separate')
