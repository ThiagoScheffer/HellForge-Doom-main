#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
// Far-plane sky in uncovered pixels; early depth skips fog behind geometry.
// SURFACE: sky ceilings and the open band above lower sky neighbors, drawn
// into depth so the level beyond them stays hidden as in vanilla.
layout(early_fragment_tests) in;
layout(set=2,binding=0) uniform sampler2D image;
layout(set=2,binding=1) uniform sampler2D palette;
// Milestone A: share the existing deterministic cloud noise texture with mist.
layout(set=2,binding=2) uniform sampler2D skyCloudPattern;
layout(set=2,binding=3) uniform sampler2D skyDepthArt;
layout(set=2,binding=4) uniform sampler2D dystopianColorAtlas;
layout(set=2,binding=5) uniform sampler2D dystopianEmissionAtlas;
layout(set=2,binding=6) uniform sampler2D marsPlanet;
// SDL_gpu storage buffers follow the seven samplers in Vulkan and the
// four fragment uniform blocks in Metal.
#ifdef METAL
#define SKY_BLOCKER_BINDING 4
#else
#define SKY_BLOCKER_BINDING 7
#endif
layout(std430,set=2,binding=SKY_BLOCKER_BINDING) readonly buffer Blockers {uvec4 lightWords[];};
layout(std140,set=3,binding=0) uniform Camera CAMERA_BLOCK c;
layout(std140,set=3,binding=1) uniform Lights FLASH_BLOCK;
layout(std140,set=3,binding=2) uniform Fog FOG_BLOCK;
struct SkyFireSource {
    vec4 anchor,flame,smoke,motion,illumination;
};
// Runtime F4 mode, passed on sky fragment uniform slot 3 for all sky passes.
layout(std140,set=3,binding=3) uniform HellforgeSky {
    vec4 skyEnvironment;
    float atmosphericArtwork;
    float deepSkyEnabled;
    float eclipseRidge;
    float celestialVisual; // 1 manual moon, 2+share cycle moon, negative eclipse transmission.
    vec4 depthOrigin; // xyz reference, w normalized top of extracted artwork
    vec4 depthShells; // middle/near radii, then middle/near thickness
    vec4 atmosphereHorizon; // RGB, estimated cloud coverage
    vec4 atmosphereZenith; // RGB, atmosphere enabled
    vec4 atmosphereDark; // RGB, near opacity
    vec4 atmosphereMiddle; // RGB, far opacity
    vec4 atmosphereLight; // RGB, wind speed in map units per second
    vec4 atmosphereProjection; // near height, near scale, far scale, painted sky blend
    vec4 atmosphereWind; // wind heading in XY, horizon fade, painted scenery haze
    vec4 sceneryProjection; // far radius, skyline top, style, backdrop opacity or terrain extinction
    vec4 fireHeader; // count, nearest radius (without scenery), wind speed, haze blend
    vec4 fireSmokeDark,fireSmokeWarm,fireFlameOuter,fireFlameCore;
    SkyFireSource fireSources[4];
    vec4 optical; // x: solar halo strength; y: atmosphere active; z: incoming cloud front; w: night stars.
    vec4 celestialOptions; // twilight weight, Mars angular radius, visibility, lit phase.
    vec4 dystopian; // profile, layer count, density, power state
    vec4 dystopianOptions; // emission, haze, motion, deterministic seed
    vec4 dystopianPass; // pass: 0 scene, 1 architecture, 2/3 eclipse, 4/5 solar (bloom/glow); atlas, haze, Deimos HD
};
layout(location=0) out vec4 outColor;
// Independent luminous sky effects are composited before the legacy mood
// multiplication. Compensate only in the optional atmospheric modes.
vec3 skyEmissionGain() {
    return optical.y>0.5?1.0/max(c.mood.x*c.mood.yzw,vec3(.02)):vec3(1.0);
}
#include "indexed.glsl"
// The flashlight beam ends at geometry; through the sky it would gather its
// whole length of fog and seem to light the sky itself.
#define NO_BEAM_FOG
#define BLOCKERS
#include "lighting.glsl"
#include "sky_storm.glsl"
#include "sky_city.glsl"
#include "sky_clouds.glsl"
#include "sky_horizon.glsl"
#include "sky_immersion.glsl"
#include "sky_eclipse.glsl"
#include "sky_depth.glsl"
#include "sky_atmosphere.glsl"
#include "sky_stars.glsl"
#include "sky_mars.glsl"
#include "sky_smoke.glsl"
#include "sky_dystopian.glsl"
vec3 skyAir(vec3 color,vec3 low,float amount) {
    float luma=dot(color,vec3(0.299,0.587,0.114));
    return mix(color,mix(vec3(luma),low,0.6),amount);
}
vec3 skySunDirection() {
    return sunDirectionFromAngles(c.fx2.z,c.outdoor.w);
}
// Broad gaze response and compact radiance source are separate. The latter
// is depth-masked by the existing optical extraction pass, not a screen overlay.
float skyLunarShare();
float solarOpticalGaze() {
    return smoothstep(.55,.995,dot(normalize(c.forward.xyz),skySunDirection()));
}
vec3 solarOpticalRadiance(vec3 ray,float visibility,out vec3 broadRadiance) {
    float q=max(0.0,1.0-dot(ray,skySunDirection()));
    float lowSun=1.0-smoothstep(.12,.60,c.outdoor.w);
    float disc=1.0-smoothstep(1.0-cos(.016),1.0-cos(.040),q);
    float halo=exp(-q*mix(310.0,160.0,lowSun));
    vec3 energy=c.sun.rgb*clamp(c.fx2.w,0.0,1.0)*c.equipmentVision.z*
        (1.0-skyLunarShare())*solarOpticalGaze()*visibility*mix(.85,1.30,lowSun);
    broadRadiance=energy*(.50*disc+.70*halo);
    return energy*(1.8*disc+.72*halo);
}
vec3 skyVisibleSolar(vec3 color,vec3 ray,float strength) {
    float a=acos(clamp(dot(ray,skySunDirection()),-1.0,1.0));
    // Visible-sky veil also works when the optional optical passes are off.
    if(c.equipmentVision.z>0.0)color+=c.sun.rgb*(.16*c.equipmentVision.z*solarOpticalGaze()*exp(-a*a/.045)*strength);
    // Explicit optical dusk weight also supports the raised Phobos valley.
    // The moon branch above and eclipse compositor remain unchanged.
    float twilight=c.outdoor.w>0.0&&c.outdoor.w<0.30?1.0:celestialOptions.x;
    // Interpolate radius, tint and halo, not the baked direction.
    if(twilight>0.0) {
        float disc=1.0-smoothstep(mix(0.016,0.059,twilight),mix(0.024,0.070,twilight),a);
        float halo=exp(-a*a/mix(0.012,0.032,twilight))*mix(0.45,0.52,twilight)+
            exp(-a/mix(0.35,0.38,twilight))*mix(0.12,0.14,twilight);
        vec3 orange=mix(c.sun.rgb,vec3(1.0,0.38,0.07),twilight);
        vec3 core=mix(orange,mix(c.sun.rgb,vec3(1.0,0.70,0.24),twilight),disc);
        // Gaze-dependent, sky-only veiling glow. Keep it behind cloud and
        // foreground composition, so occluded sky pixels never receive it.
        // It is deliberately not a lens flare or a full-screen exposure hack.
        float opticalHalo=0.0;
        if(optical.x>0.0&&c.effects.z==0.0) {
            float gaze=smoothstep(0.90,0.998,dot(normalize(c.forward.xyz),skySunDirection()));
            opticalHalo=twilight*optical.x*gaze*exp(-a*a/0.055)*0.13;
        }
        float standard=saturate(disc*.75+halo)*(1.0-disc*.5);
        return mix(color,max(color,core),saturate(disc*strength))+
            orange*(mix(standard,halo,twilight)+opticalHalo)*strength;
    }
    float disc=1.0-smoothstep(0.016,0.024,a),glow=exp(-a*a/0.012)*0.45+exp(-a/0.35)*0.12;
    float amount=saturate(disc*0.75+glow)*strength;
    return mix(color,max(color,c.sun.rgb),saturate(disc*strength))+c.sun.rgb*amount*(1.0-disc*0.5);
}
float skyLunarShare() {return celestialVisual>=2.0?celestialVisual-2.0:clamp(celestialVisual,0.0,1.0);}
vec3 skyVisibleSun(vec3 color,vec3 ray,float transmission,bool moonOnly) {
    float lunarShare=skyLunarShare();
    float strength=c.fx2.w*transmission;
    if(lunarShare<1.0&&!moonOnly)
        color=skyVisibleSolar(color,ray,strength*(1.0-lunarShare));
    if(lunarShare<=0.0)return color;
    float a=acos(clamp(dot(ray,skySunDirection()),-1.0,1.0));
    float disc=1.0-smoothstep(0.014,0.019,a);
    float halo=exp(-a*a/0.005)*0.14;
    vec3 lunar=celestialVisual>=2.0?vec3(.72,.83,1.0)*skyEmissionGain():c.sun.rgb*vec3(.82,.90,1.0);
    return mix(color,max(color,lunar),saturate(disc*strength*lunarShare))+
        lunar*halo*strength*lunarShare;
}
vec4 paintedSky(vec2 uv,vec2 size,bool filtered) {
    // Light distance softening: blend in a 2x2 texel box so the sky sits a
    // touch softer than the crisp walls in front of it. Taps stay inside the
    // texture rows so the top and bottom don't wrap into each other.
    vec4 color=indexed(image,palette,uv,filtered,true);
    vec3 soft=vec3(0);
    for(int i=0;i<4;++i) {
        vec2 o=vec2(i&1,i>>1)-0.5;
        soft+=indexed(image,palette,vec2(uv.x+o.x,clamp(uv.y+o.y,0.5,size.y-0.5)),filtered,true).rgb;
    }
    color.rgb=mix(color.rgb,soft/4.0,0.6);
    return color;
}
vec3 skyForegroundAir(vec3 color,vec3 low,float air,float v,float height) {
    color=skyAir(color,low,air);
    color=mix(color,low,smoothstep(0.88,1.02,v));
    if(c.materials.z>0.0&&c.effects.z==0.0)
        color=mix(color,low,0.55*(1.0-smoothstep(-0.05,0.3,height)));
    return color;
}
struct SkyLayerSample {
    vec3 color;
    float alpha;
};
#include "sky_effects.glsl"

