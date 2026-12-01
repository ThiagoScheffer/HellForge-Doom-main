#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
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
#ifdef METAL
#define SECTOR_BINDING 2
#else
#define SECTOR_BINDING 5
#endif
layout(std430,set=2,binding=SECTOR_BINDING) readonly buffer Sectors { vec4 sectorInfo[]; };
layout(std140,set=3,binding=0) uniform Blend { float blend; float poolBloom; float signalLED; float materialBloom; };
layout(std140,set=3,binding=1) uniform Camera CAMERA_BLOCK c;
layout(location=0) out vec4 outColor;
#include "indexed.glsl"
#include "world/shore.glsl"
void main() {
    bool sprite=(vMode&MODE_SPRITE)!=0u;
    vec4 color=indexed(image,palette,vUV,false,!sprite);
    if(blend>0.0) color=mix(color,indexed(nextImage,palette,vUV,false,true),blend);
    if(color.a<0.45) discard;
    // Glowing eyes bloom; a spectre's stay hidden.
    float eyes=(vMode&(MODE_GLOWING_EYES|MODE_FUZZ))==MODE_GLOWING_EYES?eyeGlow(image,vUV)*0.6:0.0;
    float e=sprite?((vMode&MODE_PICKUP)!=0u?0.3:eyes):maskAt(image,vUV,true);
    if(sprite&&c.materials.x>0.0&&c.effects.z==0.0)e=max(e,weaponEmission(image,vUV,vMode));
    if(!sprite&&signalLED>0.0&&e>0.0)e=signalMaskAt(image,vUV,true,c.fog.w);
    if(!sprite&&blend>0.0)e=mix(e,maskAt(nextImage,vUV,true),blend);
    if(!sprite&&(vMode&(MODE_DEAD_GLOW|MODE_LAMP_OFF))!=0u) e=0.0; // A shot-out lamp or screen.
    if(!sprite&&(vMode&MODE_STAINED_GLASS)!=0u) e=0.0; // Stained glass: no bloom, so its shards' glints show.
    if(!sprite) e*=unpackUnorm4x8(vLampTint).a; // A fading sector's lamps (lampGlow).
    // Distant liquid still shines on the surface. Fade its screen-space
    // halo before blurring so thin strips do not smear over neighboring art.
    float poolHalo=1.0-smoothstep(96.0,300.0,length(vToEye));
    if(!sprite&&poolBloom>0.0)e*=poolHalo;
    // Large luminous faces already have full-bright texels in the world pass.
    // A restrained halo leaves the palette detail visible in the final image.
    bool selective=c.materials.y<1.5;
    float bloomStrength=sprite||poolBloom>0.0?2.5:0.85;
    if(selective) {
        bloomStrength=sprite?((vMode&MODE_PICKUP)!=0u?0.45:0.75):
            poolBloom>0.0?0.25:clamp(materialBloom,0.0,0.95);
    }
    if(!sprite&&(vMode>>MODE_SECTOR_SHIFT)>0u&&(uint(c.flashlightTint.w)&FEATURE_GLOW_EDGES)!=0u) {
        vec3 normal=normalize(cross(dFdx(vWorld),dFdy(vWorld)));
        if(dot(normal,c.eye.xyz-vWorld)<0.0) normal=-normal;
        vec3 paint;float glow;
        if(poolHalo>0.0&&abs(normal.z)<=0.5&&edgeStrip(vWorld,normal,paint,glow)>0.0&&glow*poolHalo>e) {
            color.rgb=paint;e=glow*poolHalo;bloomStrength=selective?0.25:2.5;
        }
    }
    // White strips glow in every channel at once and wash the view out up
    // close; attenuate the neutral part of each source.
    float hi=max(color.r,max(color.g,color.b)),lo=min(color.r,min(color.g,color.b));
    float neutral=1.0-saturate((hi-lo)/max(hi,0.001)*2.0);
    outColor=vec4(color.rgb*e*bloomStrength*(1.0-0.6*neutral),1);
}
