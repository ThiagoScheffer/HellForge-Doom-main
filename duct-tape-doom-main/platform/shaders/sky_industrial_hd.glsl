// Industrial HD: reference-relative relighting and independent authored depth.
// Distant plates have intentionally smaller atlas rects than source rects.
#include "industrial_hd_art.generated.glsl"
float industrialHDRadius(int i,int quality) {
    float r=industrialRadii[i];
    if(quality==1)return r>=36000.0?100000.0:8000.0;
    if(quality==2)return r>=72000.0?100000.0:r>=24000.0?36000.0:r;
    return r;
}
vec2 industrialHDPoint(vec2 direction) {
    // Match the panoramic artwork proportions and leave room for live plumes.
    float t=fract(-direction.x/skyTurns*2.0+.25)*2.0;
    return vec2(1.0-abs(t-1.0),.59-direction.y*1.65)*industrialSourceSize;
}
DystopianSample industrialPlumes(vec2 p,float angle,float time,float haze,vec3 air) {
    DystopianSample smoke=DystopianSample(vec3(0),vec3(0),0.0);
    // Smoke remains independent of the light toggle, but not of power state.
    float activity=dystopian.w<.5?1.0:dystopian.w<1.5?.42:dystopian.w<2.5?.17:0.0;
    if(activity<=0.0)return smoke;
    float mirror=fract(-angle/skyTurns*2.0+.25)*2.0<1.0?1.0:-1.0;
    float wind=dystopianOptions.z>.5?clamp(dot(c.weather.yz,vec2(-sin(angle),cos(angle)))/63.0,-1.5,1.5)*mirror:0.0;
    for(int j=0;j<4;++j) {
        vec4 g=industrialSmokeGeometry[j],m=industrialSmokeMotion[j];
        vec2 local=vec2(p.x-g.x,g.y-p.y+6.0);
        if(local.y<0.0||local.y>g.w||abs(local.x)>g.z*3.0)continue;
        SkyFireSource source;
        source.anchor=vec4(0);source.flame=vec4(0);source.illumination=vec4(0);
        float phase=fract(.371+float(j)*.219);
        float pulse=dystopian.w>=.5?.76+.24*sin(time*.31+phase*skyTurns):1.0;
        source.smoke=vec4(g.z,g.w,m.x*activity*pulse,m.y);
        source.motion=vec4(m.z,m.w,phase,0.0);
        float density=skySmokeDensity(source,local,time,wind);
        float height=clamp(local.y/g.w,0.0,1.0);
        vec3 tint=j<2?vec3(.65,.66,.60):vec3(.10,.115,.105);
        tint=mix(tint,air,clamp(height*.40+haze*.09,0.0,.75));
        // c.mood is applied by the existing sky compositor; retain original
        // smoke contrast. No visible flame at normal steam/exhaust outlets.
        smoke=dystopianOver(smoke,DystopianSample(tint*density,vec3(0),density));
    }
    return smoke;
}
DystopianSample industrialHDScene(float angle,float rise,float footprint,float haze,vec3 eyeBasis,int quality,vec3 weatherAir) {
    DystopianSample scene=DystopianSample(vec3(0),vec3(0),0.0);
    haze*=clamp(dystopianPass.z,0.0,2.0);
    float ambient=clamp(c.mood.x,0.0,1.4);
    float night=1.0-smoothstep(.20,.77,ambient);
    float daylight=clamp(c.sun.w,0.0,1.0);
    float storm=clamp(c.weather.x,0.0,1.0);
    vec3 air=mix(vec3(.31,.34,.26),weatherAir,.25+.25*storm);
    air=mix(air,vec3(.095,.115,.085),night*.60);
    float veil=(1.0-smoothstep(.0,.42,rise))*min(.28,.10*haze);
    scene=DystopianSample(air*veil,vec3(0),veil);
    float power=dystopianOptions.x>.5?(dystopian.w<.5?1.08:dystopian.w<1.5?.90:dystopian.w<2.5?.38:0.0):0.0;
    float time=dystopianOptions.z>.5?c.fog.w:0.0;
    float baseLOD=log2(max(1.0,max(footprint,.00001)*max(industrialSourceSize.x/(skyTurns*.25),industrialSourceSize.y*1.65)))+float(3-quality)*.65;
    // Textured wall/ground apron supports downward views.
    // It is behind every plate and covers downward/disoccluded rays.
    int nearIndex=industrialPlateCount-1;
    vec2 groundDir=skyShellDirection(angle,rise,eyeBasis,industrialHDRadius(nearIndex,quality));
    vec2 groundPoint=industrialHDPoint(groundDir);
    float apron=smoothstep(580.0,700.0,groundPoint.y);
    if(apron>0.0){
        vec2 tile=1.0-abs(fract(vec2(groundPoint.x,groundPoint.y)/vec2(640.0,120.0))*2.0-1.0);
        vec2 samplePoint=vec2(1040.0,674.0)+tile*vec2(30.0,23.0);
        vec4 src=industrialSourceRect[nearIndex],at=industrialAtlasRect[nearIndex];
        vec2 uv=(at.xy+(samplePoint-src.xy)*at.zw/src.zw)/industrialAtlasSize;
        vec3 rock=mix(vec3(.075,.076,.061),textureLod(dystopianColorAtlas,uv,clamp(baseLOD+1.5,0.0,4.0)).rgb,.36);
        float shade=mix(.94,.70,smoothstep(industrialSourceSize.y-15.0,industrialSourceSize.y+145.0,groundPoint.y));
        scene=dystopianOver(scene,DystopianSample(rock*apron*shade,vec3(0),apron));
    }
    for(int i=0;i<industrialPlateCount;++i) {
        vec2 direction=skyShellDirection(angle,rise,eyeBasis,industrialHDRadius(i,quality));
        vec2 p=industrialHDPoint(direction);
        // Draw exhaust above distant scenery but behind the parent structures.
        if(i==2)scene=dystopianOver(scene,industrialPlumes(p,direction.x,time,haze,air));
        // The authored foreground's entire bottom strip is opaque. Extend
        // its last 8 texels seamlessly, then fade to neutral mottled ground.
        // Never fade a visible wall into distant roofs or mirror a whole pipe.
        float fade=1.0, groundFade=0.0, groundEmission=1.0;
        if(i==nearIndex) {
            p.x=clamp(p.x,.5,industrialSourceSize.x-.5);
            if(p.y>=industrialSourceSize.y) {
                float excess=p.y-industrialSourceSize.y;
                groundFade=smoothstep(0.0,65.0,excess);
                groundEmission=1.0-smoothstep(0.0,32.0,excess);
                p.y=industrialSourceSize.y-.5-8.0*(1.0-abs(fract(excess/16.0)*2.0-1.0));
            }
        }
        vec4 src=industrialSourceRect[i],at=industrialAtlasRect[i];vec2 local=p-src.xy;
        if(any(lessThan(local,vec2(-6.0)))||any(greaterThanEqual(local,src.zw+vec2(6.0))))continue;
        bool inside=all(greaterThanEqual(local,vec2(0)))&&all(lessThan(local,src.zw));
        vec2 scale=at.zw/src.zw;
        float lod=clamp(baseLOD+log2(min(scale.x,scale.y)),0.0,3.5);
        vec2 uv=(at.xy+clamp(local*scale,vec2(.5),at.zw-vec2(.5)))/industrialAtlasSize;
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
        if(groundFade>0.0) {
            float grain=.74+.13*sin(direction.x*431.0+direction.y*193.0)+.11*sin(direction.x*881.0-direction.y*307.0);
            base=mix(base,vec3(.052,.043,.030)*grain*a,groundFade);
        }
        float beacon=1.0,warm=1.0;
        if(dystopianOptions.z>.5){
            // Per-plate phase remains fixed as the camera moves; steady cyan LEDs.
            float phase=float(i)*.137;
            float b=fract(time*.72+phase);
            beacon=mix(.10,1.0,smoothstep(.20,.36,b)*(1.0-smoothstep(.70,.83,b)));
            warm=.97+.035*sin(time*.81+float(i)*2.17);
        }
        float circuit=dot(m,vec3(warm,1.0,beacon))/max(weight,.0001);
        float tau=.025+.90*pow(clamp(industrialRadii[i]/144000.0,0.0,1.0),.58);
        float transmission=exp(-tau*haze);
        vec3 emission=radiance*power*circuit*mix(.92,1.45,night)*transmission*groundEmission;
        scene=dystopianOver(scene,DystopianSample(base*transmission+air*a*(1.0-transmission),emission,a));
        if(quality>=2&&haze>0.0&&power>0.0){
            vec3 soft=textureLod(dystopianEmissionAtlas,uv,min(4.0,lod+2.5)).rgb;
            float edge=1.0-smoothstep(0.0,6.0,length(local-clamp(local,vec2(0),src.zw)));
            vec3 halo=max(soft-material.rgb*.40,vec3(0))*vec3(warm,1.0,beacon);
            vec3 spill=halo.r*vec3(1.0,.54,.15)+halo.g*vec3(.10,.85,.89)+halo.b*vec3(1.0,.12,.045);
            scene.color+=spill*(edge*fade*power*transmission*groundEmission*min(haze,2.0)*mix(.12,.42,night)/max(ambient,.24));
        }
    }
    return scene;
}
