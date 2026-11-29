struct LivingShading { vec2 slope; float gloss,sharpness,finish,glowTransmission; };
#include "living_motion.glsl"
#include "living_hazards.glsl"

// The wall-eye map stores only visible socket texels. Each socket encodes
// its distance to the same center, even across clipped or repeated patches.
vec3 wallEyeShading(uint flags,float footprint,vec3 dp1,vec3 dp2,vec2 duv1,vec2 duv2,inout vec3 rgb) {
    float detail=1.0-smoothstep(0.75,1.65,footprint);
    if(detail<=0.0)return vec3(0);
    ivec2 size=textureSize(image,0);
    ivec2 at=wrapTexel(ivec2(floor(vUV)),size)+textureSize(glassFrame,0)-size;
    vec4 eye=round(texelFetch(glassFrame,at,0)*255.0);
    if(eye.r==0.0)return vec3(0);
    if(eye.r==255.0)
        return (flags&LS_SKULL_DOTS)!=0u?vec3(0.40,0.075,0.022)*detail:vec3(0);
    if((flags&LS_REACTIVE_EYES)==0u)return vec3(0);

    float determinant=duv1.x*duv2.y-duv1.y*duv2.x;
    if(abs(determinant)<1e-8)return vec3(0);
    vec3 worldU=(dp1*duv2.y-dp2*duv1.y)/determinant;
    vec3 worldV=(dp2*duv1.x-dp1*duv2.x)/determinant;
    vec2 centerOffset=(eye.ba-128.0)*0.5+fract(vUV)-0.5;
    vec3 center=vWorld-worldU*centerOffset.x-worldV*centerOffset.y;
    float open=1.0-smoothstep(128.0,256.0,length(weaponProbe[0].xyz-center));
    if(open<=0.0)return vec3(0);

    vec2 p=(eye.rg-128.0)/120.0;
    float aperture=engravedAperture(p,open,clamp(footprint*0.21,0.09,0.23));
    float socket=1.0-smoothstep(0.67,1.0,length(p));
    vec2 irisAt=p/vec2(0.43,0.88);
    float iris=1.0-smoothstep(0.72,1.04,length(irisAt));
    float pupil=1.0-smoothstep(0.65,1.10,length(irisAt/vec2(0.32,0.74)));
    float glint=1.0-smoothstep(0.12,0.37,length(irisAt-vec2(-0.28,-0.32)));
    vec3 globe=mix(vec3(0.12,0.052,0.027),vec3(0.66,0.23,0.062),iris*(1.0-pupil));
    globe+=vec3(0.30,0.19,0.10)*glint*iris;
    float weight=socket*detail*open;
    rgb=mix(rgb,mix(rgb*0.46,globe,aperture),weight);
    return globe*(weight*aperture*0.68);
}

