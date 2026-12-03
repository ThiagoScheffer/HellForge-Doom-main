// Inferno: original approved artwork as ten independently projected RGBA
// plates, with separate emissive fractions. Sky/clouds are never baked here.
#include "inferno_art.generated.glsl"
float infernoRadius(int i,int quality) {
    float r=infernoRadii[i];
    // Keep every visible plate at each tier. Group distances to reduce the
    // amount of relative disocclusion at lower quality; mip bias softens detail.
    if(quality==1)return r>=72000.0?100000.0:12000.0;
    if(quality==2)return r>=72000.0?100000.0:r>=24000.0?36000.0:r>=12000.0?12000.0:r>=8000.0?8000.0:3600.0;
    return r;
}
vec2 infernoPlatePoint(vec2 direction) {
    // Two periods, each with a forward and mirrored sector. Continuous at
    // 360 degrees and at the internal seams. At heading zero the full scene
    // is centered in a nominal 90-degree view. No time-dependent scroll.
    float t=fract(-direction.x/skyTurns*2.0+.25)*2.0;
    float u=1.0-abs(t-1.0);
    return vec2(u,.59-direction.y*1.05)*infernoSourceSize;
}
DystopianSample infernoScene(vec3 ray,float angle,float rise,float footprint,float haze,vec3 eyeBasis,int quality) {
    DystopianSample scene=DystopianSample(vec3(0),vec3(0),0.0);
    float intensity=clamp(dystopianPass.z,0.0,2.0);
    haze*=intensity;
    float power=dystopianOptions.x>.5? (dystopian.w<.5?1.10:dystopian.w<1.5?.88:dystopian.w<2.5?.42:0.0):0.0;
    float time=dystopianOptions.z>.5?c.fog.w:0.0;
    // Red/brown horizon air. The original atmospheric sky is still evaluated
    // by sky.frag, including its stars, eclipse, clouds and weather.
    vec3 air=vec3(.52,.105,.055);
    float veil=(1.0-smoothstep(-.03,.45,rise))*min(.32,.12*haze);
    scene=DystopianSample(air*veil,vec3(0),veil);
    // Mild sector-lighting tint using distance-dependent extinction; same
    // emission/coverage for both color and optical extraction.
    const float tau[10]=float[](.62,.47,.34,.25,.26,.18,.12,.075,.055,.018);
    const float exposure[10]=float[](1.00,1.00,1.00,.99,.97,1.00,1.00,1.00,.98,.98);
    float fp=max(footprint,0.00001);
    for(int i=0;i<infernoPlateCount;++i) {
        float radius=infernoRadius(i,quality);
        vec2 direction=skyShellDirection(angle,rise,eyeBasis,radius);
        vec2 p=infernoPlatePoint(direction);
        // Continue the lowest fully opaque rock strip below the artwork.
        // Reflect a 34px textured band and gradually darken it, never clamp
        // a single row (which would stretch into vertical streaks).
        float groundDark=1.0;
        float groundEmission=1.0;
        float groundFade=0.0;
        if(i==9&&p.y>=infernoSourceSize.y) {
            float excess=p.y-infernoSourceSize.y;
            float reflected=34.0*(1.0-abs(fract(excess/68.0)*2.0-1.0));
            p.y=infernoSourceSize.y-.5-reflected;
            groundDark=mix(1.0,.42,smoothstep(0.0,95.0,excess));
            groundFade=smoothstep(24.0,115.0,excess);
            groundEmission=1.0-smoothstep(0.0,80.0,excess);
        }
        // Free-hanging organic forms blend into clouds at their top cut.
        float top=1.0;
        if(i==3||i==4||i==8)top=smoothstep(-55.0,18.0,p.y);
        if(p.y<0.0&&(i==3||i==4||i==8))p.y=.5;
        vec4 src=infernoSourceRect[i],at=infernoAtlasRect[i];
        vec2 local=p-src.xy;
        if(any(lessThan(local,vec2(0)))||any(greaterThanEqual(local,src.zw)))continue;
        vec2 uv=(at.xy+clamp(local,vec2(.5),at.zw-vec2(.5)))/infernoAtlasSize;
        float lod=clamp(log2(max(1.0,fp*max(infernoSourceSize.x/(skyTurns*.25),infernoSourceSize.y*1.05)))+float(3-quality)*.7,0.0,3.5);
        vec4 surface=textureLod(dystopianColorAtlas,uv,lod);
        float a=surface.a*top;
        float fraction=clamp(textureLod(dystopianEmissionAtlas,uv,lod).r/max(surface.a,.0001),0.0,1.0);
        vec3 source=surface.rgb*top*groundDark;
        // The deepest apron is dark mottled stone, not a repeating mirror
        // pattern or a solid sky-coloured band. Fixed world-relative noise.
        if(groundFade>0.0) {
            float grain=.5+.23*sin(direction.x*431.0+direction.y*193.0)+.20*sin(direction.x*881.0-direction.y*307.0);
            source=mix(source,vec3(.050,.015,.010)*a*(.72+.28*grain),groundFade);
        }
        vec3 radiance=source*(.72*fraction);
        vec3 base=(source-radiance)*exposure[i];
        float transmission=exp(-tau[i]*haze);
        // Preserve baked illumination detail, but retain genuine emission
        // controls by partitioning it into surface and additive radiance.
        float pulse=1.0;
        if(dystopianOptions.z>.5) pulse=.96+.07*sin(time*.65+float(i)*1.91)+.035*sin(time*1.37+direction.x*8.0);
        vec3 emission=radiance*power*pulse*transmission*groundEmission;
        vec3 color=base*transmission+air*a*(1.0-transmission);
        scene=dystopianOver(scene,DystopianSample(color,emission,a));
        // Small halo in adjacent air. Do not feed it back to optical bloom.
        if(quality>=2&&haze>0.0&&power>0.0) {
            float soft=textureLod(dystopianEmissionAtlas,uv,min(4.0,lod+2.5)).r*top*groundEmission;
            float scatter=max(0.0,soft-fraction*a*.45)*min(haze,2.0)*power*transmission*.14;
            scene.color+=vec3(1.0,.16,.025)*scatter;
        }
    }
    return scene;
}
