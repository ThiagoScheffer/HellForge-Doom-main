"""CPU regression of the production star field (not a GLSL compiler).
Translate only three GLSL vector swizzles and supply vector math on the CPU.
Run from any directory: python tests/night_star_shader.py
"""
from pathlib import Path
import os, subprocess, tempfile
root=Path(__file__).resolve().parents[1]
shader=(root/'platform/shaders/sky_stars.glsl').read_text()
for swizzle,expr in [('ray.xy','vec2(ray.x,ray.y)'),('ray.yz','vec2(ray.y,ray.z)'),('ray.xz','vec2(ray.x,ray.z)')]:
    assert shader.count(swizzle)==1
    shader=shader.replace(swizzle,expr)
shim=r'''
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
using uint=uint32_t;
struct vec2 {float x,y; explicit vec2(float a=0):x(a),y(a){} vec2(float a,float b):x(a),y(b){} };
struct vec3 {float x,y,z; explicit vec3(float a=0):x(a),y(a),z(a){} vec3(float a,float b,float c):x(a),y(b),z(c){} };
struct uvec2 {uint x,y; explicit uvec2(vec2 v):x(uint(v.x)),y(uint(v.y)){} };
vec2 operator+(vec2 a,vec2 b){return vec2(a.x+b.x,a.y+b.y);}
vec2 operator+(vec2 a,float b){return a+vec2(b);}
vec2 operator-(vec2 a,vec2 b){return vec2(a.x-b.x,a.y-b.y);}
vec2 operator*(vec2 a,float b){return vec2(a.x*b,a.y*b);}
vec2 operator*(float a,vec2 b){return b*a;}
vec2 operator/(vec2 a,float b){return a*(1/b);}
vec3 operator*(vec3 a,float b){return vec3(a.x*b,a.y*b,a.z*b);}
vec3 abs(vec3 a){return vec3(std::abs(a.x),std::abs(a.y),std::abs(a.z));}
float length(vec2 a){return std::hypot(a.x,a.y);}
vec2 floor(vec2 a){return vec2(std::floor(a.x),std::floor(a.y));}
vec2 fract(vec2 a){return a-floor(a);}
vec2 clamp(vec2 a,vec2 b,vec2 c){return vec2(std::clamp(a.x,b.x,c.x),std::clamp(a.y,b.y,c.y));}
float max(float a,float b){return std::max(a,b);}
float min(float a,float b){return std::min(a,b);}
float mix(float a,float b,float t){return a+(b-a)*t;}
vec3 mix(vec3 a,vec3 b,float t){return vec3(mix(a.x,b.x,t),mix(a.y,b.y,t),mix(a.z,b.z,t));}
float smoothstep(float a,float b,float x){float t=std::clamp((x-a)/(b-a),0.f,1.f);return t*t*(3.f-2.f*t);}
'''
tests=r'''
void check(bool b){if(!b)std::abort();}
vec3 direction(int face,float x,float y){
    float u=x/48.f-1.f,v=y/48.f-1.f;
    vec3 a=face==4?vec3(u,v,1):face<=1?vec3(face==0?1:-1,u,v):vec3(u,face==2?1:-1,v);
    return a*(1.f/std::sqrt(a.x*a.x+a.y*a.y+a.z*a.z));
}
int main(){
    unsigned candidates=0,visible=0,borders=0,points=0;
    for(int face=0;face<5;++face)for(int y=face==4?0:48;y<96;++y)for(int x=0;x<96;++x){
        uint seed=starHash(uint(x+96*y+9216*face)+0x2ca35d19u);
        if(starRandom(seed)<.12f){
            ++candidates;
            float a=.32f+.36f*starRandom(seed^0x8241ac39u),b=.32f+.36f*starRandom(seed^0x5ca8de17u);
            auto ray=direction(face,x+a,y+b);
            for(float pixel:{.0008f,.0015f,.0025f,.004f,.008f}){
                vec3 rgb=nightStarField(ray,pixel);
                check(std::isfinite(rgb.x)&&rgb.x>=0&&rgb.x<=1.061f&&rgb.y>=0&&rgb.y<=1.061f&&rgb.z>=0&&rgb.z<=1.061f);
                if(pixel==.0015f&&ray.z>.38f){check(rgb.x>0);++visible;}
                ++points;
            }
        }
        for(float pixel:{.0015f,.004f,.008f}){
            vec3 edge=nightStarField(direction(face,float(x),y+.5f),pixel);
            check(edge.x==0&&edge.y==0&&edge.z==0);++borders;
        }
    }
    for(float radius:{.045f,.065f,.095f,.16f})for(float footprint:{.0001f,.1f,.2f,.4f,.9f}){
        float last=1;
        for(int i=0;i<=1000;++i){float a=starDot(i/1000.f,radius,footprint);check(a<=last+1.e-6f&&a>=0&&a<=1);last=a;}
        check(starDot(.30f,radius,footprint)==0);
    }
    check(candidates>3000&&candidates<3700&&visible>1000);
    std::printf("%u occupied upper-hemisphere cells; %u resolved high-sky centers; %u footprint samples; %u empty border samples\n",candidates,visible,points,borders);
}
'''
with tempfile.TemporaryDirectory() as tmp:
    p=Path(tmp); (p/'test.cpp').write_text(shim+shader+tests)
    for flags in (['-O2','-Wall','-Wextra','-Werror'],['-O1','-fsanitize=undefined','-fno-sanitize-recover=all']):
        subprocess.run([os.getenv('CXX','g++'),'-std=c++17',*flags,str(p/'test.cpp'),'-o',str(p/'test')],check=True)
        subprocess.run([str(p/'test')],check=True)
