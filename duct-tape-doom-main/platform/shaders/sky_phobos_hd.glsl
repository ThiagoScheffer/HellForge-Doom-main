// Approved HD Phobos art. Coordinates and projection follow Inferno.
// RGB mask channels are fractional source radiance; A is a surface response.
#include "phobos_hd_art.generated.glsl"
float phobosHDRadius(int i,int quality) {
    float r=phobosRadii[i];
    if(quality==1)return r>=36000.0?100000.0:8000.0;
    if(quality==2)return r>=72000.0?100000.0:r>=24000.0?36000.0:r>=12000.0?16000.0:r>=6000.0?8000.0:3600.0;
    return r;
}
vec2 phobosHDPoint(vec2 direction) {
    float t=fract(-direction.x/skyTurns*2.0+.25)*2.0;
    return vec2(1.0-abs(t-1.0),.59-direction.y*1.05)*phobosSourceSize;
}
DystopianSample phobosHDScene(float angle,float rise,float footprint,float haze,vec3 eyeBasis,int quality,vec3 weatherAir) {
    DystopianSample scene=DystopianSample(vec3(0),vec3(0),0.0);
    haze*=clamp(dystopianPass.z,0.0,2.0);
    // Existing global mood multiplies surfaces downstream, NOT architectural
    // emission. Use the live ambient brightness to boost practical lights at night.
    float ambient=clamp(c.mood.x,0.0,1.4);
    float night=1.0-smoothstep(.20,.77,ambient);
    float daylight=clamp(c.sun.w,0.0,1.0);
    float storm=clamp(c.weather.x,0.0,1.0);
    vec3 air=mix(vec3(.55,.285,.135),weatherAir,.40+.25*storm);
    air=mix(air,vec3(.20,.18,.19),night*.65);
    float veil=(1.0-smoothstep(.0,.43,rise))*min(.28,.10*haze);
    scene=DystopianSample(air*veil,vec3(0),veil);
    float power=dystopianOptions.x>.5?(dystopian.w<.5?1.08:dystopian.w<1.5?.90:dystopian.w<2.5?.38:0.0):0.0;
    float time=dystopianOptions.z>.5?c.fog.w:0.0;
    float lod=clamp(log2(max(1.0,max(footprint,.00001)*max(phobosSourceSize.x/(skyTurns*.25),phobosSourceSize.y*1.05)))+float(3-quality)*.65,0.0,3.5);
    // Full-width terrain underlay for disocclusion at the source lower edge.
    // Sample a verified 360x64 rectangle entirely inside the original regolith
    // plate. It is beneath all visible artwork, so approved source pixels stay
    // authoritative. Mirrored sampling avoids discontinuities at tile seams.
    int nearIndex=phobosPlateCount-1;
    vec2 groundDir=skyShellDirection(angle,rise,eyeBasis,phobosHDRadius(nearIndex,quality));
    vec2 groundPoint=phobosHDPoint(groundDir);
    float apron=smoothstep(phobosSourceSize.y-95.0,phobosSourceSize.y-35.0,groundPoint.y);
    if(apron>0.0){
        vec2 g=vec2(groundPoint.x*.75,groundPoint.y-phobosSourceSize.y);
        vec2 tile=1.0-abs(fract(g/vec2(720.0,128.0))*2.0-1.0);
        vec2 texel=vec2(1633.0,653.0)+tile*vec2(357.0,61.0);
        vec2 groundUV=(phobosAtlasRect[nearIndex].xy+texel-phobosSourceRect[nearIndex].xy)/phobosAtlasSize;
        vec3 rock=textureLod(dystopianColorAtlas,groundUV,lod).rgb;
        float shade=mix(.90,.55,smoothstep(phobosSourceSize.y-15.0,phobosSourceSize.y+145.0,groundPoint.y));
        scene=dystopianOver(scene,DystopianSample(rock*apron*shade,vec3(0),apron));
    }
    for(int i=0;i<phobosPlateCount;++i) {
        int id=phobosIds[i];float radius=phobosHDRadius(i,quality);
        vec2 direction=skyShellDirection(angle,rise,eyeBasis,radius);
        vec2 p=phobosHDPoint(direction);
        float groundDark=1.0,groundFade=0.0,groundEmission=1.0;
        if(id==15&&p.y>=phobosSourceSize.y) {
            float excess=p.y-phobosSourceSize.y;
            p.y=phobosSourceSize.y-.5-22.0*(1.0-abs(fract(excess/44.0)*2.0-1.0));
            groundDark=mix(1.0,.48,smoothstep(0.0,95.0,excess));
            groundFade=smoothstep(20.0,115.0,excess);
            groundEmission=1.0-smoothstep(0.0,50.0,excess);
        }
        // The operations tower extends beyond the original framing. Fade a
        // small extrapolated top edge into the live atmosphere, not a hard line.
        float top=1.0-groundFade;
        if(id==12&&p.y<0.0){top=smoothstep(-42.0,0.0,p.y);p.y=.5;}
        vec4 src=phobosSourceRect[i],at=phobosAtlasRect[i];vec2 local=p-src.xy;
        // Allow a narrow halo outside the crop using bounded edge coordinates.
        if(any(lessThan(local,vec2(-6.0)))||any(greaterThanEqual(local,src.zw+vec2(6.0))))continue;
        bool inside=all(greaterThanEqual(local,vec2(0)))&&all(lessThan(local,src.zw));
        vec2 uv=(at.xy+clamp(local,vec2(.5),at.zw-vec2(.5)))/phobosAtlasSize;
        vec4 surface=inside?textureLod(dystopianColorAtlas,uv,lod):vec4(0);
        vec4 material=textureLod(dystopianEmissionAtlas,uv,lod);
        float a=surface.a*top;
        vec3 m=clamp(material.rgb/max(surface.a,.0001),0.0,1.0);
        float response=clamp(material.a/max(surface.a,.0001),0.0,1.0);
        float weight=m.r+m.g+m.b;
        vec3 source=surface.rgb*top*groundDark;
        // Split the source pixels instead of adding a second copy of baked lights.
        // RGB chromaticity of the original practical light remains authoritative.
        vec3 radiance=source*min(.97,weight);
        vec3 base=source-radiance;
        // Reference-relative relighting; no invented normals or world light bake.
        // Global mood handles the ambient level and tint. Modest direct-light
        // response uses authored sensitivity, live sun energy and sun colour.
        vec3 solarTint=mix(vec3(1.0),clamp(c.sun.rgb,vec3(.25),vec3(1.2)),.30*daylight*response);
        base*=mix(.92,1.13,daylight*response)*solarTint;
        if(groundFade>0.0) {
            float grain=.5+.23*sin(direction.x*431.0+direction.y*193.0)+.20*sin(direction.x*881.0-direction.y*307.0);
            base=mix(base,vec3(.09,.065,.046)*a*(.72+.28*grain),groundFade);
        }
        // Red warnings blink; amber circuits have restrained deterministic
        // flicker, teal strips are steady. No camera/time driven placement.
        float beacon=1.0,warm=1.0;
        if(dystopianOptions.z>.5){
            float phase=float(id)*.137;
            beacon=mix(.10,1.0,smoothstep(.20,.36,fract(time*.72+phase))*(1.0-smoothstep(.70,.83,fract(time*.72+phase))));
            warm=.97+.035*sin(time*.81+float(id)*2.17);
        }
        float circuit=dot(m,vec3(warm,1.0,beacon))/max(weight,.0001);
        float tau=.025+.52*pow(clamp(phobosRadii[i]/144000.0,0.0,1.0),.55);
        float transmission=exp(-tau*haze);
        vec3 emission=radiance*power*circuit*mix(.92,1.45,night)*transmission*groundEmission;
        scene=dystopianOver(scene,DystopianSample(base*transmission+air*a*(1.0-transmission),emission,a));
        // Halo/scatter is derived from the same actual light masks but is
        // separate from optical extraction. Nearer plates occlude it.
        if(quality>=2&&haze>0.0&&power>0.0) {
            vec3 soft=textureLod(dystopianEmissionAtlas,uv,min(4.0,lod+2.5)).rgb;
            float edge=1.0-smoothstep(0.0,6.0,length(local-clamp(local,vec2(0),src.zw)));
            vec3 halo=max(soft-material.rgb*.40,vec3(0))*vec3(warm,1.0,beacon);
            vec3 spill=halo.r*vec3(1.0,.49,.10)+halo.g*vec3(.12,.90,.72)+halo.b*vec3(1.0,.12,.045);
            scene.color+=spill*(edge*top*power*transmission*groundEmission*min(haze,2.0)*mix(.12,.42,night)/max(ambient,.24));
        }
    }
    return scene;
}