vec3 skyCompositeOver(vec3 behind,SkyLayerSample foreground) {
    return mix(behind,foreground.color,clamp(foreground.alpha,0.0,1.0));
}

struct SkyScenerySamples {
    SkyShellSample middle;
    SkyShellSample near;
    SkyLayerSample far;
};

SkyScenerySamples sampleSkyScenery(bool visible,float angle,float rise,vec2 axis,vec2 uv,
                                   float v,ivec2 size,bool filtered) {
    SkyShellSample empty=SkyShellSample(vec3(0.0),0.0,0.0,uv,0.0);
    SkyScenerySamples scenery=SkyScenerySamples(empty,empty,SkyLayerSample(vec3(0.0),0.0));
    // A resolved Dystopian profile owns scenery in every sky pass. Do not
    // sample legacy mountain, city or terrain silhouettes behind its districts.
    if(dystopian.x>0.0&&c.effects.z==0.0)return scenery;
    bool farVisible=sceneryProjection.x>0.0&&v>=sceneryProjection.y-.032;
    if(!visible&&!farVisible)return scenery;
    vec3 delta=skyDepthEye(c.eye.xyz,depthOrigin.xyz,min(depthShells.x,depthShells.y));
    vec3 eyeInRayBasis=vec3(dot(delta.xy,axis),dot(delta.xy,vec2(-axis.y,axis.x)),delta.z);
    bool crisp=sceneryProjection.x>0.0;
    if(visible) {
        if(sceneryProjection.z==shapedTerrainStyle) {
            scenery.near=skyTerrainFace(angle,rise,eyeInRayBasis,depthShells.yw,size,0);
            if(scenery.near.coverage<1.0)scenery.middle=skyTerrainFace(angle,rise,eyeInRayBasis,depthShells.xz,size,1);
        } else {
            scenery.near=skyShell(angle,rise,eyeInRayBasis,depthShells.yw,2.0,size,filtered,crisp);
            if(scenery.near.coverage<.999)
                scenery.middle=skyShell(angle,rise,eyeInRayBasis,depthShells.xz,1.0,size,filtered,crisp);
        }
    }
    bool needFar=scenery.near.coverage<1.0&&scenery.middle.coverage<1.0;
#if defined(SKY_COMPOSITION_DEBUG) && SKY_COMPOSITION_DEBUG == 4
    needFar=true;
#endif
    if(farVisible&&needFar) {
        vec2 farUV=skyShellUV(angle,rise,eyeInRayBasis,sceneryProjection.x,vec2(size));
        vec4 distant=skyDistantScenery(farUV,size);
        scenery.far=SkyLayerSample(distant.rgb,distant.a);
    }
    return scenery;
}

vec3 sceneryAir(vec3 facade,vec3 horizon,float haze,float row) {
    float distance=haze+(1.0-haze)*smoothstep(.91,1.09,row);
    vec3 subdued=mix(facade,vec3(dot(facade,vec3(.299,.587,.114))),distance*.24);
    return mix(subdued,horizon*.56,distance);
}

vec3 terrainAir(vec3 rock,vec3 horizon,float radius,float row) {
    float linearDepth=radius/depthShells.y;
    float opticalDepth=sceneryProjection.w*linearDepth*sqrt(linearDepth);
    float transmittance=exp2(-opticalDepth)*(1.0-.85*smoothstep(.96,1.22,row));
    return mix(horizon*.85,rock,transmittance);
}

