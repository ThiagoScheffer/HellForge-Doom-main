#version 450
#extension GL_GOOGLE_include_directive : require
// World and sprite shading; OPAQUE enables early depth for full-coverage
// textures. Masked walls (bars, fences) are drawn twice: COVERAGE writes
// depth where they cover, without light, then CUTOUT shades with early depth
// against it, so only the frontmost layer pays for lighting.
#if defined(OPAQUE)||defined(CUTOUT)
layout(early_fragment_tests) in;
#elif !defined(COVERAGE)&&!defined(OVERLAY)
// Sprites write depth only to pull soft ones toward the eye (MODE_SOFT), never
// away: saying so keeps the early depth test, so a sprite behind a wall isn't lit.
layout(depth_less) out float gl_FragDepth;

#endif
#include "common.glsl"
#include "wcf_dissolve.glsl"
#include "abyssal.glsl"
#include "equipment_vision.glsl"
layout(set=2,binding=0) uniform sampler2D image;
layout(set=2,binding=1) uniform sampler2D palette;
layout(set=2,binding=2) uniform sampler2D nextImage;
// RGBA16 cells as UNORM: SDL_gpu cannot sample integer formats.
layout(set=2,binding=3) uniform sampler2D seams;
layout(set=2,binding=4) uniform sampler2D contact;
layout(set=2,binding=5) uniform sampler2D reflection;
layout(set=2,binding=6) uniform sampler3D paletteLUT;
// Baked lighting: walls in an atlas (rgb light at half scale, a sun; bounce in
// the right half), and four map-space layers stacked in rows: floor light,
// ceiling light, floor bounce, ceiling bounce (rgb at half scale).
// Optional layer 1 holds source-neutral glass transmission (direct regions)
// and celestial bounce (bounce regions, RGB at quarter scale).
layout(set=2,binding=7) uniform sampler2DArray wallBake;
layout(set=2,binding=8) uniform sampler2DArray flatLight;
// Caustics: map cells near eligible liquids hold their tint and proximity;
// the pattern (R8, 64x64) comes from the level's main eligible liquid flat.
// Opaque SLIME and BLOOD floors do not seed the caustic map.
layout(set=2,binding=9) uniform sampler2D causticMap;
layout(set=2,binding=10) uniform sampler2D causticPattern;
// Bake-only lights: where static light comes from (see encodeDirection in
// scene3d/bake_lights.cpp), walls at the wall bake's light coordinates, floors then
// ceilings in map space.
layout(set=2,binding=11) uniform sampler2D wallDirection;
layout(set=2,binding=12) uniform sampler2D flatDirection;
// Monitor glass (platform/screen_glass.h): texture alpha below 255 marks
// glass; this holds, per glass texel, its x and y from its screen's top-left
// texel, then the screen's width and height.
layout(set=2,binding=13) uniform sampler2D glassFrame;
// Shorelines (buildShore in scene3d/caustics.cpp): signed distance to the nearest
// liquid edge in r (sampled linearly), that edge's liquid sector and tint.
layout(set=2,binding=14) uniform sampler2D shore;
// Bump relief of walls and flats (withRelief in scene3d/images.cpp): slope along u
// and v in rg (0.5 level), grain in b; level elsewhere. Tiled flats are 16-bit
// with each texel's tile in a (tiles.glsl); 1.0 there means none.
layout(set=2,binding=15) uniform sampler2D relief;
// Storage buffers follow the samplers in SPIR-V but the four uniform blocks in
// SDL_gpu's Metal layout; METAL selects the second numbering.
#ifdef METAL
#define BLOCKER_BINDING 4
#define SECTOR_BINDING 5
#else
#define BLOCKER_BINDING 16
#define SECTOR_BINDING 17
#endif
// Each light's blockers and per-direction slices (buildLightWords in scene3d/lights.cpp).
layout(std430,set=2,binding=BLOCKER_BINDING) readonly buffer Blockers { uvec4 lightWords[]; };
layout(std430,set=2,binding=SECTOR_BINDING) readonly buffer Sectors { vec4 sectorInfo[]; };
layout(std140,set=3,binding=0) uniform Camera CAMERA_BLOCK c;
layout(std140,set=3,binding=1) uniform Lights FLASH_BLOCK;
layout(std140,set=3,binding=2) uniform Fog FOG_BLOCK;
// blend: the crossfade toward the animation's next frame. weaponProbe, for
// the relit weapon only: what it sees ahead, behind, right, left, up and
// down in the view's frame (rgb; weaponProbe in scene3d/weapon.cpp).
// frameMean, cycleMean: a liquid flat's average color at this crossfade and
// over its whole animation; cycleMean.a is the contrast it keeps far away,
// 0 for everything that is not a liquid (surfaceBinding in scene3d/scene.cpp).
// frameMean.a packs material (bits 0-3), worn plates (bit 4) and Living
// Surface profile (bits 5-8), wall-eye map (bit 9) and procedural liquid
// material (bits 10-11), and immersive liquid kind (bits 12-15),
// assigned by surfaceBinding.
// World wall eyes use weaponProbe[0].xyz for the gameplay eye position.
// Profiled nonliquids store patch bounds in frameMean.rgb and cycleMean.r,
// and the artwork variant in cycleMean.g.
// Material 1 remains ice floors (iceFlat): deep grooves, glassy shine.
layout(std140,set=3,binding=3) uniform Blend { float blend; layout(offset=8) float signalLED; vec4 weaponProbe[6]; vec4 frameMean; vec4 cycleMean; };
layout(location=0) out vec4 outColor;
#define BLOCKERS
#include "indexed.glsl"
#include "lighting.glsl"

