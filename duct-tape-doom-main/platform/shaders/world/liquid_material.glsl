// HELLFORGE liquid material model. Original palette artwork stays authoritative.
// Included by world and emission passes. No added samplers or uniform blocks.
struct LiquidSurface {
    uint kind;
    vec2 uv, deepUV, slope;
    float depthMix, gloss, sharpness, tone, glow, reflectionGain;
};
LiquidSurface noLiquid(vec2 uv) {
    return LiquidSurface(0u,uv,uv,vec2(0),0.0,0.0,24.0,1.0,1.0,1.0);
}
// Filter each wave by its phase footprint before it can alias. Analytic
// gradient is in texture/map units; no iterative parallax sampling.
void liquidWave(vec2 p,vec2 k,float time,float amplitude,float footprint,
                inout float height,inout vec2 slope) {
    float a=amplitude*(1.0-smoothstep(0.55,2.4,length(k)*footprint));
    float phase=dot(p,k)+time;
    height+=a*sin(phase);
    slope+=a*k*cos(phase);
}
LiquidSurface sampleLiquid(uint kind,vec3 normal,vec3 dp1,vec3 dp2,vec2 duv1,vec2 duv2) {
    LiquidSurface s=noLiquid(vUV);
    uint flags=uint(c.map.w),quality=(flags>>LM_QUALITY_SHIFT)&3u;
    if(quality==0u||kind==0u||c.effects.z!=0.0||
       (vMode&(MODE_SPRITE|MODE_SCREEN|MODE_BLOOD|MODE_ROCK|MODE_EXCAVATED_FLAT|MODE_STAINED_GLASS))!=0u||
       (vMode>>MODE_SECTOR_SHIFT)==0u)return s;
    bool fall=(kind&LM_FALL)!=0u;
    uint type=kind&7u;
    if(type<LM_WATER||type>LM_LAVA)return s;
    if(fall?(abs(normal.z)>0.25):((vMode&MODE_LIQUID)==0u||normal.z<0.90))return s;
    s.kind=kind;
    float movement=float((flags>>LM_MOTION_SHIFT)&15u)*0.1;
    float depth=float((flags>>LM_DEPTH_SHIFT)&15u)*0.1;
    movement=clamp(movement,0.0,1.0);depth=clamp(depth,0.0,1.0);
    bool water=type==LM_WATER,acid=type==LM_ACID,lava=type==LM_LAVA,blood=type==LM_BLOOD;
    float speed=water?1.6:acid?0.85:lava?0.48:blood?0.50:0.38;
    float freq=water?1.0:acid?0.78:0.58;
    float amplitude=water?2.3:acid?1.8:lava?1.4:1.2;
    float distanceToEye=length(vToEye);
    float fade=1.0-smoothstep(280.0,1500.0,distanceToEye);
    float pixel=fall?max(length(duv1),length(duv2)):max(length(dp1.xy),length(dp2.xy));
    vec2 p=fall?vUV:vec2(vWorld.x,-vWorld.y);
    float t=c.fog.w*speed*movement;
    if(water&&(vMode&MODE_MIRROR_FLOOR)!=0u&&(uint(c.flashlightTint.w)&FEATURE_RETRO_REFLECTIONS)!=0u)
        t=floor(c.fog.w*12.0)/12.0*speed*movement;
    float height=0.0;vec2 gradient=vec2(0);
    liquidWave(p,vec2(.053,.031)*freq,t,amplitude,pixel,height,gradient);
    if(quality>=2u)liquidWave(p,vec2(-.092,.067)*freq,-t*.83,amplitude*.50,pixel,height,gradient);
    if(quality>=3u)liquidWave(p,vec2(.151,-.081)*freq,t*1.31,amplitude*.26,pixel,height,gradient);
    s.slope=gradient*fade*movement;
    float wave=height/max(amplitude,0.01);
    s.uv+=clamp(s.slope*9.0,vec2(-2.5),vec2(2.5));
    if(fall) {
        // v grows downward on standard wall art. Wrapped offset is seamless
        // at the texture period, even for long sessions. No geometry motion.
        s.uv.y-=mod(c.fog.w*(water?13.0:lava?4.0:6.0)*movement,float(max(textureSize(image,0).y,1)));
        s.uv.x+=clamp(height*.33*fade*movement,-1.5,1.5);
    } else if(quality>=2u&&depth>0.0) {
        vec3 view=vToEye*inversesqrt(max(dot(vToEye,vToEye),1e-8));
        float facing=clamp(view.z,0.0,1.0);
        float apparent=water?2.0:acid?1.25:lava?1.1:0.65;
        vec2 shift=vec2(view.x,-view.y)*(-apparent*depth/max(facing,0.32));
        shift*=min(1.0,3.0/max(length(shift),0.001));
        s.deepUV=s.uv+shift*fade+s.slope*3.0;
        // Reflected surface dominates at grazing angles. Emissive liquids use
        // the same single sampled surface in both colour and bloom passes.
        s.depthMix=(water?0.38:0.20)*depth*fade*smoothstep(0.15,0.70,facing);
        if(acid||lava){s.uv=mix(s.uv,s.deepUV,s.depthMix);s.depthMix=0.0;}
    }
    s.gloss=water?.72:acid?.46:lava?.17:blood?.48:.30;
    s.sharpness=water?46.0:acid?29.0:lava?14.0:blood?32.0:20.0;
    s.reflectionGain=water?1.0:acid?.50:lava?.08:blood?.38:.25;
    float pattern=clamp(wave*.5+.5,0.0,1.0);
    // Lava: dark crust vs exposed hot streaks. Acid: softer internal currents.
    float core=lava?smoothstep(.40,.72,pattern):pattern;
    s.tone=1.0+(core-.5)*(lava?.42:acid?.25:water?.12:.16)*fade*movement;
    if(acid||lava)s.glow=mix(1.0,0.78+0.22*core,fade*movement);
    return s;
}
// Wave normal in world XY for floors (UV v points toward -world Y).
vec3 liquidFloorNormal(vec3 normal,vec2 slope) {
    return normalize(normal-vec3(slope.x,-slope.y,0.0));
}