vec3 composeSkyScenery(vec3 background,SkyScenerySamples scenery,vec3 horizon,float row,
                       SkyEffects effects,ivec2 size,int strikeLayer,vec3 boltCore,float boltAmount) {
    bool mountains=sceneryProjection.z==1.0;
    bool terrain=sceneryProjection.z==shapedTerrainStyle;
    background=skyEffectOver(background,effects.layers[0]);
    if(scenery.far.alpha>0.0) {
        scenery.far.color=terrain?terrainAir(scenery.far.color,horizon,sceneryProjection.x,row):
            sceneryAir(scenery.far.color,horizon,mountains?.69:.58,row);
        background=skyCompositeOver(background,scenery.far);
    }
    background=skyEffectOver(background,effects.layers[1]);
    if(strikeLayer==1)background=hellforgeCompositeLightning(background,boltCore,boltAmount);
    if(scenery.middle.coverage>0.0) {
        vec3 paint=scenery.middle.color;
        paint+=mountains?skyRockSeep(scenery.middle.uv,size,scenery.middle.window)*.72
                        :vec3(.085,.042,.014)*scenery.middle.window;
        vec3 facade=terrain?terrainAir(paint,horizon,depthShells.x,row):
            sceneryAir(paint,horizon,mountains?.34:.26,row);
        background=skyCompositeOver(background,SkyLayerSample(facade,scenery.middle.coverage));
    }
    background=skyEffectOver(background,effects.layers[2]);
    if(strikeLayer==2)background=hellforgeCompositeLightning(background,boltCore,boltAmount);
    if(scenery.near.coverage>0.0) {
        vec3 paint=scenery.near.color;
        paint+=mountains?skyRockSeep(scenery.near.uv,size,scenery.near.window)
                        :vec3(.15,.074,.025)*scenery.near.window;
        vec3 facade=terrain?terrainAir(paint,horizon,depthShells.y,row):
            sceneryAir(paint,horizon,mountains?.045:.06,row);
        background=skyCompositeOver(background,SkyLayerSample(facade,scenery.near.coverage));
    }
    return skyEffectOver(background,effects.layers[3]);
}