// The parts of the shading main() runs, by topic.
#include "world/tiles.glsl"
#include "world/surface.glsl"
#include "living_surfaces.h"
#include "world/liquid_material.glsl"
#include "world/living_surfaces.glsl"
#include "world/liquid_bubbles.glsl"
#include "world/glass.glsl"
#include "world/bake.glsl"
#include "world/sector_light.glsl"
#include "world/caustics.glsl"
#include "world/shore.glsl"
#include "world/wear.glsl"
#include "world/weapon.glsl"
#include "world/mirror.glsl"
// The classic flashlight's light, gathered apart from pulse (classicBeam).
vec3 beamLight=vec3(0);
// What dynamic lights add to walls and flats on top of the static light, for
// the saturation lift and highlight rolloff.
vec3 addedLight=vec3(0);
// What the baked lamps and their bounce add to walls and flats, for the
// saturation lift alone.
vec3 lampLight=vec3(0);
// A worn plate's grime at this texel (plateGrime), -1 on everything else.
float plateWear=-1.0;
#include "world/sprite_light.glsl"
#include "world/surface_light.glsl"
void main() {
    bool sprite=(vMode&MODE_SPRITE)!=0u;
    bool wound=sprite&&(vMode&MODE_WOUND)!=0u;
    vec3 dp1=dFdx(vWorld),dp2=dFdy(vWorld);vec2 duv1=dFdx(vUV),duv2=dFdy(vUV);
    float footprint=max(length(duv1),length(duv2));
    // Mip level from the shorter axis, allowing 2:1 stretch along the longer
    // one so floors at grazing angles stay sharper.
    vec2 texelPixel=abs(duv1)+abs(duv2);
    float lod=log2(max(min(length(duv1),length(duv2)),footprint*0.5));
    // Large liquid vistas retain their nearby animation, while distant
    // subpixel waves use the existing palette mips instead of sparkling.
    if(calmWaterSurface()) {
        float calm=smoothstep(192.0,1024.0,length(vWorld-c.eye.xyz));
        lod=max(lod,calm*2.0);texelPixel=max(texelPixel,vec2(1.0+calm*3.0));
    }
    // Map surfaces are planar, so screen derivatives give the exact face
    // normal; orient it toward the eye because either side may be drawn.
    vec3 normal=normalize(cross(dp1,dp2));
    // Crater facets can lie exactly at a floor/wall lighting threshold.
    // Screen derivatives vary by a few ulps per pixel and made those faces
    // alternate lighting paths. Use one normal for the entire triangle.
    if(!sprite&&(vMode&MODE_FACET_NORMAL)!=0u)
        normal=normalize(vec3(float(vStatic&1023u),float((vStatic>>10u)&1023u),float((vStatic>>20u)&1023u))/511.5-1.0);
    if(dot(normal,c.eye.xyz-vWorld)<0.0) normal=-normal;
    // MODE_BLOOD: blood decals. vTint carries wetness (shine), how far the
    // color has darkened while drying, and the rain on it (blood.cpp
    // rainWash): its pale step (0-4) times two plus how much is washed away.
    bool blood=(vMode&MODE_BLOOD)!=0u;
    // Wet floor masks share blood's mapped floor lighting and have their own blend payload.
    bool wetPrint=blood&&vTint.g<0.0;
    uint surfaceMeta=uint(frameMean.a);
    bool wallEyeMap=(surfaceMeta&LS_WALL_EYE_MAP)!=0u;
    uint bakeFlags=uint(c.flashlightTint.w);
    // FEATURE_GLOSSY_SCREENS: monitor glass in computer textures. Its curved CRT dome
    // shapes light highlights and an edge sheen, and like a weak lens it
    // enlarges the picture's middle slightly (edges still meet the rim).
    bool glassy=!sprite&&!blood&&(bakeFlags&FEATURE_GLOSSY_SCREENS)!=0u&&c.effects.z==0.0&&isGlass(vUV);
    vec3 screenNormal=normal;vec2 screen=vec2(0),uv=vUV;
    bool dead=!sprite&&(vMode&MODE_DEAD_GLOW)!=0u;
    bool unpowered=!sprite&&(vMode&MODE_LAMP_OFF)!=0u;
    float crack=0.0;
    if(glassy) {
        vec2 origin,extent;screen=glassScreen(vUV,origin,extent);
        vec3 tangent,bitangent;textureFrame(normal,dp1,dp2,duv1,duv2,tangent,bitangent);
        if(dead&&(vMode&MODE_LAMP_OFF)==0u) {
            // MODE_DEAD_GLOW: a shot-out screen's glass lies broken, no
            // longer a lens: cracked into shards that each lean their own
            // way and so catch light apart. One its blinking sector only
            // switched off (MODE_LAMP_OFF) goes dark behind whole glass.
            uint shard,seed=vStatic*0x9e3779b9u^(vMode>>MODE_SECTOR_SHIFT);
            crack=glassCracks(vUV,origin,extent,seed,shard);
            uint h=tileHash(ivec2(int(shard),1),seed);
            vec2 lean=(vec2(float(h&255u),float((h>>8)&255u))/127.5-1.0)*0.2;
            screenNormal=normalize(normal+lean.x*tangent+lean.y*bitangent);
        } else {
            screenNormal=glassDome(screen,extent,normal,tangent,bitangent);
            vec2 lensed=screen*(0.88+0.12*screen*screen);
            uv=clamp(origin+(lensed*0.5+0.5)*extent,origin+0.5,origin+extent-0.5);
        }
    }
    // MODE_STAINED_GLASS: leaded stained glass, shaded like a shot-out
    // screen's broken glass. Its colored panes (the glow mask) are the
    // shards; each leans its own way (the leaded relief, withLeadedRelief)
    // and so takes its own highlights and sheen; the lead stays a matte wall.
    if(!sprite&&!glassy&&(vMode&MODE_STAINED_GLASS)!=0u&&(bakeFlags&FEATURE_GLOSSY_SCREENS)!=0u&&c.effects.z==0.0&&
       maskAt(image,vUV,false)>0.0) {
        vec3 tangent,bitangent;textureFrame(normal,dp1,dp2,duv1,duv2,tangent,bitangent);
        vec2 lean=(texelFetch(relief,wrapTexel(ivec2(floor(vUV)),textureSize(relief,0)),0).rg*255.0-128.0)/127.0;
        screenNormal=normalize(normal+lean.x*tangent+lean.y*bitangent);
        glassy=true;
    }
    // FEATURE_LIVE_READOUTS: LED readouts change their cells (readoutCell);
    // a shot-out panel's stay dark and still.
    if(!sprite&&!blood&&!glassy&&!dead&&(bakeFlags&FEATURE_LIVE_READOUTS)!=0u&&c.effects.z==0.0&&
       (surfaceMeta&LM_DETAIL_MAP)==0u&&
       (!wallEyeMap||any(notEqual(textureSize(glassFrame,0),textureSize(image,0)))))
        uv=readoutCell(uv,vStatic);
    LiquidSurface liquid=sampleLiquid((surfaceMeta>>LM_KIND_SHIFT)&LM_KIND_MASK,normal,dp1,dp2,duv1,duv2);
    if(liquid.kind!=0u) {
        if((surfaceMeta&LM_DETAIL_MAP)!=0u)
            liquidMicroDetail(liquid,glassFrame,max(length(dp1.xy),length(dp2.xy)),uint(c.map.w));
        uv=liquid.uv;
    }
    vec4 color;
    if(sprite) color=indexed(image,palette,uv,(vMode&MODE_VOXEL)==0u&&c.effects.w==1.0,false);
    else if((vMode&MODE_ROCK)!=0u) {
        // Shared world coordinates and interpolated field-gradient weights:
        // adjacent triangles sample the same stone rather than separate UV islands.
        vec3 weights=max(vTint,vec3(.001));weights*=weights;
        weights/=weights.x+weights.y+weights.z;
        vec3 px=abs(dp1)+abs(dp2);
        vec3 p=vWorld*.75;
        color=surfaceTexture(image,p.yz,px.yz*.75,lod)*weights.x
             +surfaceTexture(image,p.xz,px.xz*.75,lod)*weights.y
             +surfaceTexture(image,p.xy,px.xy*.75,lod)*weights.z;
    }
    else color=surfaceTexture(image,uv,texelPixel,lod);
    if(!sprite&&(vMode&MODE_ROCK)!=0u)color.rgb*=unpackUnorm4x8(vLampTint).rgb;
    // Animated flats and walls crossfade toward their next frame.
    if(blend>0.0) color=mix(color,surfaceTexture(nextImage,uv,texelPixel,lod),blend);
    if(liquid.kind!=0u) {
        vec3 under=color.rgb;
        if(liquid.depthMix>0.001&&dot(liquid.deepUV-liquid.uv,liquid.deepUV-liquid.uv)>0.0009) {
            under=surfaceTexture(image,liquid.deepUV,texelPixel,lod).rgb;
            if(blend>0.0)under=mix(under,surfaceTexture(nextImage,liquid.deepUV,texelPixel,lod).rgb,blend);
        }
        color.rgb=liquidPaint(liquid,color.rgb,under,(bakeFlags&FEATURE_CAUSTICS)!=0u);
        color.rgb*=liquid.tone;
    }
    // Big pools: with distance the liquid's artwork fades into detail on a
    // steady average color, its contrast kept down to cycleMean.a, so far
    // water reads as one body instead of a tiled floor and no longer pulses
    // as the frames change. Grazing views fade it sooner. poolTone varies
    // the whole body a little across calm and rough stretches.
    if(calmWaterSurface()&&c.effects.z==0.0) {
        float facing=abs(normalize(c.eye.xyz-vWorld).z);
        float reach=vDistance*mix(2.5,1.0,saturate(facing*2.5));
        float detail=mix(1.0,cycleMean.a,smoothstep(192.0,1024.0,reach));
        color.rgb=max(cycleMean.rgb+(color.rgb-frameMean.rgb)*detail,vec3(0))*poolTone(vWorld.xy);
    }
    // Screen overlays do not use the sun atlas. sunU=-2 marks an explicit
    // overlay opacity in sunV, including soft PNG edges and fading flashes.
    bool overlayOpacity=sprite&&(vMode&MODE_SCREEN)!=0u&&vSun.x==-2.0;
    if(wetPrint) {
        ivec2 pixel=clamp(ivec2(floor(vUV)),ivec2(0),textureSize(image,0)-1);
        color.a=texelFetch(image,pixel,0).g*clamp(-vTint.g,0.0,1.0);
    }
    if(color.a<((overlayOpacity||wetPrint)?0.001:0.45)) discard;
    if(sprite&&(vMode&MODE_SCREEN)==0u&&vSun.x==-3.0){
        if(wcfDissolveNoise(vUV)<wcfDissolveThreshold(vSun.y))discard;
        color.rgb=mix(color.rgb,wcfDissolveGlow(vUV,vSun.y),smoothstep(0.,.28,vSun.y));
        outColor=color;return;
    }
    vec3 abyssalEmission=vec3(0.0);
    if(abyssalSprite(vMode)) {
        abyssalEmission=abyssalRadiance(color.rgb,vMode);
        color.rgb=abyssalPaint(color.rgb,vMode);
    }
    // Blood the rain washes away goes texel by texel.
    float bloodStep=blood?floor(vTint.b*0.5+0.001):0.0,bloodPale=bloodStep*0.25,bloodWash=blood?max(vTint.b-bloodStep*2.0,0.0):0.0;
    if(bloodWash>0.0&&float(tileHash(ivec2(floor(vUV)),0x2f6b9d1eu)&255u)/255.0<bloodWash) discard;
#ifdef COVERAGE
    // Depth comes from the rasterizer, per sample like the shading pass.
    outColor=color;return;
#endif
    // Wounds keep the sprite's coverage and silhouette normals, but their
    // blood has its own palette color even over dark clothing. A thin outer
    // stain blends into the artwork; the torn rim replaces it.
    if(wound) {
        uint index=(vMode>>MODE_WOUND_PALETTE_SHIFT)&255u;
        vec3 paint=texelFetch(palette,ivec2(int(index),0),0).rgb;
        color.rgb=(vMode&MODE_WOUND_STAIN)!=0u?mix(color.rgb,paint,0.7):paint;
    }
    // Rained on, blood pales: its red fades toward a dull grey of its own
    // brightness, never lighter (lighter reds would read pink).
    if(wetPrint) color.rgb=vec3(0);
    else if(blood) color.rgb=mix(color.rgb,vec3(dot(color.rgb,vec3(0.299,0.587,0.114)))*vec3(1.0,0.92,0.86),bloodPale*0.6)*vTint.g;
    // The thick rim of the glass shades the picture's edges, in light steps.
    if(glassy) color.rgb*=round((1.0-0.5*smoothstep(0.7,1.0,max(abs(screen.x),abs(screen.y))))*16.0)/16.0;
    // A dead screen shows nothing but the dark tube behind the glass, and its
    // cracks catching the light.
    if(glassy&&(dead||unpowered)) color.rgb=mix(color.rgb*0.08,vec3(0.45),crack);
    // Map surfaces carry sector+1 in mode bits 12+; 0 means no sector.
    bool mapped=(vMode>>MODE_SECTOR_SHIFT)>0u&&!sprite&&c.effects.z==0.0;
    LivingShading living=LivingShading(vec2(0),0.0,0.0,0.0,1.0);
    uint mapFlags=uint(c.map.w);
    vec3 wallEyeLight=vec3(0);
    if(mapped&&!blood&&!glassy&&(vMode&MODE_ROCK)==0u&&color.a>=0.98&&(mapFlags&LS_ENABLED)!=0u) {
        if(liquid.kind==0u)living=livingSurface((surfaceMeta>>5u)&LS_PROFILE_MASK,mapFlags,uv,texelPixel,lod,footprint,normal,dp1,dp2,duv1,duv2,color.rgb);
        if(wallEyeMap&&weaponProbe[0].w>0.0&&!isGlass(vUV))
            wallEyeLight=wallEyeShading(mapFlags,footprint,dp1,dp2,duv1,duv2,color.rgb);

        uint liquidKind=(surfaceMeta>>LS_LIQUID_SHIFT)&LS_LIQUID_MASK;
        if(liquidKind!=LS_LIQUID_NONE&&normal.z>0.5&&
           (vMode&(MODE_LIQUID|MODE_SCREEN|MODE_EXCAVATED_FLAT))==MODE_LIQUID) {
            float planeFootprint=max(length(dp1.xy),length(dp2.xy));
            living=liquidBubbleSurface(liquidKind,mapFlags,vWorld.xy,
                length(vWorld-c.eye.xyz),planeFootprint,c.fog.w,color.rgb);
            if(any(notEqual(living.slope,vec2(0)))) {
                vec3 tangent,bitangent;
                textureFrame(normal,dp1,dp2,duv1,duv2,tangent,bitangent);
                vec3 gradient=vec3(living.slope,0.0);
                living.slope=vec2(dot(gradient,tangent),dot(gradient,bitangent));
            }
        }
    }
    uint sector=(vMode>>MODE_SECTOR_SHIFT)-1u;
    // Excavation changes the slope, not the source lightmap. Steep crater
    // sides must not switch to a wall atlas or wall-floor contact shadow.
    vec3 bakeNormal=!sprite&&(vMode&MODE_EXCAVATED_FLAT)!=0u?vec3(0,0,normal.z<0.0?-1.0:1.0):normal;
    SectorLit lit=sectorLighting(bakeNormal,mapped,sector,bakeFlags);
    lit.solarBounce*=floor(c.bake.w/8.0)*0.01;
    float light=lit.light;
    // Weather and wear (world/wear.glsl): streaks and wet ground.
    Wear wear=Wear(0.0,0.0,false,0.0,0.0,0.0,0.0);
    bool standingWater=normal.z>0.90&&!wetPrint&&
        (vMode&(MODE_LIQUID|MODE_MIRROR_FLOOR|MODE_EXCAVATED_FLAT|MODE_SCREEN|MODE_ROCK))==0u;
    if(mapped&&!blood&&!glassy&&(liquid.kind==0u||liquid.kind==LM_MUD)&&cycleMean.a==0.0) wear=surfaceWear(vWorld,normal,sector,bakeFlags,standingWater);
    float waterFinish=(bakeFlags&FEATURE_SURFACE_DETAIL)!=0u?wear.puddle:0.0;
    float rainFinish=0.0;
    if(c.atmosphericLight.z>0.0&&mapped&&!sprite&&!blood&&!glassy&&(liquid.kind==0u||liquid.kind==LM_MUD)&&cycleMean.a==0.0&&
       (bakeFlags&FEATURE_SURFACE_DETAIL)!=0u&&
       (vMode&(MODE_LIQUID|MODE_MIRROR_FLOOR|MODE_SCREEN|MODE_ROCK))==0u) {
        rainFinish=saturate(wear.wet)*(1.0-saturate(waterFinish));
        // The full emissive color is resolved later; reject the live mask
        // here so the wet lobe does not polish luminous artwork itself.
        if(rainFinish>0.0&&c.materials.x>0.0&&!dead&&!unpowered) {
            vec2 at=c.effects.x==2.0?sharpen(uv,texelPixel+c.texFilter.x):uv;
            float liveMask=maskAt(image,at,c.effects.x>0.0);
            if(blend>0.0)liveMask=mix(liveMask,maskAt(nextImage,at,c.effects.x>0.0),blend);
            rainFinish*=1.0-saturate(liveMask);
        }
    }
    // Worn plates are marked in bit 4.
    if(mapped&&!blood&&!glassy&&(surfaceMeta&16u)!=0u) {
        wear.grime=plateGrime(vUV,vWorld,normal,sector,vStatic);plateWear=wear.grime;
    }
    // Grounding: things resting on the floor darken over their lowest 24
    // units in colormap-like 1/16 steps; vSun holds strength and height.
    float grounding=1.0;
    if(sprite&&(vMode&MODE_GROUNDED)!=0u&&c.effects.z==0.0)
        grounding=round(mix(1.0,mix(0.72,1.0,smoothstep(0.0,24.0,vSun.y)),vSun.x)*16.0)/16.0;
    light*=grounding;
    // MODE_SCREEN|MODE_RELIT: the relit weapon (weapon.glsl).
    bool weapon=sprite&&(vMode&(MODE_SCREEN|MODE_RELIT))==(MODE_SCREEN|MODE_RELIT)&&c.effects.z==0.0;
    Weapon relit=Weapon(vec3(0),vec3(0),vec3(0),0.0);
    if(weapon) relit=weaponSurface(light);
    // Preserve the sprite's painted shading with one RGB increment for the
    // whole billboard; world surfaces evaluate colored lighting per pixel.
    // A sector's light level stands for the lamps the mapper lit it with, so
    // where static light falls, that light takes the lamps' color by their
    // share: grey under a red lamp turns red, white lamps change nothing, and
    // the tint fades out with the lamps' reach across sector edges. Bounce
    // light counts too (c.bake.w weights it), so corners the lamps reach only
    // by bounce take their color, not the flat level's grey. Sprites and the
    // weapon bring theirs from the CPU (lampTint in baked_lighting.h).
    vec3 lampTint=!sprite&&(vMode&MODE_ROCK)!=0u?vec3(1):unpackUnorm4x8(vLampTint).rgb;
    if(mapped&&c.bake.x>0.0&&c.effects.z==0.0) {
        vec3 colored=lit.baked.rgb+(lit.bounce+lit.solarBounce)*c.bake.y*mod(c.bake.w,8.0);float peak=max(colored.r,max(colored.g,colored.b));
        if(peak>0.0) lampTint=mix(vec3(1),colored/peak,peak/(peak+lit.shown)*bakeOverloadScale(colored));
    }
    vec3 illumination=vec3(light)*lampTint*mix(vec3(1),c.sun.rgb,lit.sunShare)*mix(vec3(1),c.fx.yzw,lit.skyShare),specular=vec3(0);
    // Direct sunlight is a separate global directional source. The bake
    // supplies visibility; the geometric normal supplies the Lambert cosine.
    // Keep the initial energy conservative so the existing sector-light
    // baseline remains legible while outdoor surfaces gain directional depth.
    vec3 directSun=vec3(0);
    if(mapped&&c.sun.w>0.0&&lit.baked.a>0.0) {
        vec3 sunDirection=sunDirectionFromAngles(c.fx2.z,c.outdoor.w);
        float visibility=clamp(lit.baked.a,0.0,1.0);
        float facing=max(dot(normal,sunDirection),0.0);
        directSun=c.sun.rgb*(c.sun.w*globalSunDirectScale*visibility*facing*lit.sunTransmission);
    }
    // Colored transmission is independent of lamp flicker/dimming. Apply the
    // active celestial RGB/energy once, then the same projected cloud field.
    // This is direct transmitted light, not an artificial emitter.
    if(mapped&&c.bake.x>0.0&&c.sun.w>0.0&&any(greaterThan(lit.solarGlass,vec3(0)))) {
        vec3 transmitted=lit.solarGlass*c.sun.rgb*(c.sun.w*lit.sunTransmission);
        directSun+=transmitted*bakeKept(transmitted,bakeHeadroom(lit.shown))*lit.occlusion;
    }
    // Reflected celestial light is not a local lamp: keep it outside the
    // lamp overload budget, just like the direct global source.
    if(mapped)directSun+=(lit.solarBounce*c.bake.y+c.fx.yzw*lit.skyFill)*lit.occlusion;
    // The weather pulse is signed so this opt-in stays independent of sky flashes.
    bool worldHaze=c.haze.w>0.0&&c.effects.z==0.0&&(vMode&MODE_SCREEN)==0u;
    bool stormSurface=c.weather.w>0.0&&c.effects.z==0.0&&(vMode&MODE_SCREEN)==0u;
    const uint noSector=65535u;
    uint hazeSector=mapped?sector:noSector;
    if((worldHaze||stormSurface)&&sprite) {
        ivec2 cell=ivec2(floor((vWorld.xy-c.map.xy)*c.map.z));
        if(all(greaterThanEqual(cell,ivec2(0)))&&all(lessThan(cell,textureSize(seams,0))))
            hazeSector=uint(round(texelFetch(seams,cell,0).r*65535.0));
    }
    vec3 pickupTint=vec3(1);
    if(c.effects.z==0.0) {
        // Sprites carry their baked light (and, without detail, their
        // dynamic light) in the tint.
        vec3 pulse=sprite?vTint*grounding:vec3(0);
        if(sprite&&(vMode&(MODE_SCREEN|MODE_RELIT))==MODE_RELIT) billboardLight(color,pulse,specular);
        if(weapon) weaponLight(relit,light,pulse,specular);
        if(!sprite) surfaceLight(lit,mapped,normal,screenNormal,glassy,blood,color,dp1,dp2,duv1,duv2,living,liquid,waterFinish,rainFinish,pulse,specular,pickupTint);
        if(stormSurface&&hazeSector!=noSector&&sectorInfo[hazeSector].w>0.0) {
            float exposure=clamp(1.0-outdoorShape(hazeSector).x,0.0,1.0);
            vec3 direction=normalize(vec3(cos(c.style.y),sin(c.style.y),.80));
            float facing=sprite?.65:max(dot(normal,direction),0.0);
            bool profileInferno=c.style.w<=-1.0&&c.style.w>-3.0;
            bool profileDeimos=c.style.w<=-3.0&&c.style.w>-5.0;
            bool profileBloodHell=c.style.w<=-9.0&&c.style.w>-11.0;
            bool lightningOnlyInferno=c.style.w<=-13.0&&c.style.w>-14.0;
            bool lightningOnlyDeimos=c.style.w<=-15.0&&c.style.w>-16.0;
            bool lightningOnlyBloodHell=c.style.w<=-17.0&&c.style.w>-18.0;
            bool crimsonLightning=(profileInferno&&c.style.w>-2.0)||
                (profileBloodHell&&c.style.w>-10.0)||lightningOnlyInferno||lightningOnlyBloodHell;
            bool coldLightning=(profileDeimos&&c.style.w>-4.0)||lightningOnlyDeimos;
            vec3 stormTint=crimsonLightning?
                ((profileBloodHell||lightningOnlyBloodHell)?vec3(1.0,.16,.28):vec3(1.0,.40,.15)):
                coldLightning?vec3(.52,.85,1.0):vec3(.72,.85,1.0);
            pulse+=stormTint*(c.weather.w*exposure*(.22+.48*facing));
        }
        illumination*=pickupTint;
        illumination=clamp(illumination+directSun+pulse+c.flashlightTint.rgb,vec3(0),vec3(2.2));
        // Like extralight, the classic beam brightens toward a little past
        // the palette's own colors and never beyond that.
        vec3 beam=beamLight*max(BEAM_CEILING-illumination,vec3(0));
        illumination+=beam;addedLight+=beam;
        if(glassy) {
            // Where the pane curves away from the eye it catches the room's
            // light as a thin sheen, in brightness only, in 1/16 steps.
            float edge=pow(1.0-saturate(dot(screenNormal,normalize(c.eye.xyz-vWorld))),3.0);
            specular+=vec3(round(edge*saturate(dot(illumination,vec3(0.299,0.587,0.114)))*0.45*16.0)/16.0);
        }
    }
    // FEATURE_GLOW_EDGES: walls at a glowing liquid's edge take its painted
    // strip (edgeStrip in world/shore.glsl), glowing where the strip does.
    float edgeGlow=0.0;
    if(mapped&&(bakeFlags&FEATURE_GLOW_EDGES)!=0u&&abs(normal.z)<=0.5) {
        vec3 paint;float amount=edgeStrip(vWorld,normal,paint,edgeGlow);
        color.rgb=mix(color.rgb,paint,amount);
    }
    float emission=edgeGlow;
    if(sprite&&c.materials.x>0.0&&c.effects.z==0.0) {
        float paintedGlow=max(weaponEmission(image,uv,vMode),monsterHandEmission(image,uv,vMode));
        emission=max(emission,paintedGlow);
        illumination=max(illumination,vec3(paintedGlow));
    }
    // MODE_GLOWING_EYES: a monster's painted eyes shine a little past full
    // brightness whatever light falls on it.
    if(sprite&&!wound&&(vMode&MODE_GLOWING_EYES)!=0u&&c.effects.z==0.0) {
        float eyes=eyeGlow(image,uv);
        emission=max(emission,eyes);
        illumination=max(illumination,vec3(eyes*1.2));
    }
    if(!sprite&&c.materials.x>0.0&&c.effects.z==0.0) {
        // The blue channel carries a mask, independent of palette/coverage.
        vec2 at=c.effects.x==2.0?sharpen(uv,texelPixel+c.texFilter.x):uv;
        emission=maskAt(image,at,c.effects.x>0.0);
        if(signalLED>0.0&&emission>0.0)emission=signalMaskAt(image,at,c.effects.x>0.0,c.fog.w);
        if(blend>0.0) emission=mix(emission,maskAt(nextImage,at,c.effects.x>0.0),blend);
        // MODE_DEAD_GLOW: a shot-out lamp or screen. What glowed is a dead,
        // dark tube or screen; the housing around it keeps its shading.
        if(dead||unpowered) {
            if(!glassy) color.rgb=mix(color.rgb,vec3(dot(color.rgb,vec3(0.299,0.587,0.114))*0.15),emission);
            emission=0.0;
        }
        emission*=unpackUnorm4x8(vLampTint).a*living.glowTransmission;
        if(liquid.kind!=0u)emission*=liquid.glow;
        emission=max(emission,edgeGlow);
        illumination=max(illumination,vec3(emission));
    }
    // FEATURE_DAMP_SHORES: damp walls and banks above liquids (shoreWet), darker and
    // a little stained by the liquid; glowing texels stay dry.
    if(mapped&&(bakeFlags&FEATURE_DAMP_SHORES)!=0u&&normal.z>-0.5) {
        vec3 stain;
        float damp=shoreWet(vWorld,normal,sector,dot(color.rgb,vec3(0.299,0.587,0.114)),stain)*(1.0-emission);
        if(damp>0.0) color.rgb*=mix(vec3(1),vec3(0.55)*mix(vec3(1),stain,0.25),damp);
    }
    color.rgb=applyWear(color.rgb,wear,emission);
    if(waterFinish>0.015) {
        vec3 view=normalize(c.eye.xyz-vWorld);
        float grazing=pow(1.0-clamp(dot(normal,view),0.0,1.0),3.0);
        vec3 skySheen=(mapped&&c.effects.z==0.0&&!blood&&!glassy&&
            (vMode&(MODE_MIRROR_FLOOR|MODE_ROCK))==0u)?c.fx.yzw*(lit.skyFill*lit.occlusion):vec3(0);
        vec3 localLight=clamp(illumination-skySheen,vec3(0),vec3(1));
        specular+=localLight*vec3(0.88,0.96,1.0)*waterFinish*grazing*0.075*(1.0-clamp(emission,0.0,1.0));
    }
    // Quantize illumination rather than albedo: the artwork keeps its colors.
    // Use shared luminance steps to avoid colored bands around moving lights.
    if(c.style.x>0.0&&c.effects.z==0.0&&(vMode&MODE_SOFT)==0u) {
        float luma=dot(illumination,vec3(0.299,0.587,0.114));
        float stepped=floor(luma*12.0+0.5)/12.0;
        illumination*=mix(luma,stepped,0.72)/max(luma,0.001);
        specular*=0.65;
    }
    vec3 albedo=color.rgb;
    color.rgb=color.rgb*illumination;
    // Light also spills toward its own color by how saturated the texel is,
    // as the palette's ramps brighten toward white: by multiplying alone pure
    // dark blue carpet, a few percent luminance, swallowed it. Map surfaces
    // only: sprites keep their painted color and the shading of their
    // silhouette normals (billboardLight).
    float chroma=max(albedo.r,max(albedo.g,albedo.b))-dot(albedo,vec3(0.299,0.587,0.114));
    // The baked lamps and their bounce spill too, so lamp pools show on
    // saturated surfaces as on the grey floors beside them; a warm lamp
    // otherwise leaves blue carpet only its weakened blue. Only into the
    // channels the texel lacks: light it already reflects (a blue lamp on
    // blue carpet) the multiply has counted.
    vec3 lacking=1.0-albedo/max(max(albedo.r,max(albedo.g,albedo.b)),0.001);
    // Blood keeps its own pure red: spilled light would pale it to pink.
    vec3 lampSpill=c.effects.z==0.0&&!sprite&&!blood?lampLight*lacking*chroma*0.6*(1.0-emission):vec3(0);
    color.rgb+=lampSpill;
    if(c.effects.z==0.0&&!sprite&&any(greaterThan(addedLight,vec3(0)))) {
        // Dynamic light: the flashlight, shots, fireballs.
        if(!blood) color.rgb+=addedLight*chroma*0.6*(1.0-emission);
        // What it adds rolls off on bright texels, as an eye or camera keeps
        // a hotspot from blowing out: a bright wall in the beam no longer
        // jumps far ahead of the dark floor beside it. Dark texels and the
        // light without it keep their values.
        vec3 unlit=albedo*max(illumination-addedLight,vec3(emission))+lampSpill;
        float lit=dot(color.rgb,vec3(0.299,0.587,0.114)),base=dot(unlit,vec3(0.299,0.587,0.114));
        const float knee=0.45;
        if(lit>knee&&lit>base+0.001) {
            float rolled=max(knee+(1.0-knee)*(1.0-exp(-(lit-knee)/(1.0-knee))),base);
            color.rgb=unlit+(color.rgb-unlit)*((rolled-base)/(lit-base));
        }
    }
    if(any(greaterThan(wallEyeLight,vec3(0))))color.rgb=max(color.rgb,wallEyeLight);
    color.rgb+=specular;
    if(c.materials.x>0.0&&c.effects.z==0.0){
        color.rgb=max(color.rgb,abyssalEmission*.90);
        color.rgb=max(color.rgb,moduleSpriteRadiance(image,uv,vMode,vStatic,albedo)*1.12);
    }
    // The dark overlay receives the same atmospheric veil as its floor.
    if(wetPrint) color.rgb=clamp(specular,vec3(0),vec3(0.22));
    if(mapped&&(bakeFlags&FEATURE_CAUSTICS)!=0u&&(abs(normal.z)<=0.5||(normal.z<-0.5&&(bakeFlags&FEATURE_CEILING_CAUSTICS)!=0u))) color.rgb+=caustics(vWorld,normal,sector,false);
    // FEATURE_CAUSTICS_SPRITES: things in the world (not the weapon or effect sprites)
    // near liquids catch the caustics too, in their own colors so the painted
    // shading survives; the scale matches the walls' additive light.
    if(sprite&&(bakeFlags&(FEATURE_CAUSTICS|FEATURE_CAUSTICS_SPRITES))==(FEATURE_CAUSTICS|FEATURE_CAUSTICS_SPRITES)&&(vMode&(MODE_SCREEN|MODE_SOFT))==0u&&c.effects.z==0.0)
        color.rgb+=albedo*(1.0-emission)*caustics(vWorld,normal,0u,true)*2.5;
    if(!sprite&&(vMode&MODE_MIRROR_FLOOR)!=0u&&c.water.z>0.0&&c.effects.z==0.0) liquidMirror(color,albedo,liquid,normal);
    // Internal heat/chemical light is independent of surface illumination.
    if(liquid.kind!=0u&&c.materials.x>0.0&&c.effects.z==0.0&&!dead&&!unpowered)
        color.rgb+=liquid.radiance*unpackUnorm4x8(vLampTint).a*living.glowTransmission;
    // Sprite mode bits can carry a wound palette index. Look up the world
    // sector independently so decorations, wound overlays and voxels share
    // the same outdoor haze as nearby geometry.
    // These ranges describe active atmosphere profiles only. Lightning-only
    // codes live below -13 and must not enable Deimos frost or episode haze.
    bool bloodHell=c.style.w<=-9.0&&c.style.w>-11.0;
    bool city=c.style.w<=-7.0&&c.style.w>-9.0;
    bool starport=c.style.w<=-5.0&&c.style.w>-7.0;
    bool deimos=c.style.w<=-3.0&&c.style.w>-5.0;
    bool inferno=c.style.w<=-1.0&&c.style.w>-3.0;
    bool frostedFuzz=false;
    if(worldHaze&&hazeSector!=noSector&&sectorInfo[hazeSector].w>0.0) {
        float open=clamp(1.0-outdoorShape(hazeSector).x,0.0,1.0);
        // One exposure multiplication, at the end of the shader. The old
        // c.haze.rgb*c.fx.x here applied eye adaptation twice to the veil.
        vec3 hazeColor=c.haze.rgb;
        bool volcanic=inferno||bloodHell;
        if(volcanic&&c.sun.w>0.0&&open>0.0) {
            vec3 delta=vWorld-c.eye.xyz;
            vec3 ray=delta*inversesqrt(max(dot(delta,delta),1e-8));
            vec3 source=sunDirectionFromAngles(c.fx2.z,c.outdoor.w);
            hazeColor+=c.sun.rgb*eclipseForwardScatter(dot(ray,source),c.sun.w,c.eclipseLight);
        }
        if(bloodHell) {
            // E3: cold crimson fog starts in the same space as blood drips.
            float strength=clamp(c.haze.w,0.0,1.0);
            float veil=strength*(1.0-exp(-max(vDistance-38.0,0.0)/255.0));
            color.rgb=mix(color.rgb,hazeColor,clamp(open*veil,0.0,1.0));
        } else if(city) {
            // E2: layered pollution; middle distance fades to smoky charcoal.
            float strength=clamp(c.haze.w,0.0,1.0);
            float veil=strength*(1.0-exp(-max(vDistance-70.0,0.0)/360.0));
            color.rgb=mix(color.rgb,hazeColor,clamp(open*veil,0.0,1.0));
        } else if(starport) {
            // E1: Starport dusk dust begins closer than the general horizon
            // haze, but remains masked to actually exposed outdoor surfaces.
            float strength=clamp(c.haze.w,0.0,1.0);
            float veil=strength*(1.0-exp(-max(vDistance-85.0,0.0)/400.0));
            color.rgb=mix(color.rgb,hazeColor,clamp(open*veil,0.0,1.0));
        } else if(deimos) {
            // Restrict whiteout explicitly to Deimos [-5,-3]; do not let
            // reserved E1/E2/E3 profile codes inherit Deimos fog.
            float strength=clamp(c.haze.w,0.0,1.0);
            float onset=200.0-186.0*strength;
            float extinctionRange=600.0-548.0*strength;
            float veil=strength*(1.0-exp(-max(vDistance-onset,0.0)/extinctionRange));
            frostedFuzz=sprite&&(vMode&MODE_FUZZ)!=0u&&open*veil>0.0;
            if(frostedFuzz)color.rgb*=0.3;
            color.rgb=mix(color.rgb,hazeColor,clamp(open*veil,0.0,1.0));
        } else {
            color.rgb=mix(color.rgb,hazeColor,
                open*c.haze.w*0.6*(1.0-exp(-max(vDistance-256.0,0.0)/1400.0)));
        }
    }
    bool equipmentOn=c.equipmentVision.x>0.0&&c.effects.z!=32.0;
    bool spectral=equipmentOn&&c.equipmentVision.x>1.5;
    bool spectralActor=equipmentSpectralActor(vMode);
    bool spectralSpectre=spectral&&spectralActor&&(vMode&MODE_FUZZ)!=0u;
    bool spectralBleed=spectral&&spectralActor&&(vMode&MODE_SPECTRAL_BLEED)!=0u;
    if(equipmentOn&&c.equipmentVision.y>0.0&&c.effects.z==0.0&&(vMode&(MODE_SCREEN|MODE_FUZZ))==0u&&!wetPrint) {
        color.rgb=equipmentAdaptiveLift(color.rgb,albedo);
    }
    if((vMode&MODE_SCREEN)==0u) {
        vec4 fog=fogAlong(vWorld);
        color.rgb=color.rgb*fog.a+fog.rgb;
    }
    // Eye adaptation: a stepped exposure while the view settles to new light.
    if(c.effects.z==0.0) color.rgb*=c.fx.x;
    if(c.effects.z==32.0) color.rgb=1.0-color.rgb;
    if((vMode&MODE_FUZZ)!=0u) {
        if(spectralSpectre){color.rgb=equipmentSpectre(color.rgb,albedo);color.a=.78;}
        else {if(!frostedFuzz)color.rgb*=0.3;color.a=0.65;}
    }
    // A separate post-exposure albedo floor prevents the first-person hand
    // and weapon from being crushed by dark sector tint or eye adaptation.
    if(equipmentOn&&sprite&&(vMode&(MODE_SCREEN|MODE_EQUIPMENT_WEAPON|MODE_FUZZ))==(MODE_SCREEN|MODE_EQUIPMENT_WEAPON))
        color.rgb=equipmentWeaponLift(color.rgb,albedo);
    if(spectral&&(vMode&(MODE_SCREEN|MODE_FUZZ))==0u&&!wetPrint){
        bool biological=(blood&&(vLampTint==SPECTRAL_BLOOD_TAG||vLampTint==SPECTRAL_CORRUPTED_TAG||vLampTint==SPECTRAL_PITCH_TAG))||wound;
        if(biological)color.rgb=equipmentBlood(color.rgb,albedo,wound?SPECTRAL_BLOOD_TAG:vLampTint);
        else if(spectralBleed)color.rgb=equipmentBleeding(color.rgb,albedo);
    }
    if(c.style.x>0.0&&c.effects.z==0.0&&(vMode&MODE_SOFT)==0u) {
        // Gentle warm finish and 6-bit-like color detail; no scanlines or blur.
        color.rgb*=vec3(1.025,1.0,0.965);
        color.rgb=mix(color.rgb,floor(color.rgb*63.0+0.5)/63.0,0.55);
    }
    if(c.effects.y>0.0) {
        color.rgb*=0.88+0.12*sin(gl_FragCoord.y*3.14159265);
        color.rgb=floor(color.rgb*31.0+0.5)/31.0;
    }
#ifndef OPAQUE
    // MODE_SOFT: effect sprites (explosions, puffs, fogs). They dissolve on
    // an ordered dither in Doom pixels toward their sector's floor and
    // ceiling, and their depth is pulled toward the eye by vSun.x so walls
    // they stand against no longer slice the billboard.
    float depth=gl_FragCoord.z;
    if((vMode&MODE_SOFT)!=0u&&!wound) {
        vec4 info=sectorInfo[(vMode>>MODE_SECTOR_SHIFT)-1u];
        float room=min(vWorld.z-info.y,info.w>0.0?1e4:info.z-vWorld.z);
        if(saturate(room/12.0)<bayer4(ivec2(floor(gl_FragCoord.xy/max(c.fx2.x,1.0))))) discard;
        float n=c.projection.z,f=c.projection.w,z=max(n,vDistance-vSun.x);
        depth=f/(f-n)-n*f/((f-n)*z);
    }
#if !defined(CUTOUT)&&!defined(COVERAGE)
    gl_FragDepth=depth;
#endif
#else
    // Mirror pass (water = plane,0,0,1): alpha holds how near the point is
    // to the liquid surface along the mirrored ray, sharp within a step's
    // height, gone a couple of storeys up (clear water, c.eye.w: a whole
    // hall up). Blended geometry keeps it.
    if(c.water.z==0.0&&c.water.w>0.0) {
        float along=max(vWorld.z-c.water.x,0.0)/max(abs(normalize(vWorld-c.eye.xyz).z),0.05);
        color.a=1.0-smoothstep(16.0,mix(256.0,1024.0,c.eye.w),along);
    }
#endif
    if(overlayOpacity) color.a*=clamp(vSun.y,0.0,1.0);
    outColor=color;
}
