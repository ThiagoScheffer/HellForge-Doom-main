// Deimos HD: reference-relative relighting and independent authored depth.
// Distant plates have intentionally smaller atlas rects than source rects.
#include "deimos_hd_art.generated.glsl"
float deimosHDRadius(int i,int quality) {
    float r=deimosRadii[i];
    if(quality==1)return r>=36000.0?100000.0:8000.0;
    if(quality==2)return r>=72000.0?100000.0:r>=24000.0?36000.0:r;
    return r;
}
vec2 deimosHDPoint(vec2 direction) {
    // Same tested 90-degree mirrored mapping as Phobos, no vertical tilt.
    float t=fract(-direction.x/skyTurns*2.0+.25)*2.0;
    return vec2(1.0-abs(t-1.0),.59-direction.y*1.05)*deimosSourceSize;
}
DystopianSample deimosHDScene(float angle,float rise,float footprint,float haze,vec3 eyeBasis,int quality,vec3 weatherAir) {
    DystopianSample scene=DystopianSample(vec3(0),vec3(0),0.0);
    haze*=clamp(dystopianPass.z,0.0,2.0);
    float ambient=clamp(c.mood.x,0.0,1.4);
    float night=1.0-smoothstep(.20,.77,ambient);
    float daylight=clamp(c.sun.w,0.0,1.0);
    float storm=clamp(c.weather.x,0.0,1.0);
    vec3 air=mix(vec3(.27,.39,.50),weatherAir,.25+.25*storm);
    air=mix(air,vec3(.115,.17,.24),night*.60);
    float veil=(1.0-smoothstep(.0,.42,rise))*min(.28,.10*haze);
    scene=DystopianSample(air*veil,vec3(0),veil);
    float power=dystopianOptions.x>.5?(dystopian.w<.5?1.08:dystopian.w<1.5?.90:dystopian.w<2.5?.38:0.0):0.0;
    float time=dystopianOptions.z>.5?c.fog.w:0.0;
    float baseLOD=log2(max(1.0,max(footprint,.00001)*max(deimosSourceSize.x/(skyTurns*.25),deimosSourceSize.y*1.05)))+float(3-quality)*.65;
    // Ground apron samples a fully opaque, unlit area of the near regolith.
    // It is behind every plate and covers downward/disoccluded rays.
    int nearIndex=deimosPlateCount-1;
    vec2 groundDir=skyShellDirection(angle,rise,eyeBasis,deimosHDRadius(nearIndex,quality));
    vec2 groundPoint=deimosHDPoint(groundDir);
    float apron=smoothstep(510.0,640.0,groundPoint.y);
    if(apron>0.0){
        vec2 tile=1.0-abs(fract(vec2(groundPoint.x,groundPoint.y)/vec2(640.0,120.0))*2.0-1.0);
        vec2 samplePoint=vec2(1250.0,654.0)+tile*vec2(315.0,55.0);
        vec4 src=deimosSourceRect[nearIndex],at=deimosAtlasRect[nearIndex];
        vec2 uv=(at.xy+(samplePoint-src.xy)*at.zw/src.zw)/deimosAtlasSize;
        vec3 rock=textureLod(dystopianColorAtlas,uv,clamp(baseLOD,0.0,3.5)).rgb;
        float shade=mix(.94,.70,smoothstep(deimosSourceSize.y-15.0,deimosSourceSize.y+145.0,groundPoint.y));
        scene=dystopianOver(scene,DystopianSample(rock*apron*shade,vec3(0),apron));
    }
    for(int i=0;i<deimosPlateCount;++i) {
        vec2 direction=skyShellDirection(angle,rise,eyeBasis,deimosHDRadius(i,quality));
        vec2 p=deimosHDPoint(direction);
        // Avoid stretched edges when looking below the authored panorama.
        float fade=1.0;
        if(i==nearIndex&&p.y>=deimosSourceSize.y){
            float excess=p.y-deimosSourceSize.y;
            fade=1.0-smoothstep(12.0,120.0,excess);
            if(fade<=0.0)continue;
            p.y=deimosSourceSize.y-.5-55.0*(1.0-abs(fract(excess/110.0)*2.0-1.0));
        }
        vec4 src=deimosSourceRect[i],at=deimosAtlasRect[i];vec2 local=p-src.xy;
        if(any(lessThan(local,vec2(-6.0)))||any(greaterThanEqual(local,src.zw+vec2(6.0))))continue;
        bool inside=all(greaterThanEqual(local,vec2(0)))&&all(lessThan(local,src.zw));
        vec2 scale=at.zw/src.zw;
        float lod=clamp(baseLOD+log2(min(scale.x,scale.y)),0.0,3.5);
        vec2 uv=(at.xy+clamp(local*scale,vec2(.5),at.zw-vec2(.5)))/deimosAtlasSize;
        vec4 surface=inside?textureLod(dystopianColorAtlas,uv,lod):vec4(0);
        vec4 material=textureLod(dystopianEmissionAtlas,uv,lod);
        float a=surface.a*fade;
        vec3 m=clamp(material.rgb/max(surface.a,.0001),0.0,1.0);
        float response=clamp(material.a/max(surface.a,.0001),0.0,1.0);
        float weight=m.r+m.g+m.b;
        vec3 radiance=surface.rgb*fade*min(.97,weight);
        vec3 base=surface.rgb*fade-radiance;
        vec3 solarTint=mix(vec3(1.0),clamp(c.sun.rgb,vec3(.25),vec3(1.2)),.22*daylight*response);
        base*=mix(.92,1.13,daylight*response)*solarTint;
        float beacon=1.0,warm=1.0;
        if(dystopianOptions.z>.5){
            // Per-plate phase remains fixed as the camera moves; steady cyan LEDs.
            float phase=float(i)*.137;
            float b=fract(time*.72+phase);
            beacon=mix(.10,1.0,smoothstep(.20,.36,b)*(1.0-smoothstep(.70,.83,b)));
            warm=.97+.035*sin(time*.81+float(i)*2.17);
        }
        float circuit=dot(m,vec3(warm,1.0,beacon))/max(weight,.0001);
        float tau=.025+.72*pow(clamp(deimosRadii[i]/144000.0,0.0,1.0),.58);
        float transmission=exp(-tau*haze);
        vec3 emission=radiance*power*circuit*mix(.92,1.45,night)*transmission;
        scene=dystopianOver(scene,DystopianSample(base*transmission+air*a*(1.0-transmission),emission,a));
        if(quality>=2&&haze>0.0&&power>0.0){
            vec3 soft=textureLod(dystopianEmissionAtlas,uv,min(4.0,lod+2.5)).rgb;
            float edge=1.0-smoothstep(0.0,6.0,length(local-clamp(local,vec2(0),src.zw)));
            vec3 halo=max(soft-material.rgb*.40,vec3(0))*vec3(warm,1.0,beacon);
            vec3 spill=halo.r*vec3(1.0,.54,.15)+halo.g*vec3(.12,.75,.96)+halo.b*vec3(1.0,.12,.045);
            scene.color+=spill*(edge*fade*power*transmission*min(haze,2.0)*mix(.12,.42,night)/max(ambient,.24));
        }
    }
    return scene;
}
