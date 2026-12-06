#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
#include "wcf_dissolve.glsl"
#include "abyssal.glsl"
// A separate depth-tested pass selects emission, so ordinary bright artwork
// and the HUD never become bloom sources. Dark geometry still occludes it.
layout(set=2,binding=0) uniform sampler2D image;
layout(set=2,binding=1) uniform sampler2D palette;
layout(set=2,binding=2) uniform sampler2D nextImage;
// The shore map, caustic pattern, sector heights and camera feed the glowing
// liquid edges (edgeStrip in world/shore.glsl), so they bloom like the edge
// textures they copy. Storage buffers follow the samplers in SPIR-V but the
// uniform blocks in SDL_gpu's Metal layout.
layout(set=2,binding=3) uniform sampler2D shore;
layout(set=2,binding=4) uniform sampler2D causticPattern;
#ifdef OPTICAL_GLOW
layout(set=2,binding=5) uniform sampler2D opticalMask;
layout(set=2,binding=6) uniform sampler2D nextOpticalMask;
#endif
#ifdef METAL
#define SECTOR_BINDING 2
#elif defined(OPTICAL_GLOW)
#define SECTOR_BINDING 7
#else
#define SECTOR_BINDING 5
#endif
layout(std430,set=2,binding=SECTOR_BINDING) readonly buffer Sectors { vec4 sectorInfo[]; };
layout(std140,set=3,binding=0) uniform Blend {
    float blend; float poolMaterial; float signalLED; float materialBloom;
#ifdef OPTICAL_GLOW
    vec4 optical; // Current and next mask overrides, next signal LED, additive weapon.
#endif
};
layout(std140,set=3,binding=1) uniform Camera CAMERA_BLOCK c;
layout(location=0) out vec4 outColor;
#include "indexed.glsl"
#include "world/shore.glsl"
#include "living_surfaces.h"
#include "world/liquid_material.glsl"
#ifdef OPTICAL_GLOW
float wallMask(sampler2D art,sampler2D eligible,float filtered,float signal,vec2 at) {
    if(filtered<=0.0)
        return signal>0.0?signalMaskAt(art,at,true,c.fog.w):maskAt(art,at,true);
    float weight=textureLod(eligible,at/vec2(textureSize(art,0)),0.0).r;
    int index=int(round(texelFetch(art,wrapTexel(ivec2(floor(at)),textureSize(art,0)),0).r*255.0));
    return weight*(signal>0.0&&index>=176&&index<=191?signalGlow(c.fog.w):1.0);
}

