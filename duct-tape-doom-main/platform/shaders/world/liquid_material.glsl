// HELLFORGE Liquid Materials 3.1. Macro fields are shared by world and bloom.
// All coordinates are world/texture units; no geometry or gameplay changes.
struct LiquidSurface {
    uint kind;
    vec2 uv, deepUV, slope;
    float depthMix, gloss, sharpness, tone, glow, reflectionGain;
    float detail, crust, core, current, caustic, wetness;
    vec2 materialUV;
    vec3 radiance;
};
LiquidSurface noLiquid(vec2 uv) {
    return LiquidSurface(0u,uv,uv,vec2(0),0.0,0.0,24.0,1.0,1.0,1.0,
        0.0,0.0,0.0,0.0,0.0,0.0,vec2(0),vec3(0));
}
void liquidWave(vec2 p,vec2 k,float time,float amplitude,float footprint,
                inout float height,inout vec2 slope) {
    float a=amplitude*(1.0-smoothstep(0.55,2.4,length(k)*footprint));
    float phase=dot(p,k)+time;
    height+=a*sin(phase);slope+=a*k*cos(phase);
}
// Continuous domain warp. Hash only integer cell coordinates. Use a fixed
// 3x3 neighborhood, no view-dependent iteration or texture-ray search.
vec2 liquidHash(vec2 p) {
    uvec2 q=uvec2(ivec2(p));
    uint h=q.x*0x9e3779b9u ^ q.y*0x85ebca6bu;
    h^=h>>16u;h*=0x7feb352du;h^=h>>15u;h*=0x846ca68bu;h^=h>>16u;
    return vec2(float(h&65535u),float(h>>16u))/65535.0;
}
struct LiquidCells {float gap;vec2 gradient;float grain;};
LiquidCells liquidCells(vec2 p) {
    vec2 cell=floor(p),f=fract(p),a=vec2(0),b=vec2(0);
    float first=100.0,second=100.0,grain=0.0;
    for(int y=-1;y<=1;++y)for(int x=-1;x<=1;++x){
        vec2 o=vec2(x,y),h=liquidHash(cell+o);
        vec2 d=o+0.15+0.70*h-f;float ds=dot(d,d);
        if(ds<first){second=first;b=a;first=ds;a=d;grain=h.x;}
        else if(ds<second){second=ds;b=d;}
    }
    // Distance difference is a cheap approximation of a cellular border.
    float da=sqrt(max(first,1e-6)),db=sqrt(max(second,1e-6));
    return LiquidCells(db-da,a/da-b/db,grain);
}
// Smooth value noise, hashed in world space. No periodic sine contours.
float liquidNoise(vec2 p) {
    vec2 i=floor(p), f=fract(p);
    f=f*f*(3.0-2.0*f);
    return mix(mix(liquidHash(i).x,liquidHash(i+vec2(1,0)).x,f.x),
               mix(liquidHash(i+vec2(0,1)).x,liquidHash(i+vec2(1,1)).x,f.x),f.y);
}
vec2 liquidNoiseWarp(vec2 p) {
    return vec2(liquidNoise(p+vec2(17.3,9.1)),
                liquidNoise(p+vec2(-8.7,24.6)))*2.0-1.0;
}
// Editable artist presets. All values are relative, not physical constants.
struct LiquidShape {float warp, density, detail, flow, emissionCoverage, emissionGain;};
LiquidShape liquidShape(uint k) {
    if(k==LM_ACID)  return LiquidShape(.85,.75,.65,.40,.35,.60);
    if(k==LM_LAVA)  return LiquidShape(.90,.65,.85,.25,.70,.85);
    if(k==LM_WATER) return LiquidShape(.65,.45,.80,.70,0.0,0.0);
    if(k==LM_BLOOD) return LiquidShape(.75,.80,.60,.25,0.0,0.0);
    if(k==LM_MUD)   return LiquidShape(.80,.85,.90,.05,0.0,0.0);
    return LiquidShape(.70,.75,.65,.20,0.0,0.0);
}
// Two or three octaves depending on quality, with a rotated second octave.
// Fine octaves fade by projected footprint, rather than aliasing in the distance.
float liquidDensity(vec2 p,uint quality,float fineWeight) {
    float a=liquidNoise(p);
    if(quality==1u)return a;
    vec2 r=vec2(.80*p.x-.60*p.y,.60*p.x+.80*p.y);
    float b=liquidNoise(r*2.13+vec2(13.1,7.3));
    float result=mix(a,b,.34*fineWeight);
    if(quality>=3u)result=mix(result,liquidNoise(r*4.67+vec2(-7.4,11.8)),.19*fineWeight);
    return result;
}
vec2 liquidBound(vec2 v,float limit){return v*min(1.0,limit/max(length(v),.0001));}
LiquidSurface sampleLiquid(uint kind,vec3 normal,vec3 dp1,vec3 dp2,vec2 duv1,vec2 duv2) {
    LiquidSurface s=noLiquid(vUV);
    uint flags=uint(c.map.w),quality=(flags>>LM_QUALITY_SHIFT)&3u;
    if(quality==0u||kind==0u||c.effects.z!=0.0||
       (vMode&(MODE_SPRITE|MODE_SCREEN|MODE_BLOOD|MODE_ROCK|MODE_EXCAVATED_FLAT|MODE_STAINED_GLASS))!=0u||
       (vMode>>MODE_SECTOR_SHIFT)==0u)return s;
    bool fall=(kind&LM_FALL)!=0u;uint type=kind&7u;
    bool mud=type==LM_MUD;
    if(type<LM_WATER||type>LM_MUD||(mud&&fall))return s;
    if(fall?abs(normal.z)>0.25:(normal.z<0.90||(!mud&&(vMode&MODE_LIQUID)==0u)))return s;
    s.kind=kind;
    float motion=clamp(float((flags>>LM_MOTION_SHIFT)&15u)*.1,0.0,1.0);
    float depth=clamp(float((flags>>LM_DEPTH_SHIFT)&15u)*.1,0.0,1.0);
    bool water=type==LM_WATER,acid=type==LM_ACID,lava=type==LM_LAVA,blood=type==LM_BLOOD;
    float speed=water?1.5:acid?.85:lava?.26:blood?.32:.25;
    float pixel=fall?max(length(duv1),length(duv2)):max(length(dp1.xy),length(dp2.xy));
    float fade=1.0-smoothstep(360.0,1800.0,length(vToEye));
    float fine=fade*(1.0-smoothstep(2.0,12.0,pixel));
    float macro=fade*(1.0-smoothstep(6.0,32.0,pixel));
    if(macro<.0001)return noLiquid(vUV);
    s.detail=macro;
    vec2 p=fall?vUV:vec2(vWorld.x,-vWorld.y);
    float t=c.fog.w*speed*motion;
    if(water&&(vMode&MODE_MIRROR_FLOOR)!=0u&&(uint(c.flashlightTint.w)&FEATURE_RETRO_REFLECTIONS)!=0u)
        t=floor(c.fog.w*12.0)/12.0*speed*motion;
    // Translation is world-relative, not eye-relative.
    float freq=water?1.0:acid?.78:.54;
    float h=0.0;vec2 g=vec2(0);
    liquidWave(p,vec2(.053,.031)*freq,t,water?2.6:1.65,pixel,h,g);
    if(quality>=2u)liquidWave(p,vec2(-.092,.067)*freq,-t*.83,1.25,pixel,h,g);
    if(quality>=3u)liquidWave(p,vec2(.251,-.181)*freq,t*1.31,.70,pixel,h,g);
    s.slope=mud?vec2(0):g*fine*motion;
    vec3 view=vToEye*inversesqrt(max(dot(vToEye,vToEye),1e-8));
    float facing=clamp(view.z,0.0,1.0);
    float apparent=water?10.0:acid?8.0:lava?6.0:blood?4.0:3.0;
    vec2 shift=liquidBound(-vec2(view.x,-view.y)*apparent*depth/max(facing,.30),12.0)*macro;
    if(!mud&&!fall)s.uv+=liquidBound(s.slope*18.0,5.0);
    if(fall){
        s.uv.y-=mod(c.fog.w*(water?14.0:lava?4.0:6.0)*motion,float(max(textureSize(image,0).y,1)));
        s.uv.x+=clamp(h*.6*fine*motion,-2.5,2.5);shift=vec2(0);
    } else if(quality>=2u&&!mud) {
        s.deepUV=s.uv+shift+s.slope*4.0;
        s.depthMix=(water?.64:acid?.47:lava?.24:blood?.38:.28)*depth*macro*smoothstep(.12,.65,facing);
    }
    s.materialUV=p*(mud?1.0/128.0:1.0/192.0);
    if(!mud)s.materialUV+=vec2(t*.004,-t*.002);
    // Surface waves and internal density are independent. The density field
    // drifts through a non-periodic world-space warp, with no sine isolines.
    LiquidShape shape=liquidShape(type);
    float fieldTime=mud?0.0:t*(.55+shape.flow);
    vec2 advect=mud?vec2(0):fall?vec2(0,-fieldTime*.22):vec2(fieldTime*.072,-fieldTime*.043);
    vec2 q=p*(lava?.046:water?.052:mud?.043:acid?.055:.042)+advect;
    float fieldFine=1.0-smoothstep(1.5,11.0,pixel);
    vec2 warp=liquidNoiseWarp(q*.53+vec2(fieldTime*.031,-fieldTime*.023));
    vec2 deepQ=q+warp*(1.2+shape.warp*1.75)+(mud?vec2(0):shift*.035);
    if(quality>=2u)deepQ+=liquidNoiseWarp(q*1.37+vec2(-fieldTime*.028,fieldTime*.019))*.68*shape.warp*fieldFine;
    float density=liquidDensity(deepQ,quality,fieldFine*shape.detail);
    s.current=smoothstep(.13+.15*shape.density,.87-.15*shape.density,density);
    s.core=0.0;
    s.gloss=water?.78:acid?.53:lava?.10:blood?.47:mud?.16:.32;
    s.sharpness=water?62.0:acid?36.0:lava?9.0:blood?33.0:mud?12.0:18.0;
    s.reflectionGain=water?1.0:0.0;
    if(lava||water){
        vec2 cellQ=q+warp*(lava?1.10:.90);
        float fracture=liquidNoise(q*2.75+vec2(8.3,-4.1));
        if(quality>=2u)cellQ+=liquidNoiseWarp(q*2.3+vec2(9.0,3.1))*(lava?.31:.22)*fieldFine;
        LiquidCells cells=liquidCells(cellQ);
        if(lava){
            float width=mix(.60,1.52,liquidNoise(q*.83+vec2(5.4,11.7)));
            float border=cells.gap/(width*(.65+.50*shape.emissionCoverage))+(fracture-.5)*.13*fieldFine+(.5-s.current)*.12;
            s.crust=smoothstep(.070,.28,border);
            s.core=1.0-smoothstep(.008,.16,border);
            float rim=smoothstep(.04,.12,border)*(1.0-smoothstep(.13,.28,border));
            s.slope+=liquidBound(cells.gradient*rim*.53*depth,.75)*fine;
            s.gloss=mix(.39,.07,s.crust);s.sharpness=mix(28.0,9.0,s.crust);
            float heat=(1.0-s.crust)*(.30+.70*s.current)*macro;
            s.radiance=mix(vec3(.63,.024,.006),vec3(1.75,.78,.055),s.core)*heat*(.75+.25*shape.emissionGain);
            s.glow=mix(1.0,.06+.45*(1.0-s.crust),macro);
        } else {
            // Irregular converging light arcs, not a uniformly bright cell grid.
            float band=.025+.037*fracture+min(pixel*.003,.06);
            float arcs=1.0-smoothstep(band,band+.085,cells.gap);
            float gate=smoothstep(.22,.72,density);
            s.caustic=arcs*(.14+.86*gate)*macro;
            s.gloss=mix(.59,.94,s.current);
        }
    } else if(acid){
        // Cloud-like chemical emission: localized lobes, no contour extraction.
        // Fine variations break bright regions into wisps instead of neon ribbons.
        float gate=liquidNoise(deepQ*.77+vec2(31.7,-12.9));
        float threshold=mix(.76,.48,shape.emissionCoverage);
        float cloud=smoothstep(threshold-.18,threshold+.16,density);
        float pockets=smoothstep(.25,.74,gate);
        float hot=cloud*(.16+.84*pockets);
        s.core=hot;
        s.radiance=vec3(.20,.60,.105)*hot*(.24+.76*s.current)*macro*(.60+shape.emissionGain*.60);
        s.glow=mix(1.0,.17+.42*hot,macro);
        s.gloss=mix(.32,.68,s.current);
    } else if(mud){
        // Static, uneven basins. Only wet depressions get moving normals.
        s.wetness=1.0-smoothstep(.29,.45,density);
        s.slope=g*fine*motion*s.wetness*.20;
        s.gloss=mix(.08,.72,s.wetness);s.sharpness=mix(10.0,48.0,s.wetness);
    } else if(blood){
        // Thick, dark organic currents: water optics plus muddy sediment.
        s.gloss=mix(.18,.68,s.current);s.sharpness=mix(15.0,46.0,s.current);
        s.slope*=.70;
    }
    s.tone=1.0;
    return s;
}
// Shared colour response. The underlying palette sample is never discarded.
vec3 liquidPaint(LiquidSurface s,vec3 base,vec3 under,bool causticsEnabled){
    if(s.kind==0u)return base;
    uint k=s.kind&7u;
    vec3 outColor=base;
    float luminance=dot(base,vec3(.299,.587,.114));
    if(k==LM_LAVA){
        vec3 stone=mix(vec3(.036,.022,.017),vec3(.22,.12,.075),s.current*.65+luminance*.35);
        stone=mix(stone,base*.32,.28);
        vec3 magma=mix(vec3(.48,.025,.004),vec3(1.0,.41,.027),s.core);
        magma=mix(magma,under,.22);
        outColor=mix(magma,stone,s.crust);
    } else if(k==LM_ACID){
        vec3 tint=clamp(base/max(max(base.r,max(base.g,base.b)),.12),0.0,1.0);
        vec3 chem=mix(vec3(.016,.067,.025),vec3(.22,.47,.085)*mix(vec3(1),tint,.35),s.current);
        outColor=mix(base*.65,chem,.72)+vec3(.12,.23,.055)*s.core*.20;
        outColor=mix(outColor,under*.65,s.depthMix*.55);
    } else if(k==LM_WATER){
        vec3 absorption=exp(-vec3(.9,.38,.16)*(.35+s.current*.65));
        outColor=mix(base,under*absorption,s.depthMix);
        outColor*=.70+.40*s.current;
        if(causticsEnabled)outColor+=vec3(.23,.43,.48)*s.caustic*(.40+s.depthMix);
    } else if(k==LM_BLOOD){
        vec3 dense=mix(vec3(.065,.008,.011),vec3(.41,.035,.046),s.current);
        dense=mix(dense,base*vec3(.73,.45,.46),.40);
        outColor=mix(dense,under*vec3(.60,.32,.32),s.depthMix*.55);
    } else if(k==LM_MUD){
        outColor=base*(.87+.25*s.current)*mix(1.0,.47,s.wetness);
    } else {
        outColor=mix(base*(.48+.65*s.current),under*.72,s.depthMix*.65);
    }
    return mix(base,max(outColor,vec3(0)),s.detail);
}
vec3 liquidFloorNormal(vec3 normal,vec2 slope){return normalize(normal-vec3(slope.x,-slope.y,0.0));}