void main() {
    vec2 size=vec2(textureSize(image,0));
#ifdef SURFACE
    vec3 ray=normalize(vWorld-c.eye.xyz);
#else
    vec2 screen=vUV*2.0-1.0;
    vec3 ray=normalize(c.forward.xyz+c.right.xyz*screen.x/c.projection.x-c.up.xyz*screen.y/c.projection.y);
#endif
    // Derivatives are evaluated before any divergent sky/scenery branches.
    // Angular footprint keeps subpixel stars soft as the camera turns.
    float starFootprint=0.0;
    if(optical.w>0.0)starFootprint=max(length(dFdx(ray)),length(dFdy(ray)));
    // Both the world-anchored plate and the depth shells use this same
    // perspective ray and the same cylindrical artwork convention.
    float horizontal=max(length(ray.xy),1e-4);
    float angle=atan(ray.y,ray.x);
    float rise=ray.z/horizontal;
    float dystopianFootprint=0.0;
    if(dystopian.x>0.0)dystopianFootprint=max(length(dFdx(ray)),length(dFdy(ray)));
    bool lensExtraction=dystopianPass.x>5.5;
    bool solarExtraction=dystopianPass.x>3.5;
    bool eclipseExtraction=dystopianPass.x>1.5&&!solarExtraction;
    bool opticalExtraction=eclipseExtraction||solarExtraction;
    bool broadExtraction=(eclipseExtraction&&dystopianPass.x>2.5)||dystopianPass.x>4.5;
    bool outsideSolar=solarExtraction&&(lensExtraction?
        (dot(ray,skySunDirection())<cos(.035)||c.fx2.w<=0.0):
        (dot(ray,skySunDirection())<.94||c.equipmentVision.z<=0.0));
    bool enhanced=skyEnvironment.z>0.0&&c.eclipseLight.x>.5;
    bool outsideCorona=!enhanced||dot(ray,bloodEclipseCenter(eclipseRidge>0.0))<.86;
    // The half-resolution bloom path runs only the same architectural model,
    // not the expensive original cloud, storm and terrain compositors.
    if((dystopianPass.x>0.5&&dystopianPass.x<1.5)||(eclipseExtraction&&outsideCorona)||(solarExtraction&&outsideSolar)) {
        vec3 emission=vec3(0.0);
        if(!lensExtraction&&!broadExtraction&&dystopian.x>0.0&&dystopianOptions.x>0.5&&c.effects.z==0.0) {
            float footprint=dystopianPass.y>.5?dystopianFootprint*.5:dystopianFootprint;
            DystopianSample scene=dystopianScene(ray,angle,rise,footprint,atmosphereZenith.w>0.0?atmosphereHorizon.rgb:vec3(.30,.25,.20));
            float snow=(c.style.w<=-3.0&&c.style.w>-5.0)?clamp(c.haze.w,0.0,1.0):0.0;
            float whiteout=(c.style.w<=-3.0&&c.style.w>-5.0)?(1.0-smoothstep(-.18,.83,ray.z))*(.11+.80*snow):0.0;
            vec3 mood=dystopianPass.y>.5?vec3(1.0):c.mood.x*c.mood.yzw;
            emission=scene.emission*(1.0-whiteout)*mood;
            emission*=fogAlong(c.eye.xyz+ray*2000.0,true,0.0).a*c.fx.x;
        }
        outColor=vec4(emission*.8,0.0);return;
    }
    float v=skyHorizon-rise*skyRiseScale;
    vec2 uv=skyPlateUV(angle,rise,size);
    bool filtered=c.effects.x>0.0;
    float depthMode=skyEnvironment.w;
    int cloudProfile=int(atmosphericArtwork);
    bool deep=deepSkyEnabled>0.0;
    bool deepCity=deep&&cloudProfile==SKY_ART_BURNING_CITY;
    bool useAtmosphere=atmosphereZenith.w>0.0;
    // Independent scenery mode: keep existing sky/atmosphere and weather,
    // but do not blend the original WAD's inseparable painted scenery.
    bool separateScenery=dystopian.x>0.0&&c.effects.z==0.0;
    bool deepStorm=useAtmosphere||(deep&&cloudProfile==SKY_ART_BROWN_CLOUDS);
    bool depthScene=depthShells.x>0.0;
    bool composedScenery=sceneryProjection.x>0.0&&!separateScenery;
    bool mountains=sceneryProjection.z==1.0;
    // Keep the cutoff outside the maximum vertical shift and filter reach.
    bool depthBand=depthScene&&!separateScenery&&v>=depthOrigin.w-.09;
    SkyScenerySamples scenery=sampleSkyScenery(depthBand,angle,rise,ray.xy/horizontal,uv,v,ivec2(size),filtered);
    SkyShellSample middle=scenery.middle,near=scenery.near;
    bool paintedScenery=useAtmosphere&&!composedScenery&&!separateScenery&&sceneryProjection.w>0.0;
    vec4 painting=vec4(0.0);
    if(paintedScenery&&v>=sceneryProjection.y&&v<1.22) {
        painting=skySceneryBackdrop(uv,ivec2(size));
        painting.a*=1.0-smoothstep(.99,1.22,v);
    }
    vec4 color;
    vec2 artworkData=vec2(0.0);
    float foregroundMask=near.coverage+(1.0-near.coverage)*middle.coverage;
    bool obscured=painting.a>=1.0||(composedScenery&&(foregroundMask>=1.0||scenery.far.alpha>=1.0));
#if defined(SKY_COMPOSITION_DEBUG) && SKY_COMPOSITION_DEBUG == 1
    if(composedScenery)obscured=false;
#endif
    vec3 foreground=vec3(0.0);
    vec3 cloudArt,low;
    float air=0.12+0.33*(1.0-smoothstep(0.0,0.6,rise));
    if(useAtmosphere) {
        color=vec4(skyAtmosphereBase(ray),1.0);
        low=atmosphereHorizon.rgb;
        if(atmosphereProjection.w>0.0&&!obscured&&!separateScenery) {
            // The original painting contributes its stationary palette and
            // shapes where the cylinder has art. The cloud layers extend
            // from the horizon through the zenith on their own projections.
            float paint=atmosphereProjection.w*smoothstep(.015,.32,v)*
                        (1.0-smoothstep(.90,1.12,v))*(1.0-painting.a);
            if(paint>.001)color.rgb=mix(color.rgb,paintedSky(uv,size,filtered).rgb,paint);
        }
        cloudArt=color.rgb;
    } else if(separateScenery) {
        // A manual profile may be applied to a sky without a validated
        // atmosphere/mask. Use the upper WAD palette, never reinsert the
        // inseparable mountain/city painting. Existing cloud and weather
        // branches still run below. A custom painted sky cannot be separated
        // exactly without a validated mask; this is the conservative fallback.
        vec3 upper=vec3(0.0);
        for(int i=0;i<8;++i)
            upper+=indexed(image,palette,vec2((float(i)+.5)*size.x/8.0,size.y*.04),false,true).rgb;
        upper/=8.0;
        low=mix(upper,dystopianPalette(int(dystopian.x)).air,.42);
        color=vec4(mix(low,upper,smoothstep(-.08,.86,ray.z)),1.0);
        cloudArt=color.rgb;
    } else {
        if(depthScene) {
            vec2 at=vec2(uv.x,clamp(uv.y,.5,size.y-.5));
            artworkData=textureLod(skyDepthArt,at/vec2(textureSize(skyDepthArt,0)),0.0).ba;
            if(depthBand) {
#ifdef SKY_DEPTH_DEBUG
                // 1: solid mask, 2: object IDs, 3: depth, 4: backdrop, 5: sides.
                color=vec4(skyBackdrop(uv,ivec2(size),filtered),1.0);
                if(SKY_DEPTH_DEBUG==1)color.rgb=vec3(foregroundMask);
                if(SKY_DEPTH_DEBUG==2) {
                    vec2 faceUV=near.coverage>middle.coverage?near.uv:middle.uv;
                    float id=skyShellMetadata(ivec2(floor(faceUV)),ivec2(size)).r*255.0;
                    color.rgb=fract(id*vec3(.37,.59,.81))*foregroundMask;
                }
                if(SKY_DEPTH_DEBUG==3)color.rgb=vec3(near.coverage,0.0,middle.coverage);
                if(SKY_DEPTH_DEBUG==5)color.rgb=vec3(near.side,0.0,middle.side);
                outColor=color;
                return;
#else
                color=vec4(0.0,0.0,0.0,1.0);
                if(near.coverage<1.0)color.rgb=skyBackdrop(uv,ivec2(size),filtered);
#endif
            } else color=paintedSky(uv,size,filtered);
        } else {
            color=paintedSky(uv,size,filtered);
            foreground=color.rgb;
            if(depthMode>0.0)color.rgb=artworkSkyLayers(color.rgb,uv,size,depthMode,cloudProfile>0,deep,foregroundMask,artworkData);
            else color.rgb=immersedSky(color.rgb,uv,size,ray,filtered);
        }
        cloudArt=color.rgb;
        // The sky's own low-row color, the tint of air at the horizon.
        low=vec3(0);
        for(int i=0;i<8;++i)
            low+=indexed(image,palette,vec2((float(i)+0.5)*size.x/8.0,size.y*0.92),false,true).rgb;
        low/=8.0;
        // Aerial perspective: contrast and saturation fall toward the horizon,
        // pulled toward a grey-tinted mix of that low color. Restrained overall.
        color.rgb=skyAir(color.rgb,low,air);
        if(deepCity&&foregroundMask<1.0) {
            const vec3 farHaze=vec3(.40,.31,.23);
            float distance=artworkData.x*(1.0-foregroundMask);
            color.rgb=mix(color.rgb,farHaze,distance*.30);
        }
        // High-altitude haze in the sky's own upper-row color hides the clamped,
        // stretched top rows. It begins just above the frame top when looking
        // level and is opaque a little past the painted edge.
        float high=deep?1.0-smoothstep(-0.13,0.28,v):smoothstep(0.12,-0.08,v);
        if(high>0.0) {
            vec3 cap=vec3(0);
            for(int i=0;i<8;++i)
                for(int j=0;j<2;++j)
                    cap+=indexed(image,palette,vec2((float(i)+0.5)*size.x/8.0,size.y*(0.03+0.08*float(j))),false,true).rgb;
            cap/=16.0;
            if(deep) {
                // The cylindrical painting runs out overhead. Blend into a
                // broad wind-driven field on the horizontal plane, where all
                // azimuths meet continuously at the zenith.
                vec2 overhead=ray.xy*1.37+vec2(.17,.39)+c.fog.w*vec2(-.005,.002);
                float field=textureLod(skyCloudPattern,overhead,0.0).r;
                cap*=mix(.50,1.08,smoothstep(.16,.82,field));
            }
            color.rgb=mix(color.rgb,cap,high);
            if(cloudProfile>0)cloudArt=mix(cloudArt,cap,high);
        }
        // Past the painted bottom edge, fade into the low color the same way so
        // the clamped bottom row doesn't streak when looking down from a ledge.
        color.rgb=mix(color.rgb,low,smoothstep(0.88,1.02,v));
        // Haze toward the horizon in the sky's own low-row color, so distant
        // silhouettes meet a soft band rather than a hard painted edge.
        if(c.materials.z>0.0&&c.effects.z==0.0)
            color.rgb=mix(color.rgb,low,0.55*(1.0-smoothstep(-0.05,0.3,ray.z)));
        if(foregroundMask>0.0&&!depthScene)foreground=skyForegroundAir(foreground,low,air,v,ray.z);
    }
    // style.w keeps the original active-profile ranges. When atmosphere
    // effects are Off, separate ranges carry lightning identity only; they
    // must not activate profile haze, snow, smoke, precipitation or materials.
    bool bloodHell=c.style.w<=-9.0&&c.style.w>-11.0;
    bool city=c.style.w<=-7.0&&c.style.w>-9.0;
    bool starport=c.style.w<=-5.0&&c.style.w>-7.0;
    bool deimos=c.style.w<=-3.0&&c.style.w>-5.0;
    bool inferno=c.style.w<=-1.0&&c.style.w>-3.0;
    bool lightningOnlyInferno=c.style.w<=-13.0&&c.style.w>-14.0;
    bool lightningOnlyDeimos=c.style.w<=-15.0&&c.style.w>-16.0;
    bool lightningOnlyBloodHell=c.style.w<=-17.0&&c.style.w>-18.0;
    bool lightningBloodHell=bloodHell||lightningOnlyBloodHell;
    bool crimson=(inferno&&c.style.w>-2.0)||(bloodHell&&c.style.w>-10.0)||
        lightningOnlyInferno||lightningOnlyBloodHell;
    bool coldElectrical=(deimos&&c.style.w>-4.0)||lightningOnlyDeimos;
    float boltSeed=inferno?((crimson?-1.0:-2.0)-c.style.w):
        deimos?((coldElectrical?-3.0:-4.0)-c.style.w):
        starport?-5.0-c.style.w:city?-7.0-c.style.w:
        bloodHell?((crimson?-9.0:-10.0)-c.style.w):
        lightningOnlyInferno?-13.0-c.style.w:
        lightningOnlyDeimos?-15.0-c.style.w:
        lightningOnlyBloodHell?-17.0-c.style.w:c.style.w;
    // E1 only: dusk sand scattering close to the low horizon, leaving
    // the recognisable painted Starport cloud shapes visible.
    if(starport&&sceneryProjection.z!=shapedTerrainStyle&&c.weather.x<=.01) {
        float dust=1.0-smoothstep(-0.15,0.75,rise);
        color.rgb=mix(color.rgb,vec3(.42,.265,.155),.21*dust);
    }
    float packedBolt=clamp(boltSeed,0.0,.999999)*3.0;
    int strikeLayer=composedScenery&&mountains&&depthScene?int(floor(packedBolt)):0;
    boltSeed=fract(packedBolt);
    float stormFlash=abs(c.weather.w);
    vec3 boltCore=lightningBloodHell&&crimson?vec3(1.65,.31,.43):
                 crimson?vec3(1.60,.59,.34):
                 coldElectrical?vec3(1.14,1.55,1.74):vec3(1.19,1.40,1.68);
    boltCore*=skyEmissionGain();
    float boltAmount=0.0;
    bool boltVisible=strikeLayer==0?!obscured:
        near.coverage<1.0&&(strikeLayer==2||middle.coverage<1.0);
    float boltStrength=c.style.z<0.0?max(-c.style.z-1.0,0.0):c.style.z;
    if(boltVisible&&boltStrength>0.0) {
        boltAmount=hellforgeBoltMask(angle,rise,c.style.y,boltSeed,strikeLayer)*boltStrength*3.2;
        if(strikeLayer==0)color.rgb=hellforgeCompositeLightning(color.rgb,boltCore,boltAmount);
    }
    // Milestone C: three virtual horizon layers compose behind the
    // sky cloud decks. No map geometry or additional GPU drawing is created.
    // Shared with far-plane, sky surfaces, transferred skies and reflections.
    int hfMode=int(skyEnvironment.x+0.5);
    bool eclipse=skyEnvironment.z>0.0;
    // The eclipse sits behind the existing skyline and cloud decks.
    EclipseRadiance corona=EclipseRadiance(vec3(0),0.0);
    float coronaVisibility=1.0;
    float horizonTransmission=1.0;
    if(enhanced) {
        corona=enhancedEclipse(ray,eclipseRidge>0.0,clamp(-celestialVisual,0.0,1.0),c.eclipseLight);
        color.rgb=mix(color.rgb,vec3(.001),corona.disc);
        // The sky's authored mood dims the background, not its emitted light.
        // Bounded reciprocal avoids pathological gain at zero mood.
        // Compress only the visible corona into the existing UNORM scene;
        // the optical targets still receive the uncompressed radiance.
        color.rgb+=(1.0-exp(-corona.light))/max(c.mood.x*c.mood.yzw,vec3(.035));
    } else if(eclipse)color.rgb=hellBloodEclipse(ray,color.rgb,eclipseRidge>0.0,clamp(-celestialVisual,0.0,1.0));
    bool citySmoke=city||hfMode==5||depthMode==3.0||(skyEnvironment.y==2.0&&c.effects.z==0.0&&
        (uint(c.map.w)&(LS_ENABLED|LS_MORPH))==(LS_ENABLED|LS_MORPH));
    float cloudCover=0.0;
    float cloudTransmission=1.0;
    if(useAtmosphere) {
        if(!obscured||(strikeLayer>0&&boltAmount>0.0)) {
            // Celestial light enters the atmosphere from behind both layers.
            if(celestialOptions.y>0.0)color.rgb=skyMars(color.rgb,ray);
            if(!eclipse&&c.fx2.w>0.0)color.rgb=skyVisibleSun(color.rgb,ray,1.0,celestialOptions.y>0.0);
            vec3 key=eclipse?bloodEclipseCenter(eclipseRidge>0.0):
                c.sun.w>0.0?skySunDirection():vec3(.56,-.45,.69);
            vec3 stormLight=vec3(0.0);
            if(stormFlash>0.0) {
                float halo=hellforgeBoltHalo(angle,rise,c.style.y);
                stormLight=vec3(.51,.55,.68)*stormFlash*(.06+.54*halo)*skyEmissionGain();
            }
            SkyAtmosphereResult atmosphere=renderSkyAtmosphere(color.rgb,ray,angle,key,stormLight);
            color.rgb=atmosphere.color;
            cloudCover=atmosphere.cloudCoverage;
            cloudTransmission=atmosphere.transmission;
        }
    } else if(cloudProfile>0&&(foregroundMask<1.0||(deepCity&&(depthScene?middle.coverage>0.0:artworkData.x>.25)))) {
        vec3 eclipseCenter=eclipse?bloodEclipseCenter(eclipseRidge>0.0):vec3(0.0);
        vec3 key=deepCity?vec3(0.0,0.0,-1.0):
                 eclipse?eclipseCenter:c.sun.w>0.0?skySunDirection():vec3(0.56,-0.45,0.69);
        vec3 stormLight=vec3(0.0);
        if(stormFlash>0.0) {
            // Scatter near the active strike. The existing broad flash
            // later in the shader still handles diffuse sky illumination.
            float halo=hellforgeBoltHalo(angle,rise,c.style.y);
            vec3 scatter=crimson?vec3(.37,.065,.075):
                         coldElectrical?vec3(.20,.33,.41):vec3(.18,.23,.34);
            stormLight=scatter*(stormFlash*halo*0.70)*skyEmissionGain();
        }
        // City metadata changes from warm smoke to painted panes at
        // the cutout. Pane values only reach the foreground composite.
        vec2 cloudData=artworkData;
        if(deepCity&&!depthScene)cloudData.y*=1.0-foregroundMask;
        color.rgb=atmosphericCloudDecks(ray,angle/6.2831853,color.rgb,cloudArt,cloudProfile,
                                        key,eclipseCenter,stormLight,deep,cloudData,cloudCover);
    } else if(hfMode>=2 && hfMode<=5 && foregroundMask<1.0) {
        if(depthMode==0.0&&!separateScenery)color.rgb=hellforgeDistantHorizon(ray,color.rgb,low,hfMode,horizonTransmission);
        if(hfMode!=5&&depthMode!=3.0)color.rgb=hellforgeCloudDecks(ray,color.rgb,low,hfMode,cloudCover);
        // E1 Starport: existing clouds become slightly heavier at sundown.
        // No new layers or extra texture lookups are required.
        if(starport)color.rgb=mix(color.rgb,vec3(.23,.185,.14),
                                  .24*clamp(cloudCover,0.0,1.0));
        if(bloodHell)color.rgb=mix(color.rgb,vec3(.25,.10,.14),
                                   .22*clamp(cloudCover,0.0,1.0));
        // Electrical glow scatters through the soft cloud layers; the
        // bolt itself stays beneath the silhouettes and cloud shading.
        if(stormFlash>0.0) {
            float halo=hellforgeBoltHalo(angle,rise,c.style.y);
            vec3 scatter=lightningBloodHell&&crimson?vec3(.39,.045,.11):
                         crimson?vec3(0.37,0.065,0.04):
                         coldElectrical?vec3(0.20,0.33,0.41):vec3(0.18,0.23,0.34);
            color.rgb+=scatter*(stormFlash*cloudCover*(0.12+0.34*halo))*skyEmissionGain();
        }
    }
    if(!useAtmosphere&&cloudProfile==0&&citySmoke&&foregroundMask<1.0) {
        float smokeCover;
        color.rgb=burningCitySmoke(ray,angle,color.rgb,smokeCover);
        cloudCover=1.0-(1.0-cloudCover)*(1.0-smokeCover);
    }
    if(solarExtraction) coronaVisibility=obscured?0.0:horizonTransmission*(useAtmosphere?clamp(cloudTransmission,0.0,1.0):1.0-clamp(cloudCover,0.0,1.0));
    if(enhanced) {
        coronaVisibility=horizonTransmission*(useAtmosphere?clamp(cloudTransmission,0.0,1.0):1.0-clamp(cloudCover,0.0,1.0));
        float alignment=max(0.0,dot(ray,bloodEclipseCenter(eclipseRidge>0.0)));
        float cloudLight=pow(alignment,28.0)*clamp(cloudCover,0.0,1.0)*(1.0-clamp(cloudCover,0.0,1.0));
        color.rgb+=vec3(1.0,.25,.09)*cloudLight*.38*clamp(-celestialVisual,0.0,1.0)*c.eclipseLight.z/max(c.mood.x*c.mood.yzw,vec3(.035));
    }
    // The sun at the baked yaw and the height the sky paints it (c.outdoor.w;
    // bakeSun in scene3d/bake_sun.cpp, 40 degrees for DOOM): a small
    // disc and a wide glow in its tint. Smooth, like the softened sky around
    // it; a dither here shimmers over a large part of the sky.
    if(!useAtmosphere&&!eclipse&&c.fx2.w>0.0&&foregroundMask<1.0) {
        // The visible sun sits behind moving cloud layers, while baked
        // world illumination remains unchanged in this prototype.
        color.rgb=skyVisibleSun(color.rgb,ray,1.0-0.80*cloudCover,false);
    }
    // Stars are behind the scenery, never on a wall/roof or inside clouds.
    // Independent sky emission bypasses the day/night mood multiplier, but
    // still receives the existing atmospheric fog and eye response below.
    if(optical.w>0.0&&useAtmosphere&&!obscured&&c.effects.z==0.0&&ray.z>0.06) {
        float gaps=1.0-smoothstep(0.08,0.42,cloudCover);
        if(celestialOptions.y>0.0)gaps*=1.0-marsDiskMask(ray)*celestialOptions.z;
        if(celestialVisual>0.0&&c.fx2.w>0.0) {
            float lunarDisc=smoothstep(cos(.019),cos(.014),dot(ray,skySunDirection()));
            gaps*=1.0-lunarDisc*saturate(skyLunarShare()*c.fx2.w);
        }
        if(gaps>0.0)color.rgb+=nightStarField(ray,starFootprint)*
            (optical.w*gaps)*skyEmissionGain();
    }
    // Resolve the shells back to front, over the existing smoke and celestial layers.
    if(composedScenery||(!separateScenery&&fireHeader.x>0.0&&!depthScene)) {
#if defined(SKY_COMPOSITION_DEBUG) && SKY_COMPOSITION_DEBUG != 5
        if(SKY_COMPOSITION_DEBUG==2)color.rgb=vec3(foregroundMask);
        if(SKY_COMPOSITION_DEBUG==3)color.rgb=vec3(near.coverage,middle.coverage,scenery.far.alpha);
        if(SKY_COMPOSITION_DEBUG==4)color.rgb=skyCompositeOver(vec3(0.0),scenery.far);
        if(SKY_COMPOSITION_DEBUG==6)color.rgb=vec3(near.side,0.0,middle.side);
        outColor=color;
        return;
#endif
        if(mountains&&sceneryProjection.w>0.0&&!obscured&&v>.015) {
            vec4 wall=skySceneryBackdrop(uv,ivec2(size));
            float opacity=wall.a*sceneryProjection.w*smoothstep(.015,.48,v);
            // The translucent painting frames the eclipse. Leave the disc
            // and immediate rim readable through its thinner central air.
            if(eclipse) {
                float chordSquared=2.0-2.0*dot(ray,bloodEclipseCenter(eclipseRidge>0.0));
                opacity*=mix(.23,1.0,smoothstep(.019,.052,chordSquared));
            }
            coronaVisibility*=1.0-clamp(opacity,0.0,1.0);
            color.rgb=skyCompositeOver(color.rgb,SkyLayerSample(wall.rgb*.71,opacity));
        }
        vec3 opacity=vec3(scenery.far.alpha,middle.coverage,near.coverage);
        SkyEffects effects=sampleSkyEffects(angle,rise,ray.xy/horizontal,opacity,low,cloudCover,cloudTransmission);
#if defined(SKY_EFFECTS_DEBUG) && SKY_EFFECTS_DEBUG < 6
        outColor=vec4((SKY_EFFECTS_DEBUG==1?color.rgb*.26:vec3(0.0))+effects.debug,1.0);
        return;
#endif
        coronaVisibility*=(1.0-clamp(scenery.far.alpha,0.0,1.0))*(1.0-clamp(middle.coverage,0.0,1.0))*(1.0-clamp(near.coverage,0.0,1.0));
        for(int i=0;i<4;++i)coronaVisibility*=1.0-clamp(effects.layers[i].a,0.0,1.0);
        color.rgb=composeSkyScenery(color.rgb,scenery,low,v,effects,ivec2(size),
            strikeLayer,boltCore,boltAmount*(useAtmosphere?cloudTransmission:
                1.0-.65*clamp(cloudCover,0.0,1.0)));
    } else if(paintedScenery) {
        coronaVisibility*=1.0-clamp(painting.a,0.0,1.0);
        color.rgb=skyCompositeOver(color.rgb,SkyLayerSample(
            sceneryAir(painting.rgb,low,atmosphereWind.w,v),painting.a));
    } else if(depthBand) {
        for(int layer=0;layer<2;++layer) {
            SkyShellSample surface=layer==0?middle:near;
            if(surface.coverage<=0.0)continue;
            coronaVisibility*=1.0-clamp(surface.coverage,0.0,1.0);
            vec3 facade=skyForegroundAir(surface.color,low,air,v,ray.z);
            if(deepCity&&v<1.02) {
                vec2 at=vec2(mod(surface.uv.x,size.x*skyRepeats),surface.uv.y);
                vec3 lit=deepCityFacade(facade,at,layer==0?.64:.15,surface.window,cloudCover,rise);
                facade=mix(lit,facade,smoothstep(.88,1.02,v));
            }
            color.rgb=skyCompositeOver(color.rgb,SkyLayerSample(facade,surface.coverage));
        }
    } else if(foregroundMask>0.0) {
        coronaVisibility*=1.0-clamp(foregroundMask,0.0,1.0);
        if(deepCity&&v<1.02) {
            vec2 at=vec2(mod(uv.x,size.x*4.0),uv.y);
            vec3 facade=deepCityFacade(foreground,at,artworkData.x,artworkData.y,
                                       cloudCover,rise);
            foreground=mix(facade,foreground,smoothstep(.88,1.02,v));
        }
        color.rgb=skyCompositeOver(color.rgb,SkyLayerSample(foreground,foregroundMask));
    }
    vec3 independentArchitectureLight=vec3(0.0);
    vec3 architectureOptical=vec3(0.0);
    if(dystopian.x>0.0&&c.effects.z==0.0) {
        float footprint=opticalExtraction&&dystopianPass.y>.5?dystopianFootprint*.5:dystopianFootprint;
        DystopianSample architecture=dystopianScene(ray,angle,rise,footprint,atmosphereZenith.w>0.0?atmosphereHorizon.rgb:vec3(.30,.25,.20));
        if(opticalExtraction&&!broadExtraction&&dystopianOptions.x>0.5) {
            vec3 mood=dystopianPass.y>.5?vec3(1.0):c.mood.x*c.mood.yzw;
            architectureOptical=architecture.emission*mood;
        }
        // The original sky grade is left intact; only background scenery is replaced.
        coronaVisibility*=1.0-clamp(architecture.coverage,0.0,1.0);
        if(int(dystopian.x)==7) {
            // Only a graded horizon, not a replacement cloud/sky texture.
            float grade=(1.0-smoothstep(.04,.86,rise))*.30;
            color.rgb=mix(color.rgb,color.rgb*vec3(1.12,.56,.49)+vec3(.12,.014,.006),grade);
        }
        color.rgb=color.rgb*(1.0-architecture.coverage)+architecture.color;
        if(dystopianPass.y>.5)independentArchitectureLight=architecture.emission;
        else color.rgb+=architecture.emission;
    }
    // Far rain: weather.cpp drops rain only in the map's open sectors near
    // the eye, and the sky (ceilings and the band over lower neighbors
    // included) hides everything past it, so the rain would end at the
    // courtyard walls and the sky ceiling. Past them it falls on in the sky
    // itself: two sheets of streaks one Doom pixel wide, about 900 and 1800
    // units out, world-anchored like the sky, falling at the rain's speed
    // and slanted by its wind, stepping at the tic rate. Pale, the far sheet
    // fainter, fading out toward the zenith.
    if(c.weather.x>0.0) {
        float pixel=160.0*c.projection.x; // Doom pixels per radian
        float tic=floor(c.fog.w*35.0)/35.0;
        vec2 across=vec2(-sin(angle),cos(angle));
        float slant=dot(c.weather.yz,across)/520.0;
        float drops=0.0;
        for(int layer=0;layer<2;++layer) {
            float far=layer==0?900.0:1800.0;
            vec2 cellAt=floor(vec2(angle,rise)*pixel);
            float column=floor(cellAt.x+slant*cellAt.y+0.5)+float(layer)*7919.0;
            float seed=fract(sin(column*12.9898+float(layer)*78.233)*43758.5453);
            if(seed>=0.45*c.weather.x) continue;
            float period=36.0+28.0*fract(seed*91.7),streak=3.0+4.0*fract(seed*37.1);
            float along=cellAt.y+520.0/far*pixel*tic+seed*period*11.0;
            if(mod(along,period)<streak) drops=max(drops,layer==0?0.42:0.22);
        }
        drops*=1.0-smoothstep(0.9,1.8,rise);
        // Existing lightning briefly catches droplets at the horizon.
        // Does not brighten indoor/world surfaces or change thunder timing.
        drops*=1.0+0.30*clamp(stormFlash,0.0,0.7);
        color.rgb=mix(color.rgb,max(color.rgb*1.5,low*1.3+0.05),drops);
    }
    // E3: distant crimson droplets beyond the map's sky boundary. This is
    // purely the sky color; it never invokes water rain or wet-surface code.
    if(bloodHell&&c.effects.z==0.0) {
        float tic=floor(c.fog.w*35.0)/35.0;
        vec2 cellAt=floor(vec2(angle,rise)*(160.0*c.projection.x));
        float column=cellAt.x+floor(cellAt.y*.055);
        float seed=fract(sin(column*12.9898+37.719)*43758.5453);
        if(seed<.32) {
            float along=cellAt.y+tic*(36.0+seed*18.0)+seed*197.0;
            float period=44.0+21.0*seed;
            float drop=1.0-step(3.8+seed*3.0,mod(along,period));
            drop*=(1.0-smoothstep(.85,1.65,rise));
            color.rgb=mix(color.rgb,vec3(.57,.075,.105),.36*drop);
        }
    }
    // An episode whose outdoors lie dark (Game_Mood) dims its sky with them,
    // and its hour can tint it.
    color.rgb*=c.mood.x*c.mood.yzw;
    color.rgb+=independentArchitectureLight;
    // Inferno's smoky horizon tint preserves authored WAD art while making
    // the air read dry and volcanic; independent of rain and Immersive Sky.
    if(inferno&&int(dystopian.x)!=7) {
        float band=(1.0-smoothstep(-0.08,0.55,ray.z))*0.22;
        color.rgb=mix(color.rgb,vec3(0.31,0.10,0.065)*min(c.mood.x,1.0),band);
    } else if(bloodHell&&!mountains&&int(dystopian.x)!=7) {
        // E3: a cold blood-grey horizon veil over the existing skull sky art.
        float band=(1.0-smoothstep(-.16,.80,ray.z))*.58;
        color.rgb=mix(color.rgb,vec3(.31,.17,.23)*min(c.mood.x,1.0),band);
    } else if(deimos) {
        // D2.1: a cold, opaque-looking whiteout over the far horizon.
        // c.haze.w is already gated by the user's Fog setting; this affects
        // sky pixels only, not sealed indoor geometry or baked lighting.
        float snow=clamp(c.haze.w,0.0,1.0);
        // Match near-field frost visibility to the corresponding world-space
        // extinction: Heavy/Whiteout bleach the horizon, Light stays readable.
        float band=(1.0-smoothstep(-0.18,0.83,ray.z))*(0.11+0.80*snow);
        vec3 frost=vec3(0.43,0.47,0.58)*min(c.mood.x,1.0);
        color.rgb=mix(color.rgb,frost,band);
        float bleach=(1.0-smoothstep(0.18,0.98,ray.z))*(0.06+0.27*snow);
        float gray=dot(color.rgb,vec3(0.299,0.587,0.114));
        color.rgb=mix(color.rgb,vec3(gray)*vec3(0.94,0.99,1.08),bleach);
    }
    // Use the same broad volcanic forward lobe as the world aerosol veil.
    // This is not another light source and does not change eclipse position,
    // core, or the baked visibility. Clouds soften the sky-only halo.
    // Keep the halo behind skyline/foreground and outside the dark eclipse disc.
    if((inferno||bloodHell)&&c.haze.w>0.0&&c.sun.w>0.0&&foregroundMask<1.0&&!obscured) {
        float cosine=dot(ray,skySunDirection());
        float outer=1.0;
        if(eclipse) {
            float chord2=2.0-2.0*dot(ray,bloodEclipseCenter(eclipseRidge>0.0));
            outer=smoothstep(0.131*0.131,0.155*0.155,chord2);
        }
        color.rgb+=c.sun.rgb*eclipseForwardScatter(cosine,c.sun.w,c.eclipseLight)*
            (0.35*c.haze.w*(1.0-foregroundMask)*(1.0-0.65*clamp(cloudCover,0.0,1.0))*outer);
    }
    // Brief diffuse electrical illumination of the visible sky only.
    // No full-screen flash: underground rooms and closed ceilings stay dark.
    if(stormFlash>0.0&&!deepStorm) {
        float pulse=clamp(stormFlash,0.0,0.75);
        vec3 diffuse=crimson?vec3(0.85,0.23,0.14):
                     coldElectrical?vec3(0.73,0.86,1.01):vec3(0.60,0.72,0.96);
        color.rgb=mix(color.rgb,max(color.rgb,diffuse),pulse);
    }
    // Preserve the far-sky extinction; only integrate local light up to
    // the actual sky-surface depth when a sky polygon seals the geometry.
    float airDistance=2000.0;
#ifdef SURFACE
    airDistance=min(airDistance,length(vWorld-c.eye.xyz));
#endif
    vec4 fog=fogAlong(c.eye.xyz+ray*2000.0,true,opticalExtraction?0.0:airDistance);
    if(lensExtraction) {
        // Disc only, using exactly the composed sky/cloud/HD-scene mask.
        // Negative alpha distinguishes celestial coverage from fixture depth.
        float disc=smoothstep(cos(.024),cos(.016),dot(ray,skySunDirection()));
        bool visible=!eclipse&&!(useAtmosphere&&celestialOptions.y>0.0);
        float visibility=visible?disc*clamp(coronaVisibility,0.0,1.0)*
            (1.0-skyLunarShare())*clamp(c.fx2.w,0.0,1.0)*fog.a:0.0;
        outColor=visibility>0.0?vec4(max(c.sun.rgb,vec3(0.0))*visibility,-1.0):vec4(0.0);
        return;
    }
    if(solarExtraction) {
        // The visible solar disc is suppressed by the same Moon/Mars and
        // eclipse rules as skyVisibleSun; scenery and clouds mask extraction.
        bool solarVisible=!eclipse&&!(useAtmosphere&&celestialOptions.y>0.0);
        vec3 solarMeter=vec3(0.0),broadRadiance=vec3(0.0);
        if(solarVisible)solarMeter=solarOpticalRadiance(ray,clamp(coronaVisibility,0.0,1.0),broadRadiance);
        vec3 signal=broadExtraction?broadRadiance:solarMeter;
        // Isolated alpha channel is metered for veiling luminance. Do not
        // let architecture, fire, lamps or weapon glow enter this channel.
        float veil=dot(max(solarMeter*fog.a*c.fx.x,vec3(0.0)),vec3(.2126,.7152,.0722));
        if(!broadExtraction)signal+=architectureOptical*.8;
        outColor=vec4(max(signal*fog.a*c.fx.x,vec3(0.0)),veil);return;
    }
    if(eclipseExtraction) {
        // Extract only source radiance, not the graded sky, cloud light,
        // lightning or additive fog. Use the same terrain/cloud layers and
        // actual depth-tested sky surfaces as the visible compositor.
        float weight=dystopianPass.x>2.5?.23:.38;
        // In broad glow, favor radiance outside the immediate rim to reduce
        // filling of the dark disc by the mip chain.
        if(dystopianPass.x>2.5) {
            float chord=sqrt(max(0.0,2.0-2.0*dot(ray,bloodEclipseCenter(eclipseRidge>0.0))));
            weight*=mix(.30,1.0,smoothstep(.132,.18,chord));
        }
        vec3 signal=corona.light*clamp(coronaVisibility,0.0,1.0)*fog.a*c.fx.x*weight;
        if(dystopianPass.x<2.5)signal+=architectureOptical*fog.a*c.fx.x*.8;
        outColor=vec4(max(signal,vec3(0)),0.0);return;
    }
    color.rgb=(color.rgb*fog.a+fog.rgb)*c.fx.x;
    // Mirror pass (world.frag): the sky is far, but stays a faint reflection.
    color.a=(c.water.z==0.0&&c.water.w>0.0)?0.35:1.0;
    outColor=color;
}