LivingShading livingSurface(uint profile,uint flags,vec2 uv,vec2 pixel,float lod,float footprint,
                            vec3 normal,vec3 dp1,vec3 dp2,vec2 duv1,vec2 duv2,inout vec3 rgb) {
    LivingShading result=LivingShading(vec2(0),0.0,0.0,0.0,1.0);
    if(profile==LS_NONE||(flags&(LS_MORPH|LS_PULSE|LS_WETNESS))==0u)return result;
    uint variant=uint(cycleMean.g);
    bool baron=profile==LS_PINNED_BODY&&variant==LS_BARON_VARIANT;
    if(baron&&((flags&LS_CHAINED_BARON)==0u||weaponProbe[0].w<=0.0))return result;
    float strength=(1.0-smoothstep(200.0,680.0,length(vWorld-c.eye.xyz)))*
                   (1.0-smoothstep(0.75,1.8,footprint));
    if(strength<=0.0)return result;
    bool eyes=profile==LS_MARBLE_FACES||profile==LS_SKULL_SWITCH;
    vec2 size=vec2(textureSize(image,0));
    vec4 bounds=vec4(frameMean.rgb,cycleMean.r);
    // Fixed skull sockets are registered in the original texture coordinates.
    vec2 at=mod(baron||(profile==LS_SKULL_SWITCH&&variant!=4u)?vUV:uv,size);
    vec2 extent=bounds.zw-bounds.xy;
    vec2 room=mix(min(at-bounds.xy,bounds.zw-at),vec2(9.0),equal(extent,size));
    strength*=eyes?smoothstep(0.0,1.5,min(room.x,room.y)):smoothstep(4.5,8.0,min(room.x,room.y));
    if(strength<=0.0)return result;
    strength*=0.15+0.40*float((flags>>LS_INTENSITY_SHIFT)&LS_INTENSITY_MASK);

    vec2 tile=at-bounds.xy;
    if(baron) {
        if(any(notEqual(extent,vec2(64.0,128.0)))||tile.x<12.0||tile.x>52.0||tile.y<33.0||tile.y>105.0)
            return result;
        float determinant=duv1.x*duv2.y-duv1.y*duv2.x;
        if(abs(determinant)<1e-8)return result;
        vec3 worldU=(dp1*duv2.y-dp2*duv1.y)/determinant;
        vec3 worldV=(dp2*duv1.x-dp1*duv2.x)/determinant;
        if(dot(worldU,worldU)<1e-8)return result;
        vec2 offset=tile-vec2(32.0,65.0);
        vec3 center=vWorld-worldU*offset.x-worldV*offset.y;
        vec3 toward=weaponProbe[0].xyz-center;
        float awake=1.0-smoothstep(48.0,256.0,length(toward));
        float gaze=clamp(dot(toward,normalize(worldU))/96.0,-1.0,1.0);
        // The center and phase belong to the artwork repeat, even across triangles.
        ivec3 panel=ivec3(floor(center+vec3(0.37)));
        float panelSeed=float(tileHash(panel.xy,uint(panel.z))&65535u)/8192.0;
        return livingChainedBaron(flags,vUV,tile,pixel,lod,panelSeed,awake,gaze,strength,rgb);
    }
    float seed=dot(vWorld,vec3(0.007,0.009,0.006));
    if(profile>=LS_PINNED_BODY&&profile<=LS_FIRE)
        return livingHazard(profile,uint(cycleMean.g),flags,uv,tile,extent,pixel,lod,seed,strength,rgb);
    bool pulse=(flags&LS_PULSE)!=0u,wet=(flags&LS_WETNESS)!=0u;
    bool morph=(flags&LS_MORPH)!=0u&&c.style.x==0.0&&blend==0.0;
    if(eyes) {
        result.glowTransmission=engravedEyes(profile==LS_MARBLE_FACES,variant,tile,morph,pulse,strength,
                                             footprint,normal,dp1,dp2,duv1,duv2,rgb);
        return result;
    }
    vec2 shift=vec2(0);
    float flush=0.0,red=livingRed(rgb),wetMask=0.0,gloss=0.0;

    if(profile==LS_DRY_SKIN) {
        if(morph||pulse) {
            float pressure;
            shift=leatherPressure(tile,extent,seed,pressure);
            if(pulse) {
                flush=pressure;
                result.slope=shift*(0.035*strength);
            }
        }
        if(variant==1u) {
            wetMask=red*smoothstep(12.0,19.0,min(tile.y,extent.y-tile.y));
            gloss=0.24*wetMask;
        }
    } else if(profile==LS_TORTURED_FACES) {
        if(morph)shift=trappedFaceMotion(tile/extent*vec2(128,96),seed)*extent/vec2(128,96);
    } else if(profile==LS_INTESTINES) {
        float pressure;
        vec2 contraction=intestineMotion(tile/extent,variant,seed,pressure);
        // Let the raised folds swell while the deep grooves stay legible.
        float fold=smoothstep(0.08,0.40,rgb.r);
        shift=contraction*mix(0.38,1.0,fold);
        if(pulse) {
            flush=(0.26*pressure-0.07)*fold;
            result.slope=contraction*(0.055*fold*strength);
        }
        if(wet) {
            result.gloss=0.14+0.32*pressure;
            result.sharpness=28.0;
            result.finish=saturate(strength)*fold;
        }
    } else {
        bool spine=profile==LS_SPINE_WALL;
        bool flesh=profile==LS_HELL_FLESH;
        bool tentacles=profile==LS_TENTACLE_MEAT;
        if(pulse||morph) {
            vec2 part=tile/extent;
            float phase=part.x*12.56637+part.y*6.283185-c.fog.w*(spine?2.65:2.12)+seed;
            float ripple=sin(phase),lift=sin(phase-1.2);
            float tension=0.72+0.28*sin(part.x*6.283185+c.fog.w*0.86+seed);
            vec2 scale=spine?vec2(3.1,1.65):flesh?vec2(2.6,1.9):tentacles?vec2(1.6,1.3):vec2(0.50,0.75)*red;
            shift=vec2(ripple*tension,lift)*scale;
            if(pulse) {
                float tissue=tentacles?max(red,0.44):red;
                flush=(0.32*smoothstep(-0.5,0.9,lift)*tension-0.09)*tissue;
                result.slope=vec2(ripple,lift)*(0.13*strength*mix(0.32,1.0,tissue));
            }
        }
        wetMask=red;
        gloss=tentacles?0.17+0.18*red:0.06+0.23*red;
    }

    if(morph&&any(notEqual(shift,vec2(0)))) {
        vec2 sampleAt=uv+shift*strength;
        vec4 moved=surfaceTexture(image,sampleAt,pixel,lod);
        // Preserve the original sample's alpha and depth in both passes.
        rgb=mix(rgb,moved.rgb,saturate(strength)*smoothstep(0.98,1.0,moved.a));
    }
    if(pulse) {
        rgb*=1.0+strength*flush;
        if(profile==LS_HELL_FLESH||profile==LS_SPINE_WALL)rgb.r+=max(flush,0.0)*strength*0.28;
    }
    if(wet&&gloss>0.0) {
        float runoff=0.0;
        if(wetMask>0.0)runoff=livingRunoff(tile,extent,seed,strength,wetMask,rgb);
        result.gloss=gloss+0.34*runoff;
        result.sharpness=36.0;
        result.finish=saturate(strength);
        // In a torn leather panel the wet finish stays confined to the cut.
        if(profile==LS_DRY_SKIN)result.finish*=wetMask;
    }
    return result;
}