// Fine packed material detail. This never alters the shared radiance field,
// so both world and optical passes agree on the location of glowing fissures.
void liquidMicroDetail(inout LiquidSurface s,sampler2D materialMap,float footprint,uint flags){
    if(s.kind==0u||s.detail<.001)return;
    uint kind=s.kind&7u;float depth=clamp(float((flags>>LM_DEPTH_SHIFT)&15u)*.1,0.0,1.0);
    float scale=kind==LM_MUD?128.0:192.0;
    float lod=clamp(log2(max(footprint*256.0/scale,1.0)),0.0,8.0);
    float fine=s.detail*(1.0-smoothstep(2.0,10.0,footprint));
    vec2 q=fract(s.materialUV);float stepUV=exp2(lod)/256.0;
    vec4 m=textureLod(materialMap,q,lod);
    vec2 grad=vec2(textureLod(materialMap,fract(q+vec2(stepUV,0)),lod).r-m.r,
                   textureLod(materialMap,fract(q+vec2(0,stepUV)),lod).r-m.r)/exp2(lod);
    float rough=kind==LM_LAVA?mix(.22,1.0,s.crust):kind==LM_MUD?1.0-s.wetness:kind==LM_BLOOD?.45:.28;
    s.slope+=liquidBound(grad*(kind==LM_LAVA||kind==LM_MUD?8.5:3.2)*rough*depth,.85)*fine;
    s.tone=mix(1.0,.58+.68*m.r+.26*m.a,fine*(kind==LM_LAVA?s.crust:kind==LM_MUD?1.0:kind==LM_BLOOD?.78:.45));
    s.gloss*=mix(1.0,1.30-.62*m.g,fine*rough);
    s.sharpness*=mix(1.0,1.25-.50*m.g,fine*rough);
    if(kind==LM_MUD){
        float prev=s.wetness;
        s.wetness=mix(prev,prev*smoothstep(.22,.65,m.b),fine*.45);
        s.gloss=mix(.08,.72,s.wetness)*mix(1.0,1.30-.62*m.g,fine);
        s.sharpness=mix(10.0,48.0,s.wetness);
    }
}
