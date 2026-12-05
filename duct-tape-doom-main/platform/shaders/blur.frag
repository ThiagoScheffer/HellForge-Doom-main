#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
layout(set=2,binding=0) uniform sampler2D image;
layout(std140,set=3,binding=0) uniform BlurKernel { vec4 axis; vec4 weights; };
layout(location=0) out vec4 outColor;
vec4 lensVisibilitySample(sampler2D image,vec4 probe,vec2 expected) {
        // One 1x1 viewport per projected source. Never interpolate packed
        // depth/source tags. Nine solar or 25 artificial point probes.
        ivec2 size=textureSize(image,0);
        vec3 sum=vec3(0.0);float count=0.0;
        bool solar=expected.x<0.0,sprite=expected.y<0.0&&!solar;
        int radius=solar?1:2;float total=float((radius*2+1)*(radius*2+1));
        for(int y=-radius;y<=radius;++y)for(int x=-radius;x<=radius;++x) {
            vec2 at=probe.xy+vec2(x,y)*probe.zw;
            if(any(lessThan(at,vec2(0.0)))||any(greaterThanEqual(at,vec2(1.0))))continue;
            vec4 m=texelFetch(image,ivec2(at*vec2(size)),0);
            bool match=solar?m.a<-.5:(sprite?m.a>2.0:m.a>0.0&&m.a<2.0);
            if(!solar)match=match&&abs((m.a-(sprite?2.0:0.0))*1024.0-expected.x)<=abs(expected.y);
            if(match){sum+=max(m.rgb,vec3(0.0));count+=1.0;}
        }
        float coverage=count/total;
    // Keep solar metering identical. A small bright fixture should still
    // flare when a handful of actual luminous samples survive occlusion.
    return vec4(solar?sum/total:sum/max(count,1.0)*sqrt(coverage),coverage);
}
void main() {
    if(weights.w<-.5) {outColor=lensVisibilitySample(image,axis,weights.xy);return;}
    vec2 inner=axis.xy*axis.z,outer=axis.xy*axis.w;
    // Preserve the RGB blur and filter the isolated solar signal with the
    // very same taps. Mip generation then meters visible solar energy.
    vec4 glow=textureLod(image,vUV,0.0)*weights.x;
    glow+=(textureLod(image,vUV+inner,0.0)+
           textureLod(image,vUV-inner,0.0))*weights.y;
    glow+=(textureLod(image,vUV+outer,0.0)+
           textureLod(image,vUV-outer,0.0))*weights.z;
    outColor=glow;
}
