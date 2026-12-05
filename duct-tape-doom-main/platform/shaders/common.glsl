// Shared declarations. Sources are Vulkan GLSL; Metal gets MSL translated by
// SPIRV-Cross (scripts/compile_gpu_shaders.cmake).
// SDL_gpu resource sets: vertex 0 resources / 1 uniforms, fragment 2 / 3.
#include "feature_flags.h"
#include "vertex_modes.h"
// Clip space is y up; SDL_gpu flips the Vulkan viewport to match Metal.
// baked: the part of the light already in the bake maps (0: dynamic only).
struct Flash { vec4 position; float strength; uint first,count; float baked; vec4 color,direction; };
struct LightBlocker { vec4 line,opening; };
// right.w: where the wear records start in the sector buffer (0: none);
// forward.w, up.w: how wet the windows and the ground under the sky are.
// mood: x how bright the sky is drawn, yzw its tint (the episode's mood, Game_Mood).
// weather: x how hard it rains (0: dry), yz the wind blowing it (units/s).
// fx: exposure, sky light tint; fx2: render-target pixels per Doom pixel,
// sky light level (0: off), sun yaw, sun disc strength (0: off); texFilter:
// sharp bilinear edge softness in texels, palette mipmaps (0: off);
// outdoor: sun shade/gain, packed sky/window controls (negative when celestial OFF), sun elevation.
// style: PS2-style flag, bolt azimuth, bolt strength/cloud marker, profile/bolt-seed encoding.
// flicker: the current light of the baked flicker groups, group 0 steady.
// atmosphericLight: scattering response, optical diffusion response, wet-film enable, quality (0..2).
// eclipseLight: presentation (0 classic, 1 enhanced, 2 horror), scatter, corona intensity, animation.
// equipmentVision: vision mode, adaptive mode, direct solar dazzle strength, reflected solar glare strength.
#define CAMERA_BLOCK { vec4 eye,right,forward,up,projection,effects,materials,flashlightTint,fog,map,water,sun,bake,fx,fx2,texFilter,outdoor,haze,mood,weather,style; vec4 flicker[4]; vec4 atmosphericLight; vec4 eclipseLight; vec4 equipmentVision; }
#define FLASH_BLOCK { uint flashCount,flashReserved0,flashReserved1,flashReserved2; Flash lights[63]; }
// count, then four light indices, then padding (see doom3d::FogLights).
#define FOG_BLOCK { uvec4 fogA,fogB; }
// Fog haze: the cool grey under a neutral sky, leaning toward the sky's
// color as it saturates (Inferno's red). skyTint is paled halfway to white.
vec3 fogHaze(vec3 skyTint) {
    vec3 hue=clamp(skyTint*2.0-1.0,0.0,1.0);
    float saturation=max(hue.r,max(hue.g,hue.b))-min(hue.r,min(hue.g,hue.b));
    return mix(vec3(0.045,0.055,0.065),0.07*mix(vec3(1),hue,0.65),saturation);
}
// Ambient air radiance follows the visible sky's mood, not the direct beam.
// Keep extinction and local-lamp scattering independent of celestial lighting.
float atmosphericFogScale(float packedControls,float moodBrightness) {
    return clamp(moodBrightness,0.0,packedControls<0.0?0.18:1.0);
}
// A broad, bounded forward lobe for the volcanic aerosol veil. The energy
// is the live celestial intensity (already weather/beam gated), not disc glow.
float volcanicForwardScatter(float cosine,float energy) {
    float t=clamp((cosine-0.45)/0.55,0.0,1.0);
    return 0.16*clamp(energy,0.0,1.0)*t*t*t;
}
// Additional directional lobe only for the enhanced eclipse. The original
// volcanic haze remains unchanged for every other celestial source.
float eclipseForwardScatter(float cosine,float energy,vec4 eclipse) {
    float base=volcanicForwardScatter(cosine,energy);
    if(eclipse.x<.5)return base;
    float q=max(0.0,1.0-clamp(cosine,-1.0,1.0));
    float extra=.16*exp(-q*7.0)+.32*exp(-q*42.0);
    return base+extra*clamp(energy,0.0,1.0)*clamp(eclipse.y,0.0,2.0)*(eclipse.x>1.5?1.35:1.0);
}
// Broad sky reflection, not a directional sun spot. Sky access and local AO
// are included in skyEnergy; the reflected elevation rejects ground rays.
float atmosphericReflectionWeight(float skyEnergy,float gloss,float facing,float reflectedZ,bool frost) {
    float edge=1.0-clamp(facing,0.0,1.0);
    float horizon=clamp((reflectedZ+(frost?0.25:0.12))/(frost?0.65:0.62),0.0,1.0);
    horizon=horizon*horizon*(3.0-2.0*horizon);
    return clamp(skyEnergy,0.0,0.60)*clamp(gloss,0.0,1.0)*horizon*
        (0.045+0.24*edge*edge*edge)*(frost?0.8:1.0);
}
// Canonical world-space direction from a surface toward the global sun.
// The CPU bake, sky disc, glass and world shader all use these same angles.
vec3 sunDirectionFromAngles(float yaw,float elevation) {
    float horizontal=cos(elevation);
    return normalize(vec3(cos(yaw)*horizontal,sin(yaw)*horizontal,sin(elevation)));
}
// Analytic evaluation of the same base noise equation used by
// buildCloudTexture() in scene3d/images.cpp. The sky retains its existing
// texture-sampling path; the world projects this broad field without a new
// sampler, descriptor binding or camera-uniform field.
float globalCloudNoise(vec2 uv) {
    float x=6.28318530718*uv.x,y=6.28318530718*uv.y;
    return clamp(0.5+0.19*sin(x+sin(y))+0.16*cos(2.0*y-x)+
                 0.10*sin(3.0*x+2.0*y),0.0,1.0);
}

