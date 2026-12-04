#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
layout(set=2,binding=0) uniform sampler2D image;
layout(location=0) out vec4 outColor;
void main() {
    outColor=textureLod(image,vUV,0.0);
    if((vMode & (MODE_SCREEN|MODE_HUD_VISOR_LED))==(MODE_SCREEN|MODE_HUD_VISOR_LED)){
        outColor.a*=clamp(abs(vLight),0.0,1.0);
        if(vLight<0.0)outColor.rgb=mix(vec3(.38,.025,.035),vec3(1.0,.32,.29),max(outColor.g,outColor.b));
    }
}
