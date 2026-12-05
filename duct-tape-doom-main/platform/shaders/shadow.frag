#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
// Shadows use only WAD alpha coverage, independent of palette and sprite upscale.
// DECAL: bullet marks reuse the puff sprite's coverage as a dark, fading stain;
// flashlight silhouettes reuse a thing's sprite.
layout(set=2,binding=0) uniform sampler2D image;
layout(location=0) out vec4 outColor;
#include "rock_heat.glsl"
float shadowCoverage(vec2 uv) {
    vec2 size=vec2(textureSize(image,0));
    if(any(lessThan(uv,vec2(0)))||any(greaterThanEqual(uv,size))) return 0.0;
    return textureLod(image,uv/size,0.0).g;
}
float auraCoverage(vec2 uv) {
    if(any(lessThan(uv,vec2(0)))||any(greaterThanEqual(uv,vSun)))return 0.0;
    return shadowCoverage(uv);
}
void main() {
#ifdef DECAL
    if((vMode&2048u)!=0u){outColor=rockHeat();return;}
    if((vMode&MODE_SPECTRAL_AURA)!=0u){
        float center=auraCoverage(vUV),halo=0.0;
        // Two soft rings, original image bounds (not a packed normal atlas).
        for(int i=0;i<8;++i){
            float angle=float(i)*.7853981634;
            vec2 dir=vec2(cos(angle),sin(angle));
            halo+=auraCoverage(vUV+dir*2.0)*.075+auraCoverage(vUV+dir*4.5)*.05;
        }
        float opacity=halo*(1.0-center)*vLight;
        if(opacity<.008)discard;
        outColor=vec4(vTint,opacity);return;
    }
    float alpha=shadowCoverage(vUV);
    if((vMode&MODE_INFERNAL_FX)!=0u){
        alpha=mix(alpha,shadowCoverage(vUV+vSun),clamp(float(vStatic)/65535.0,0.0,1.0));
        if(alpha<0.004)discard;
        outColor=vec4(vTint,alpha*vLight);return;
    }
    if((vMode&MODE_ARC_THERMAL)!=0u){
        // ArcWire is a narrow, broken incision; native sprite coverage remains
        // authoritative. World-wall quads have already been clipped to support.
        bool wall=(vMode&MODE_ARC_WALL)!=0u;
        bool gib=(vMode&MODE_ARC_GIB)!=0u;
        bool hot=(vMode&MODE_THERMAL_BODY_HOT)!=0u;
        float age=clamp(float(vStatic)/65535.0,0.0,1.0);
        float heat=1.0-smoothstep(.04,1.0,age);
        vec2 q=wall?(vUV/64.0*2.0-1.0):(vUV/vec2(textureSize(image,0))-vSun)/max(vTint.xy,vec2(.025));
        float seed=vTint.z*6.2831853;
        float ripple=.16*sin(q.x*11.0+seed)+.09*sin(q.x*23.0-seed);
        float d=abs(q.y-ripple);
        float taper=1.0-smoothstep(.78,1.0,abs(q.x));
        float line=(1.0-smoothstep(.12,.72,d))*taper;
        float core=(1.0-smoothstep(.025,.25,d))*taper;
        // Coarse anchored pixel noise for irregular incandescent tissue.
        vec2 cell=floor(vUV*.55);
        float n=fract(sin(dot(cell,vec2(12.9898,78.233))+seed)*43758.5453);
        float tissue=smoothstep(.18,.78,n);
        float mask=gib?(.45+.55*tissue):line;
        float coverage=wall?1.0:alpha;
        if(coverage<.02||mask<.004)discard;
        if(hot){
            float h=gib?tissue:core;
            vec3 c=mix(vec3(.94,.09,.012),vec3(1.0,.94,.53),h*heat);
            outColor=vec4(c,coverage*mask*heat*(.4+.6*h)*vLight);
        }else{
            vec3 c=mix(vec3(.025,.018,.014),vec3(.25,.055,.012),heat);
            outColor=vec4(c,coverage*mask*vLight*(gib?(.48+.45*age):.91));
        }
        return;
    }
    if((vMode&MODE_THERMAL_BODY_MELT)!=0u){
        // Original sprite RG coverage is authoritative. The new mark is
        // evaluated in its UV space so it follows the native pose/animation.
        if(alpha<0.02)discard;
        vec2 q=(vUV/vec2(textureSize(image,0))-vSun)/max(vTint.xy,vec2(.025));
        float age=clamp(float(vStatic)/65535.0,0.0,1.0);
        float heat=1.0-smoothstep(.025,.40,age);
        float fade=1.0-smoothstep(.66,1.0,age);
        float seed=vTint.z*6.2831853;
        float ripple=.13*sin(q.x*9.0+q.y*5.0+seed)+.08*sin(q.y*13.0-q.x*4.0+seed);
        float r=length(q*vec2(1.0,.92))+ripple;
        float scorchShape=1.0-smoothstep(.62,1.12,r);
        float dripLength=.2+1.65*smoothstep(.02,.24,age);
        float drip=0.0;
        for(int i=0;i<3;++i){
            float x=float(i-1)*.45+.12*sin(seed+float(i)*2.0+q.y*3.0);
            float width=.075+.035*sin(seed+float(i));
            float d=(1.0-smoothstep(width,width+.07,abs(q.x-x)))*smoothstep(.05,.42,q.y)*(1.0-smoothstep(dripLength*.7,dripLength,q.y));
            drip=max(drip,d);
        }
        float mask=max(scorchShape,drip*.75);
        if(mask<.004||fade<=0.0)discard;
        if((vMode&MODE_THERMAL_BODY_HOT)!=0u){
            float core=1.0-smoothstep(.08,.69,r);
            vec3 color=mix(vec3(.83,.075,.012),vec3(1.0,.73,.19),core*heat);
            outColor=vec4(color,alpha*mask*heat*vLight*(.48+.52*core));
        }else{
            vec3 color=mix(vec3(.038,.022,.020),vec3(.27,.055,.013),heat);
            outColor=vec4(color,alpha*mask*fade*vLight*.88);
        }
        return;
    }
    // MODE_HARD_SILHOUETTE: hard-edged silhouettes keep the sprite's pixel outline.
    // MODE_STIPPLED: as the flashlight's other shadows (flashStipple in
    // lighting.glsl), the edge breaks into a 2x2 ordered dither in 4 steps.
    // Coverage spread a texel each way is held against the pattern, laid on
    // the sprite's own texels: the stipple matches the outline's pixel steps,
    // moves with the shadow so it never crawls, and widens with the shadow's
    // enlargement, the farther the wall behind the thing.
    if((vMode&MODE_STIPPLED)!=0u&&(vMode&MODE_HARD_SILHOUETTE)!=0u) {
        float spread=alpha*0.4+0.15*(shadowCoverage(vUV+vec2(1,0))+shadowCoverage(vUV-vec2(1,0))+
                                     shadowCoverage(vUV+vec2(0,1))+shadowCoverage(vUV-vec2(0,1)));
        ivec2 q=ivec2(floor(vUV))&1;
        alpha=step((float(2*(q.x^q.y)+q.y)+0.5)/4.0,spread);
    } else if((vMode&MODE_HARD_SILHOUETTE)!=0u) alpha=step(0.5,alpha);
    if(alpha<0.02) discard;
    // Square rocket fire: retain translucent colour while breaking up the
    // flat fill like the reference particle renderer. Screen-sized grain
    // stays fine when the plume passes close to the camera.
    if((vMode&4096u)!=0u){
        vec2 q=floor(gl_FragCoord.xy);
        float grain=fract(52.9829189*fract(dot(q,vec2(.06711056,.00583715))));
        // Original square fire uses coverage stippling: bright surviving pixels,
        // not a second opacity multiplier that turns the flame into pale haze.
        alpha=step(grain,alpha*vLight);
        if(alpha<.5)discard;
        outColor=vec4(vTint,1);return;
    }
    outColor=vec4(vTint,alpha*vLight);
#else
    float softness=1.0;
    float alpha=shadowCoverage(vUV)*0.4;
    alpha+=shadowCoverage(vUV+vec2(softness,0))*0.15;
    alpha+=shadowCoverage(vUV-vec2(softness,0))*0.15;
    alpha+=shadowCoverage(vUV+vec2(0,softness))*0.15;
    alpha+=shadowCoverage(vUV-vec2(0,softness))*0.15;
    float along=clamp(vUV.y/float(textureSize(image,0).y),0.0,1.0);
    outColor=vec4(0,0,0,alpha*vLight*(0.35+0.65*along));
#endif
}