vec3 spriteOpticalEmission(vec4 color) {
    if((vMode&(MODE_FUZZ|MODE_WOUND))!=0u)return vec3(0.0);
    float e=0.0;
    if((vMode&MODE_OPTICAL_GLOW_SOURCE)!=0u&&eyeGlow(image,vUV)<=0.0) {
        ivec2 size=textureSize(opticalMask,0);
        e=texelFetch(opticalMask,clamp(ivec2(floor(vUV)),ivec2(0),size-1),0).r;
    }
    e=max(e,max(weaponEmission(image,vUV,vMode),monsterHandEmission(image,vUV,vMode)));
    return color.rgb*e*((vMode&MODE_PICKUP)!=0u?0.45:0.75);
}
#endif
// Alpha in opaque optical draws is a reserved solar-only signal. Additive
// weapon draws still need their original coverage for source RGB blending;
// the additive pipeline keeps the destination alpha untouched.
float opticalAlpha(float coverage) {
#ifdef OPTICAL_GLOW
    return optical.w>0.0?coverage:0.0;
#else
    return 0.0;
#endif
}
void main() {
    bool sprite=(vMode&MODE_SPRITE)!=0u;
    uint material=uint(poolMaterial);
    // Independent, unblurred lens-source coverage. Alpha is signed source
    // identity/depth ONLY in this scratch pass, never in normal Bloom/Glow.
    if(c.equipmentVision.z<-.5) {
        vec2 at=vUV;
        vec4 color=indexed(image,palette,at,false,!sprite);
        if(blend>0.0)color=mix(color,indexed(nextImage,palette,at,false,true),blend);
        if(color.a<.45)discard;
        if(sprite&&(vMode&MODE_SCREEN)==0u&&vSun.x==-3.0&&wcfDissolveNoise(vUV)<wcfDissolveThreshold(vSun.y))discard;
        outColor=vec4(0.0); // Dark geometry and sprites still write depth.
#ifdef OPTICAL_GLOW
        float e=0.0;
        if(sprite) {
            if((vMode&(MODE_LENS_SOURCE|MODE_SCREEN|MODE_FUZZ|MODE_SOFT|MODE_WOUND))==MODE_LENS_SOURCE&&eyeGlow(image,at)<=0.0) {
                ivec2 size=textureSize(opticalMask,0);
                e=texelFetch(opticalMask,clamp(ivec2(floor(at)),ivec2(0),size-1),0).r;
            }
        } else if(((material>>1u)&LM_KIND_MASK)==0u&&
                 (vMode&(MODE_SCREEN|MODE_BLOOD|MODE_DEAD_GLOW|MODE_LAMP_OFF|MODE_STAINED_GLASS))==0u) {
            float current=materialBloom<-.5?wallMask(image,opticalMask,optical.x,signalLED,at):0.0;
            float next=optical.w>.5?wallMask(nextImage,nextOpticalMask,optical.y,optical.z,at):0.0;
            e=mix(current,next,clamp(blend,0.0,1.0))*unpackUnorm4x8(vLampTint).a;
        }
        float z=dot(vWorld-c.eye.xyz,c.forward.xyz);
        if(c.materials.x>0.0&&e>.002&&z>0.0&&z<=1100.0)
            outColor=vec4(max(color.rgb,vec3(0.0))*clamp(e,0.0,1.0),z/1024.0+(sprite?2.0:0.0));
#endif
        return;
    }
    float poolBloom=float(material&1u);
    vec3 dp1=dFdx(vWorld),dp2=dFdy(vWorld);
    vec2 duv1=dFdx(vUV),duv2=dFdy(vUV);
    LiquidSurface liquid=noLiquid(vUV);
    if(!sprite&&((material>>1u)&LM_KIND_MASK)!=0u) {
        vec3 n=cross(dp1,dp2);n*=inversesqrt(max(dot(n,n),1e-12));
        if(dot(n,c.eye.xyz-vWorld)<0.0)n=-n;
        // Optical extraction is half-resolution (drawOptical in frame.cpp).
        // Estimate the main-view footprint so both passes select the same
        // procedural wave frequencies at corresponding positions.
        liquid=sampleLiquid((material>>1u)&LM_KIND_MASK,n,dp1*.5,dp2*.5,duv1*.5,duv2*.5);
    }
    vec2 at=liquid.kind!=0u?liquid.uv:vUV;
    vec4 color=indexed(image,palette,at,false,!sprite);
    if(sprite&&(vMode&MODE_SCREEN)==0u&&vSun.x==-3.0){
        if(color.a<.45||wcfDissolveNoise(vUV)<wcfDissolveThreshold(vSun.y))discard;
        outColor=vec4(c.materials.x>0.0?wcfDissolveGlow(vUV,vSun.y):vec3(0.),opticalAlpha(color.a));return;
    }
    if(blend>0.0) color=mix(color,indexed(nextImage,palette,at,false,true),blend);
    if(liquid.kind!=0u)color.rgb*=liquid.tone;
    if(sprite&&(vMode&MODE_MODULE_EMISSION)!=0u&&(vMode&(MODE_SCREEN|MODE_SOFT|MODE_WOUND|MODE_FUZZ))==0u){
        if(color.a<0.45)discard;
        outColor=vec4(c.materials.x>0.0&&c.effects.z==0.0?moduleSpriteRadiance(image,at,vMode,vStatic,color.rgb)*.85:vec3(0.0),opticalAlpha(color.a));
        return;
    }
    if(abyssalSprite(vMode)) {
        if(color.a<0.45)discard;
        outColor=vec4(c.materials.x>0.0&&c.effects.z==0.0?abyssalRadiance(color.rgb,vMode)*.85:vec3(0.0),opticalAlpha(color.a));
        return;
    }
#ifdef OPTICAL_GLOW
    if(sprite) {
        bool screen=(vMode&MODE_SCREEN)!=0u;
        if(screen&&vSun.x==-2.0)color.a*=clamp(vSun.y,0.0,1.0);
        if(color.a<(optical.w>0.0?0.01:0.45))discard;
        if(!screen&&(vMode&MODE_SOFT)!=0u&&(vMode&MODE_WOUND)==0u) {
            vec4 info=sectorInfo[(vMode>>MODE_SECTOR_SHIFT)-1u];
            float room=min(vWorld.z-info.y,info.w>0.0?1e4:info.z-vWorld.z);
            if(saturate(room/12.0)<bayer4(ivec2(floor(gl_FragCoord.xy/max(c.fx2.x*0.5,1.0)))))discard;
        }
        // Keep true geometric depth for soft sprites to avoid halos from
        // projectiles pushed in front of a wall by the main shading pass.
        outColor=vec4(spriteOpticalEmission(color),optical.w>0.0?color.a:0.0);
        return;
    }
    if(color.a<0.45)discard;
    float e=wallMask(image,opticalMask,optical.x,signalLED,at);
    if(blend>0.0)e=mix(e,wallMask(nextImage,nextOpticalMask,optical.y,optical.z,at),blend);
#else
    if(color.a<0.45) discard;
    // Glowing eyes bloom; a spectre's stay hidden.
    float eyes=(vMode&(MODE_GLOWING_EYES|MODE_FUZZ))==MODE_GLOWING_EYES?eyeGlow(image,vUV)*0.6:0.0;
    float e=sprite?((vMode&MODE_PICKUP)!=0u?0.3:eyes):maskAt(image,at,true);
    if(sprite&&c.materials.x>0.0&&c.effects.z==0.0)
        e=max(e,max(weaponEmission(image,vUV,vMode),monsterHandEmission(image,vUV,vMode)));
    if(!sprite&&signalLED>0.0&&e>0.0)e=signalMaskAt(image,at,true,c.fog.w);
    if(!sprite&&blend>0.0)e=mix(e,maskAt(nextImage,at,true),blend);
#endif
    if(!sprite&&(vMode&(MODE_DEAD_GLOW|MODE_LAMP_OFF))!=0u) e=0.0; // A shot-out lamp or screen.
    if(!sprite&&(vMode&MODE_STAINED_GLASS)!=0u) e=0.0; // Stained glass: no bloom, so its shards' glints show.
    if(!sprite) e*=unpackUnorm4x8(vLampTint).a; // A fading sector's lamps (lampGlow).
    if(liquid.kind!=0u)e*=liquid.glow;
    // Distant liquid still shines on the surface. Fade its screen-space
    // halo before blurring so thin strips do not smear over neighboring art.
    float poolHalo=1.0-smoothstep(96.0,300.0,length(vToEye));
    if(!sprite&&poolBloom>0.0)e*=poolHalo;
    // Large luminous faces already have full-bright texels in the world pass.
    // A restrained halo leaves the palette detail visible in the final image.
#ifdef OPTICAL_GLOW
    const bool selective=true;
#else
    bool selective=c.materials.y<1.5;
#endif
    float bloomStrength=sprite||poolBloom>0.0?2.5:0.85;
    if(selective) {
        bloomStrength=sprite?((vMode&MODE_PICKUP)!=0u?0.45:0.75):
            poolBloom>0.0?0.25:clamp(materialBloom,0.0,1.0);
    }
    if(!sprite&&
#ifdef OPTICAL_GLOW
       (vMode&(MODE_DEAD_GLOW|MODE_LAMP_OFF|MODE_STAINED_GLASS))==0u&&
#endif
       (vMode>>MODE_SECTOR_SHIFT)>0u&&(uint(c.flashlightTint.w)&FEATURE_GLOW_EDGES)!=0u) {
        vec3 normal=normalize(cross(dFdx(vWorld),dFdy(vWorld)));
        if(dot(normal,c.eye.xyz-vWorld)<0.0) normal=-normal;
        vec3 paint;float glow;
        if(poolHalo>0.0&&abs(normal.z)<=0.5&&edgeStrip(vWorld,normal,paint,glow)>0.0&&glow*poolHalo>e) {
            color.rgb=paint;e=glow*poolHalo;bloomStrength=selective?0.25:2.5;
        }
    }
    // Preserve the Legacy response and restrained large neutral surfaces.
    // Compact lamps should retain their energy even with a pale/white core.
    float hi=max(color.r,max(color.g,color.b)),lo=min(color.r,min(color.g,color.b));
    float neutral=1.0-saturate((hi-lo)/max(hi,0.001)*2.0);
    float neutralPenalty=0.6;
    if(selective&&!sprite&&poolBloom<=0.0)
        neutralPenalty=mix(0.55,0.15,smoothstep(0.25,0.85,bloomStrength));
    vec3 internalGlow=vec3(0);
    if(liquid.kind!=0u&&c.materials.x>0.0&&c.effects.z==0.0&&
       (vMode&(MODE_DEAD_GLOW|MODE_LAMP_OFF|MODE_STAINED_GLASS))==0u)
        internalGlow=liquid.radiance*unpackUnorm4x8(vLampTint).a*poolHalo*(selective?.55:1.0);
    outColor=vec4(color.rgb*e*bloomStrength*(1.0-neutralPenalty*neutral)+internalGlow,0.0);
}
