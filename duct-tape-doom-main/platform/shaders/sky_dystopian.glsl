// Dystopian Ambient HD. Authored depth plates only; stable public profile IDs.
// No map actors, geometry, CPU simulation, extra samplers or gameplay RNG.
struct DystopianSample { vec3 color; vec3 emission; float coverage; };
struct DystopianPalette { vec3 air; vec3 wall; vec3 warm; vec3 cool; float extinction; };
DystopianPalette dystopianPalette(int profile) {
    if(profile==2)return DystopianPalette(vec3(.35,.23,.12),vec3(.095,.069,.052),vec3(1.0,.53,.15),vec3(.83,.81,.60),.70);
    if(profile==3)return DystopianPalette(vec3(.19,.32,.40),vec3(.042,.071,.095),vec3(1.0,.34,.095),vec3(.49,.80,.92),1.0);
    if(profile==4)return DystopianPalette(vec3(.12,.32,.36),vec3(.035,.075,.085),vec3(1.0,.30,.10),vec3(.46,.88,.85),.80);
    if(profile==5) {
        if(dystopianPass.y>.5)return DystopianPalette(vec3(.24,.31,.26),vec3(.075,.083,.070),vec3(1.0,.50,.12),vec3(.80,.85,.62),.92);
        return DystopianPalette(vec3(.32,.26,.15),vec3(.079,.078,.058),vec3(1.0,.50,.12),vec3(.80,.85,.62),.92);
    }
    if(profile==7)return DystopianPalette(vec3(.52,.105,.055),vec3(.10,.026,.018),vec3(1.0,.20,.035),vec3(.60,.055,.025),.85);
    return DystopianPalette(vec3(0.0),vec3(0.0),vec3(0.0),vec3(0.0),0.0);
}
DystopianSample dystopianOver(DystopianSample back,DystopianSample front) {
    return DystopianSample(back.color*(1.0-front.coverage)+front.color,
        back.emission*(1.0-front.coverage)+front.emission,
        front.coverage+back.coverage*(1.0-front.coverage));
}
#include "sky_inferno.glsl"
#include "sky_phobos_hd.glsl"
#include "sky_deimos_hd.glsl"
#include "sky_megacity_hd.glsl"
#include "sky_industrial_hd.glsl"

DystopianSample dystopianScene(vec3 ray,float angle,float rise,float footprint,vec3 weatherAir) {
    DystopianSample result=DystopianSample(vec3(0.0),vec3(0.0),0.0);
    if(int(dystopian.x)!=7&&int(dystopian.x)!=5&&(ray.z>.78||ray.z<-.65))return result;
    int profile=int(dystopian.x),quality=int(dystopian.y);
    vec3 eye=skyDepthEye(c.eye.xyz,depthOrigin.xyz,3600.0);
    vec2 axis=vec2(cos(angle),sin(angle));
    vec3 eyeBasis=vec3(dot(eye.xy,axis),dot(eye.xy,vec2(-axis.y,axis.x)),eye.z);
    float haze=dystopianOptions.y>.5&&c.materials.z>0.0?1.0:0.0;
    haze*=1.0+.45*clamp(c.haze.w,0.0,1.0)+.22*clamp(c.weather.x,0.0,1.0);
    bool atlas=dystopianPass.y>.5;
    if(!atlas)return result;
    if(profile==7) {
        if(!atlas||ray.z>.90)return result;
        return infernoScene(ray,angle,rise,footprint,haze,eyeBasis,quality);
    }
    // Dedicated Phobos depth system. Sky/celestial/weather passes are shared;
    // only architecture/terrain and their own atmosphere are replaced.
    if(atlas&&profile==2)
        return phobosHDScene(angle,rise,footprint,haze,eyeBasis,quality,weatherAir);
    if(atlas&&profile==3&&dystopianPass.w>.5)
        return deimosHDScene(angle,rise,footprint,haze,eyeBasis,quality,weatherAir);
    if(profile==4) {
        if(!atlas)return result;
        return megacityHDScene(angle,rise,footprint,haze,eyeBasis,quality,weatherAir);
    }
    if(profile==5) {
        if(ray.z>.95)return result;
        return industrialHDScene(angle,rise,footprint,haze,eyeBasis,quality,weatherAir);
    }
    return result;
}
