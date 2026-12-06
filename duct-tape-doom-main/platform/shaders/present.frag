#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
layout(set=2,binding=0) uniform sampler2D image;
layout(set=2,binding=1) uniform sampler2D bloom;
layout(set=2,binding=2) uniform sampler2D hud;
layout(set=2,binding=3) uniform sampler3D paletteLUT;
layout(std140,set=3,binding=0) uniform HudRect { vec4 hudRect; vec4 hudDock; };
layout(std140,set=3,binding=1) uniform Camera CAMERA_BLOCK c;
layout(set=2,binding=4) uniform sampler2D photoDepth;
layout(set=2,binding=5) uniform sampler2D visorAtlas;
#ifdef OPTICAL_GLOW
layout(set=2,binding=6) uniform sampler2D opticalGlow;
layout(set=2,binding=7) uniform sampler2D lensVisibility;
#else
layout(set=2,binding=6) uniform sampler2D lensVisibility;
#endif
layout(std140,set=3,binding=2) uniform Photo {
    vec4 photo;
    vec4 shutter; // Photo flash, Bloom intensity, Glow intensity, reserved.
    vec4 chromatic; // Displacement at 1080p, coverage (0-1), outer radius, reserved.
    vec4 sceneRect; // Active viewport bounds in image pixels.
    vec4 overlayRects[3];
    vec4 visor;
    vec4 visorFilm;
    vec4 visorLiquid; // quality+1 (0=Classic), refraction, BCONT, runoff
    vec4 visorWetState; // time, last liquid supply, death fractures, death blood
    vec4 visorStainPos[4];
    vec4 visorStainData[4];
    vec4 lensConfig; // style, streak, ghost, maximum visible artificial sources
    vec4 lensSources[13]; // viewport UV, gain, celestial flag
};
layout(location=0) out vec4 outColor;
#include "visor.glsl"
#include "lens_flare.glsl"
float photoZ(vec2 uv){float d=textureLod(photoDepth,uv,0).r;return c.projection.z*c.projection.w/(c.projection.w-d*(c.projection.w-c.projection.z));}
float hudCoverage(vec2 screenUV) {
    // hudTexture is a 320x600 atlas: base HUD = top third, docked
    // widescreen HUD = middle third, speedrun = bottom third. Match the
    // first two layers exactly to drawOverlays(). Reading
    // halves instead produces displaced negative HUD imprints in bloom.
    vec2 uv=(screenUV-hudRect.xy)/hudRect.zw;
    float coverage=all(greaterThanEqual(uv,vec2(0)))&&all(lessThanEqual(uv,vec2(1)))?textureLod(hud,vec2(uv.x,uv.y/3.0),0.0).a:0.0;
    for(int group=0;group<3;++group) {
        float shift=hudDock.x*(group==0?-hudRect.x:group==2?1.0-hudRect.x-hudRect.z:0.0);
        vec2 panel=(screenUV-hudRect.xy-vec2(shift,0))/hudRect.zw;
        float leftEdge=mix(136.0,105.0,hudDock.y)/320.0;
        float rightEdge=mix(202.0,215.0,hudDock.y)/320.0;
        float lo=group==0?0.0:group==1?leftEdge:rightEdge;
        float hi=group==0?leftEdge:group==1?rightEdge:1.0;
        if(panel.x>=lo&&panel.x<hi&&panel.y>=0.0&&panel.y<=1.0)
            coverage=max(coverage,textureLod(hud,vec2(panel.x,(1.0+panel.y)/3.0),0.0).a);
    }
    return coverage;
}
bool coversOverlay(vec2 pixel) {
    for(int i=0;i<3;++i) {
        vec4 rect=overlayRects[i];
        if(rect.z>rect.x&&rect.w>rect.y&&
           all(greaterThanEqual(pixel,rect.xy-0.5))&&all(lessThanEqual(pixel,rect.zw+0.5)))
            return true;
    }
    return false;
}
vec3 applyChromaticAberration(vec2 screenUV,vec2 sceneUV,vec3 original,float coverage) {
    vec2 size=vec2(textureSize(image,0));
    vec2 extent=sceneRect.zw-sceneRect.xy;
    if(any(lessThan(extent,vec2(1.0))))return original;
    vec2 screenPixel=screenUV*size;
    if(any(lessThan(screenPixel,sceneRect.xy))||any(greaterThanEqual(screenPixel,sceneRect.zw)))
        return original;

    vec2 halfExtent=extent*0.5;
    vec2 pixelFromCenter=screenPixel-sceneRect.xy-halfExtent;
    float distanceFromCenter=length(pixelFromCenter);
    float radius=distanceFromCenter/length(halfExtent);
    float innerRadius=mix(0.92,0.0,chromatic.y);
    float edge=smoothstep(innerRadius,chromatic.z,radius);
    if(edge<=0.0||coverage>0.0)return original;

    vec2 direction=pixelFromCenter/max(distanceFromCenter,0.0001);
    vec2 offset=direction*(chromatic.x*extent.y/1080.0)*edge;
    vec2 scenePixel=sceneUV*size;
    if(any(lessThan(scenePixel,sceneRect.xy))||any(greaterThanEqual(scenePixel,sceneRect.zw)))
        return original;
    vec2 low=sceneRect.xy+0.5,high=sceneRect.zw-0.5;
    vec2 red=clamp(scenePixel+offset,low,high);
    vec2 blue=clamp(scenePixel-offset,low,high);

    // Overlays share the scene image. Guard the destination and shifted taps.
    if(visorFilm.w<=0.5&&(coversOverlay(screenPixel)||coversOverlay(red)||coversOverlay(blue)))
        return original;
    if(visorFilm.w<=0.5&&((coverage<0.0&&hudCoverage(screenUV)>0.0)||
       hudCoverage(red/size)>0.0||hudCoverage(blue/size)>0.0))
        return original;
    return vec3(textureLod(image,red/size,0.0).r,original.g,textureLod(image,blue/size,0.0).b);
}
// Each optical channel meters its own mip chain. The user's other optical
// slider must not alter this channel's suppression or sample selection.
float opticalLastMip(sampler2D signal) {
    return float(max(textureQueryLevels(signal)-1,0));
}
float opticalSuppression(sampler2D signal,float last,float limit,out float solarMean) {
    vec4 measured=textureLod(signal,vec2(0.5),last);
    solarMean=max(measured.a,0.0);
    vec3 mean=max(measured.rgb,vec3(0.0));
    float most=max(mean.r,max(mean.g,mean.b));
    return most>limit?pow(limit/most,0.75):1.0;
}
vec3 bloomSignal(vec2 uv,out float solarMean) {
    float last=opticalLastMip(bloom);
    vec3 local=textureLod(bloom,uv,0.0).rgb;
    // Legacy retains its original blur and gain. Selective gets a second,
    // softer scale from the mip chain already generated for metering.
    float air=clamp(c.atmosphericLight.y,0.0,1.8);
    if(c.materials.y>=1.5)
        return max(local,vec3(0.0))*(0.8*shutter.y)*opticalSuppression(bloom,last,0.08,solarMean);
    vec3 shoulder=textureLod(bloom,uv,min(1.5+air*0.48,last)).rgb;
    return max(mix(local,shoulder,0.30+air*0.12),vec3(0.0))*(1.20*shutter.y*(1.0+0.30*air))*
           opticalSuppression(bloom,last,0.10,solarMean);
}
#ifdef OPTICAL_GLOW
vec3 broadGlowSignal(vec2 uv,out float solarMean) {
    float last=opticalLastMip(opticalGlow);
    float air=clamp(c.atmosphericLight.y,0.0,1.8);
    vec3 nearGlow=textureLod(opticalGlow,uv,min(2.0+air*0.55,last)).rgb;
    vec3 farGlow=textureLod(opticalGlow,uv,min(3.0+air*0.65,last)).rgb;
    return max(nearGlow*0.65+farGlow*0.35,vec3(0.0))*(1.35*shutter.z*(1.0+air))*
           opticalSuppression(opticalGlow,last,0.06,solarMean);
}
#endif
float solarVeilStrength(float meter,float coverage) {
    return min(.42,1.0-exp(-12.0*max(meter,0.0)))*(1.0-clamp(coverage,0.0,1.0));
}
void main() {
    vec2 sceneUV=vUV;
    vec2 size=vec2(textureSize(image,0));
    vec2 extent=sceneRect.zw-sceneRect.xy,halfExtent=extent*.5;
    vec2 pixel=vUV*size,center=sceneRect.xy+halfExtent;
    bool glass=visorFilm.w>.5&&photo.x<=.5&&all(greaterThan(extent,vec2(1.0)))&&
        all(greaterThanEqual(pixel,sceneRect.xy))&&all(lessThan(pixel,sceneRect.zw));
    vec2 q=vec2(0),rain=vec2(0);vec4 liquid=vec4(0);float radius2=0.0;
    if(glass) {
        q=visorCoords(pixel,center,halfExtent);radius2=visorRadius2(q,halfExtent);
        float t=clamp((radius2-.16)/.84,0.0,1.0);
        vec2 samplePixel=center+(pixel-center)*(1.0-visor.x*t*t);
        float aimSafe=smoothstep(.12,.30,radius2);
        if(visorLiquid.x>.5) {
            liquid=visorLiquidRain(q,extent,visor.z,visorWetState.x,visorWetState.y,int(visorLiquid.x+.5));
            samplePixel+=liquid.xy*(5.0*extent.y/1080.0)*visorLiquid.y*aimSafe;
        } else {
            rain=visorRain(q,halfExtent,visor.z,visorFilm.x);
            samplePixel.x+=rain.y*2.5*extent.y/1080.0*aimSafe*clamp(visorLiquid.y/.65,0.0,1.54);
        }
        if(visor.x>0.0||visor.z>0.0)sceneUV=clamp(samplePixel,sceneRect.xy+.5,sceneRect.zw-.5)/size;
    }
    vec4 color=textureLod(image,sceneUV,0.0);
    if(photo.x>0.5&&photo.y>0.0){
        float z=photoZ(vUV),coc=clamp(abs(z-photo.z)/max(z,1.0)*photo.y*5.0,0.0,12.0);
        vec3 sum=color.rgb;float total=1.0;
        for(int i=0;i<24;++i){float a=float(i)*2.399963,r=sqrt((float(i)+.5)/24.0);
            vec2 uv=clamp(vUV+vec2(cos(a),sin(a))*r*coc/vec2(textureSize(image,0)),vec2(0),vec2(1));
            float other=photoZ(uv);float w=other<z-max(8.0,photo.z*.08)?0.0:1.0;
            sum+=textureLod(image,uv,0).rgb*w;total+=w;
        }color.rgb=sum/total;
    }
    // Heat haze: hot-air volumes left 1-heat in alpha. Rows of Doom pixels
    // slide sideways by whole Doom pixels at the tic rate, like an old
    // raster wobble; samples outside the hot area (weapon, HUD) are kept.
    float heat=1.0-color.a;
    if(heat>0.01&&c.fx2.x>0.0) {
        vec2 size=vec2(textureSize(image,0));
        float row=floor(sceneUV.y*size.y/c.fx2.x),tic=floor(c.fog.w*35.0);
        float shift=round(heat*(1.4*sin(row*0.83+tic*0.61)+0.7*sin(row*0.29-tic*0.37)));
        if(shift!=0.0) {
            vec2 candidateUV=sceneUV+vec2(shift*c.fx2.x/size.x,0.0);
            if(glass)candidateUV=clamp(candidateUV*size,sceneRect.xy+.5,sceneRect.zw-.5)/size;
            vec4 moved=textureLod(image,candidateUV,0.0);
            if(moved.a<0.999) {
                color.rgb=moved.rgb;
                sceneUV=candidateUV;
            }
        }
    }
    bool bloomActive=c.materials.y>0.0;
#ifdef OPTICAL_GLOW
    float coverage=visorFilm.w>.5?0.0:hudCoverage(vUV);
#else
    float coverage=visorFilm.w>.5?0.0:(bloomActive?hudCoverage(vUV):-1.0);
#endif
    if(chromatic.x>0.0001&&photo.x<=0.5)
        color.rgb=applyChromaticAberration(vUV,sceneUV,color.rgb,coverage);
    vec3 optical=vec3(0.0);
    float solarBloom=0.0,solarGlow=0.0;
    if(bloomActive)optical=bloomSignal(glass?sceneUV:vUV,solarBloom);
#ifdef OPTICAL_GLOW
    // Glow-only aliases the bloom allocation, so never read an inactive channel.
    if(shutter.z>0.0&&(visorFilm.w>.5||!coversOverlay(vUV*vec2(textureSize(image,0)))))
        optical+=broadGlowSignal(glass?sceneUV:vUV,solarGlow);
#endif
    if(bloomActive||shutter.z>0.0) {
        // Screen-like additive diffusion leaves the original artwork intact.
        optical*=1.0-clamp(coverage,0.0,1.0);
        color.rgb=1.0-(1.0-color.rgb)*exp(-optical);
    }
    // Solar-only veiling luminance: use the already fetched optical mean,
    // never infer visibility from the gaze direction or from other lights.
    // Both optical channels may contain the same sun: take their maximum.
    if(c.equipmentVision.z>0.0&&c.effects.z==0.0) {
        float meter=max(solarBloom*shutter.y,solarGlow*shutter.z);
        if(meter>0.0&&all(greaterThanEqual(pixel,sceneRect.xy))&&all(lessThan(pixel,sceneRect.zw))&&
           (visorFilm.w>.5||!coversOverlay(pixel))) {
            float hudMask=coverage<0.0?hudCoverage(vUV):coverage;
            float veil=solarVeilStrength(meter,hudMask);
            vec3 tint=mix(vec3(1.0),c.sun.rgb/max(max(c.sun.r,c.sun.g),max(c.sun.b,.001)),.38);
            color.rgb=mix(color.rgb,tint,veil);
        }
    }
    // Source-specific optical ghosts are composited before visor glass and
    // protected instruments. This has no effect on world-lighting caches.
    if(lensConfig.w>0.0&&all(greaterThan(extent,vec2(1.0)))&&
       all(greaterThanEqual(pixel,sceneRect.xy))&&all(lessThan(pixel,sceneRect.zw))&&
       (visorFilm.w>.5||!coversOverlay(pixel))) {
        float hudMask=coverage<0.0?hudCoverage(vUV):coverage;
        if(hudMask<1.0) {
            vec2 lensUV=((glass?sceneUV:vUV)*size-sceneRect.xy)/extent;
            vec3 flare=vec3(0.0);int visibleFixtures=0;
            for(int i=0;i<13;++i) {
                vec4 source=lensSources[i];if(source.z<=0.0)continue;
                if(i>0&&visibleFixtures>=int(lensConfig.w))break;
                vec4 meter=texelFetch(lensVisibility,ivec2(i,0),0);
                if(meter.a<=0.0||max(meter.r,max(meter.g,meter.b))<=.0001)continue;
                if(i>0)++visibleFixtures;
                flare+=lensOptics(lensUV,source.xy,extent.x/extent.y,
                    meter.rgb*source.z,source.w>.5,lensConfig.xyz);
            }
            flare=min(flare,vec3(1.15))*(1.0-clamp(hudMask,0.0,1.0));
            color.rgb=1.0-(1.0-color.rgb)*exp(-flare);
        }
    }
    if(c.materials.w>0.0) color.rgb=texelFetch(paletteLUT,ivec3(round(saturate(color.rgb)*31.0)),0).rgb;
    if(glass) {
        float edge=smoothstep(.48,1.0,radius2);
        color.rgb*=1.0-visor.y*edge*.70;
        float rim=smoothstep(.87,.93,radius2)*(1.0-smoothstep(.94,.99,radius2));
        color.rgb+=vec3(.18,.28,.32)*rim*visor.y;
        // The wet track catches existing scene radiance; not a new light.
        float luma=max(color.r,max(color.g,color.b));
        float red=clamp(visorFilm.w-1.0,0.0,1.0);
        if(visorLiquid.x>.5) {
            // Refraction uses the same scene/optical UV. Dark lens edges and
            // radiance-dependent rims are applied only to actual droplets.
            color.rgb*=1.0-liquid.w*mix(.58,.70,red);
            vec3 rimTint=mix(vec3(.72,.88,1.0),vec3(.72,.12,.16),red);
            color.rgb+=rimTint*liquid.z*(.09+.57*luma);
            color.rgb=mix(color.rgb,color.rgb*vec3(.68,.22,.26),red*clamp((liquid.z+liquid.w)*.38,0.0,.45));
        } else color.rgb=mix(color.rgb,color.rgb*.84+mix(vec3(.12,.18,.21),vec3(.22,.045,.065),red)*(.25+.75*luma),rain.x*.60);
        if(visorLiquid.z>.5)color.rgb=visorBcontComposite(color.rgb,q,halfExtent);
        else {
            float stain=visorContamination(q,visor.w,visorFilm.y,visorFilm.z);
            color.rgb=mix(color.rgb,color.rgb*vec3(.36,.045,.06)+vec3(.10,.009,.014),stain);
        }
        color.rgb=hfDeathVisor(color.rgb,q,extent,visorWetState.z,visorWetState.w);
    }
    if(photo.x>0.5){
        float l=dot(color.rgb,vec3(.2126,.7152,.0722));
        if(photo.w==1.0)color.rgb=vec3(l);
        else if(photo.w==2.0)color.rgb=mix(color.rgb,vec3(l)*vec3(1.2,.96,.72),.65);
        else if(photo.w==3.0)color.rgb=color.rgb*vec3(.80,1.03,1.20);
        else if(photo.w==4.0)color.rgb=clamp((mix(vec3(l),color.rgb,1.35)-.5)*1.15+.5,0.0,1.0);
    }
    outColor=vec4(mix(color.rgb,vec3(1.0),shutter.x),1.0);
}