// Packed reduction from the CPU Clear-breaks profile. Zero reduction is the
// established 2.8 cloud projection. Preserve the old camera layout.
float celestialCloudProjectionScale(float packed) {
    return packed<0.0?0.0:1.0-float((int(packed)>>5)&31)/16.0;
}
// Shared analytic cloud projection for world and standalone glass reflections.
float celestialCloudTransmission(vec3 world,vec3 sunDirection,vec2 wind,float time,float strength) {
    if(strength<=0.0||sunDirection.z<=0.16)return 1.0;
    float windLength=length(wind);
    wind=windLength>0.001?wind/windLength:normalize(vec2(68.0,22.0));
    vec2 traveled=wind*(110.0*max(time,0.0));
    vec2 slope=sunDirection.xy/sunDirection.z;
    vec2 upper=(world.xy+slope*(4340.0-world.z)-traveled*0.25)/14000.0;
    vec2 lower=(world.xy+slope*(2622.0-world.z)-traveled*0.90)/5700.0+vec2(0.19,0.63);
    float highField=globalCloudNoise(upper);
    float lowField=globalCloudNoise(lower);
    // The thresholds account for the base field's 0.59 weight in the sky blend.
    float high=smoothstep(0.424,0.805,highField)*smoothstep(0.025,0.21,sunDirection.z)*0.59;
    float low=smoothstep(0.483,0.822,lowField)*smoothstep(0.085,0.31,sunDirection.z)*0.74;
    float cover=1.0-(1.0-high)*(1.0-low);
    return mix(1.0,clamp(1.0-0.65*cover,0.35,1.0),strength);
}

#ifdef VERTEX
#define VARYING out
#else
#define VARYING in
#endif
layout(location=0) VARYING vec2 vUV;
layout(location=1) VARYING float vLight;
layout(location=2) VARYING float vDistance;
layout(location=3) flat VARYING uint vMode;
layout(location=4) VARYING vec3 vWorld;
layout(location=5) flat VARYING vec3 vTint;
layout(location=6) flat VARYING uvec2 vLightMask;
layout(location=7) VARYING vec2 vSun;
// Sprites with bake-only lights: static light direction (xyz) and share (w), unorm bytes.
// Walls: a seed per wall section for their uneven tiles (tiles.glsl).
layout(location=8) flat VARYING uint vStatic;
// Sprites: the sector light's lamp color (lampTint in baked_lighting.h), unorm bytes.
layout(location=9) flat VARYING uint vLampTint;

// Camera vector for shallow relief on transient impact materials.
layout(location=10) VARYING vec3 vToEye;

float saturate(float x) {return clamp(x,0.0,1.0);}
vec3 saturate(vec3 x) {return clamp(x,vec3(0.0),vec3(1.0));}
float signalGlow(float time) {
    return mix(0.12,1.0,0.5-0.5*cos(time*2.617994)); // One soft blink every 2.4 seconds.
}
// GLSL leaves % undefined for negative operands.
ivec2 wrapTexel(ivec2 p,ivec2 size) {return p-size*ivec2(floor(vec2(p)/vec2(size)));}
// Ordered 4x4 dither threshold in (0,1), for retro fades instead of smooth alpha.
float bayer4(ivec2 p) {
    const float m[16]=float[16](0.0,8.0,2.0,10.0,12.0,4.0,14.0,6.0,3.0,11.0,1.0,9.0,15.0,7.0,13.0,5.0);
    ivec2 q=p&3;
    return (m[q.y*4+q.x]+0.5)/16.0;
}
