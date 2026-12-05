#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
layout(set=2,binding=0) uniform sampler2D cloud;
layout(set=2,binding=1) uniform sampler2D depth;
layout(std140,set=3,binding=0) uniform Camera CAMERA_BLOCK c;
layout(location=0) out vec4 outColor;
float heightFogTau(float oz,float pz,float distance,float density,float falloff,float reference) {
    float x=falloff*abs(pz-oz);
    float f=x<1e-3?1.0-x*0.5+x*x/6.0:(1.0-exp(-x))/x;
    return density*distance*exp(clamp(-falloff*(min(oz,pz)-reference),-80.0,80.0))*f;
}
// Analytic slab intersection in the oblique aperture coordinates. Ray
// parameter is view depth, so sceneZ clips the interval without another read.
bool solarSlab(float o,float d,float extent,inout float lo,inout float hi) {
    if(abs(d)<1e-6)return o>=0.0&&o<extent;
    float a=-o/d,b=(extent-o)/d;
    lo=max(lo,min(a,b));hi=min(hi,max(a,b));return hi>lo;
}
vec3 solarCoordinates(vec3 p,vec3 u,vec3 v,vec3 axis,vec3 normal,float inv) {
    float t=dot(p,normal)*inv;vec3 q=p-axis*t;
    return vec3(dot(q,u),dot(q,v),t);
}
bool solarInterval(vec3 o,vec3 d,vec2 size,float extent,vec2 endSlope,inout float lo,inout float hi) {
    if(!solarSlab(o.x,d.x,size.x,lo,hi)||!solarSlab(o.y,d.y,size.y,lo,hi)||!solarSlab(o.z,d.z,768.0,lo,hi))return false;
    // Axial t <= intercept + du*u + dv*v, a single half-space.
    float endO=o.z-dot(endSlope,o.xy)-extent,endD=d.z-dot(endSlope,d.xy);
    if(abs(endD)<1e-6){if(endO>0.0)return false;}
    else {float at=-endO/endD;if(endD>0.0)hi=min(hi,at);else lo=max(lo,at);}
    if(hi<=lo)return false;
    return true;
}
void solarVolume(float sceneZ) {
    vec3 ray=c.forward.xyz+c.right.xyz*(vWorld.x/c.projection.x)+c.up.xyz*(vWorld.y/c.projection.y);
    vec3 u=vec3(vUV,0),v=(vLampTint&16u)!=0u?vec3(-u.y,u.x,0):vec3(0,0,1);
    vec3 sun=sunDirectionFromAngles(c.fx2.z,c.outdoor.w),axis=-sun,n=cross(u,v);
    float dn=dot(axis,n);if(abs(dn)<.001)discard;
    vec3 o=solarCoordinates(c.eye.xyz-vTint,u,v,axis,n,1.0/dn);
    vec3 d=solarCoordinates(ray,u,v,axis,n,1.0/dn);
    float lo=max(0.0,c.projection.z),hi=sceneZ;
    float extent=uintBitsToFloat(vStatic);
    vec2 endSlope=uintBitsToFloat(vLightMask);
    if(!solarInterval(o,d,vSun,extent,endSlope,lo,hi))discard;
    float middle=(lo+hi)*.5;vec3 q=o+d*middle;
    float edge=1.0;
    // Fade exterior edges only. Subdivision boundaries remain energy coherent.
    float ew=min(3.0,vSun.x*.25),eh=min(3.0,vSun.y*.25);
    if((vLampTint&1u)!=0u)edge*=smoothstep(0.0,ew,q.x);
    if((vLampTint&2u)!=0u)edge*=smoothstep(0.0,ew,vSun.x-q.x);
    if((vLampTint&4u)!=0u)edge*=smoothstep(0.0,eh,q.y);
    if((vLampTint&8u)!=0u)edge*=smoothstep(0.0,eh,vSun.y-q.y);
    vec3 world=c.eye.xyz+ray*middle;
    float rayScale=length(ray),distance=middle*rayScale;
    float path=(hi-lo)*rayScale;
    float phase=1.0;
    if((vLampTint&32u)!=0u){float g=.35;phase=(1.0-g*g)/pow(1.0+g*g-2.0*g*dot(ray/rayScale,sun),1.5);}
    float noise=textureLod(cloud,vec2(dot(world.xy,vec2(.7071)),world.z-c.fog.w*12.25)/112.0,0.0).r;
    float transmission=exp(-heightFogTau(c.eye.z,world.z,distance,c.fog.x,c.fog.y,c.fog.z));
    // Bounded single-scattering integral, no per-pixel ray marching.
    float alpha=(1.0-exp(-path*.0018))*vLight*phase*edge*(.90+.20*noise)*.26;
    outColor=vec4(c.sun.rgb*c.fx.x*transmission,clamp(alpha,0.0,.65));
}
void main() {
    float d=texelFetch(depth,ivec2(gl_FragCoord.xy),0).r;
    float sceneZ=c.projection.z*c.projection.w/(c.projection.w-d*(c.projection.w-c.projection.z));
    if((vMode&(MODE_SUNBEAM|MODE_SCREEN))==(MODE_SUNBEAM|MODE_SCREEN)){solarVolume(sceneZ);return;}
    vec3 delta=vWorld-c.eye.xyz;
    float layerZ=dot(delta,c.forward.xyz);
    // Both branches already reject fragments at or behind opaque depth.
    // Reject before evaluating the distance, extinction or noise.
    if(sceneZ<=layerZ)discard;
    float distance=length(delta);
    if((vMode&MODE_SUNBEAM)!=0u) {
        // Smooth, continuous sunbeam ribbon (buildShafts). UV.x spans the
        // width (-1..1); UV.y runs from the floor (0) past the opening (1).
        // Keep all attenuation in floating point: the former 1/32 alpha
        // quantization + Bayer dither made broad shafts visibly checkerboard.
        float across=1.0-smoothstep(0.12,1.0,abs(vUV.x));
        float along=smoothstep(0.0,0.16,vUV.y)*(1.0-smoothstep(0.60,1.0,vUV.y));
        // Fade smoothly into nearby geometry using the already-bound scene
        // depth; no extra depth pass or light/shadow query is necessary.
        float near=smoothstep(16.0,80.0,distance)*smoothstep(0.0,36.0,sceneZ-layerZ);
        // Zero alpha adds no light and the shaft pipeline has no depth target.
        if(across<=0.0||along<=0.0||near<=0.0)discard;
        float transmission=exp(-heightFogTau(c.eye.z,vWorld.z,distance,c.fog.x,c.fog.y,c.fog.z));
        // Animate continuously at the prior average speed (35 tics/s *
        // 0.35 world units/tic), rather than jumping on whole game tics.
        float noise=textureLod(cloud,
            vec2(dot(vWorld.xy,vec2(0.7071)),vWorld.z-c.fog.w*12.25)/112.0,0.0).r;
        // Restrained density variation keeps shafts soft without introducing
        // striped/scattered highlights. The average brightness is preserved.
        float glow=vLight*across*along*near*(0.8+0.4*noise)*0.05;
        outColor=vec4(vTint*c.fx.x*transmission,saturate(glow));
        return;
    }
    float soft=saturate((sceneZ-layerZ)/8.0);
    // Suppress sheets edge-on and soften the camera crossing a layer.
    soft*=smoothstep(0.025,0.18,abs(delta.z)/max(distance,0.001));
    soft*=smoothstep(0.0,3.0,abs(delta.z));
    // Zero alpha preserves both color and alpha in the mist blend.
    if(soft<=0.0)discard;
    float transmission=exp(-heightFogTau(c.eye.z,vWorld.z,distance,c.fog.x,c.fog.y,c.fog.z));
    vec2 uv=vWorld.xy/160.0+vec2(c.fog.w*0.009,c.fog.w*0.005)+vUV;
    float noise=textureLod(cloud,uv,0.0).r;
    float alpha=vLight*(0.25+noise*0.75)*soft;
    outColor=vec4(mix(fogHaze(c.fx.yzw)*atmosphericFogScale(c.outdoor.z,c.mood.x),vTint,transmission)*c.fx.x,alpha);
}
