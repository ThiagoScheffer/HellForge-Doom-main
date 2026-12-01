"""Numerical regression of actual Mars GLSL with a synthetic texture sampler.
This is not a GLSL compiler or a GPU rendering test."""
from pathlib import Path
import subprocess,tempfile,os
root=Path(__file__).resolve().parents[1]
shader=(root/'platform/shaders/sky_mars.glsl').read_text()
shim=r'''
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include "platform/sky_cycle_rules.h"
struct vec2 {float x,y;vec2(float a=0):x(a),y(a){}vec2(float a,float b):x(a),y(b){}vec2& operator/=(float s){x/=s;y/=s;return *this;}};
struct vec3 {float x,y,z;vec3(float a=0):x(a),y(a),z(a){}vec3(float a,float b,float c):x(a),y(b),z(c){}vec3(vec2 a,float c):x(a.x),y(a.y),z(c){}vec3& operator*=(float s){x*=s;y*=s;z*=s;return *this;}vec3& operator+=(vec3 a){x+=a.x;y+=a.y;z+=a.z;return *this;}};
struct vec4{float x,y,z,w;};
vec4 celestialOptions{};int skyCloudPattern=0;
vec2 operator+(vec2 a,vec2 b){return {a.x+b.x,a.y+b.y};}vec2 operator*(vec2 a,float b){return {a.x*b,a.y*b};}vec2 operator/(vec2 a,float b){return a*(1/b);}
vec3 operator+(vec3 a,vec3 b){return {a.x+b.x,a.y+b.y,a.z+b.z};}vec3 operator*(vec3 a,float b){return {a.x*b,a.y*b,a.z*b};}vec3 operator*(vec3 a,vec3 b){return {a.x*b.x,a.y*b.y,a.z*b.z};}
float dot(vec2 a,vec2 b){return a.x*b.x+a.y*b.y;}float dot(vec3 a,vec3 b){return a.x*b.x+a.y*b.y+a.z*b.z;}
vec3 cross(vec3 a,vec3 b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
float length(vec2 a){return std::sqrt(dot(a,a));}vec3 normalize(vec3 a){return a*(1/std::sqrt(dot(a,a)));}
float max(float a,float b){return std::max(a,b);}float clamp(float a,float b,float c){return std::clamp(a,b,c);}
float mix(float a,float b,float t){return a+(b-a)*t;}vec3 mix(vec3 a,vec3 b,float t){return {mix(a.x,b.x,t),mix(a.y,b.y,t),mix(a.z,b.z,t)};}
float smoothstep(float a,float b,float x){float t=clamp((x-a)/(b-a),0,1);return t*t*(3-2*t);}
float atan(float y,float x){return std::atan2(y,x);}double abs(double x){return std::abs(x);}
vec3 sqrt(vec3 a){return {std::sqrt(a.x),std::sqrt(a.y),std::sqrt(a.z)};}
vec3 skyEmissionGain(){return vec3(4.f,3.f,2.f);}vec3 sunDirectionFromAngles(float yaw,float elev){return normalize({float(std::cos(yaw)*std::cos(elev)),float(std::sin(yaw)*std::cos(elev)),float(std::sin(elev))});}
struct Texel{float r;};Texel textureLod(int,vec2 p,float){return {float(.5+.49*std::sin(p.x*12.1)*std::sin(p.y*7.3))};}
'''
test=r'''
void check(bool b){if(!b)std::abort();}
int main(){unsigned samples=0;const vec3 sky(.08f,.12f,.2f);
for(auto env:{doom_cycle::Environment::Phobos,doom_cycle::Environment::Deimos}) {
 celestialOptions.y=doom_cycle::marsAngularRadius(env);auto center=marsCenter();auto right=normalize(cross(vec3(0,0,1),center));auto up=cross(center,right);
 check(marsDiskMask(center)==1);check(marsDiskMask(center*(-1))==0);
 for(int a=0;a<=360;a+=5)for(int r=0;r<=120;r+=2){
  float angle=a*3.14159265358979323846f/180.f,d=celestialOptions.y*r*.01f;
  auto ray=normalize(center*std::cos(d)+(right*std::cos(angle)+up*std::sin(angle))*std::sin(d));
  float mask=marsDiskMask(ray);check(mask>=0&&mask<=1);
  if(r<=96)check(mask==1);
  if(r>=104)check(mask==0);
  for(float phase:{0.f,.25f,.5f,.75f,1.f})for(float vis:{0.f,.5f,1.f}) {
   celestialOptions.z=vis;celestialOptions.w=phase;auto color=skyMars(sky,ray);
   for(float v:{color.x,color.y,color.z})check(std::isfinite(v)&&v>=0&&v<2.5f);
   if(vis==0||mask==0)check(color.x==sky.x&&color.y==sky.y&&color.z==sky.z);
   ++samples;
  }
 }
 check(dot(center,marsCenter())>.99999f);
}
std::printf("%u Mars projection/phase/visibility samples passed\n",samples);}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d);(p/'test.cpp').write_text(shim+shader+test)
 for flags in (['-O2','-Wall','-Wextra','-Werror'],['-O1','-fsanitize=undefined','-fno-sanitize-recover=all']):
  subprocess.run([os.getenv('CXX','g++'),'-std=c++17',*flags,'-I',str(root),str(p/'test.cpp'),'-o',str(p/'test')],check=True)
  subprocess.run([str(p/'test')],check=True)
