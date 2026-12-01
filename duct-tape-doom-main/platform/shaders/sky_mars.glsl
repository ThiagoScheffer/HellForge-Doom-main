// Optional fixed, angularly sized Mars. The same existing noise texture
// supplies procedural mineral/dust variation; no new sampler or world light.
// The phase is an artistic clock-linked approximation, not an ephemeris.
vec3 marsCenter() {
    return sunDirectionFromAngles(-0.9,celestialOptions.y>0.25?0.75:0.65);
}
float marsDiskMask(vec3 ray) {
    float edge=cos(celestialOptions.y);
    return smoothstep(edge-0.0006,edge+0.0006,dot(ray,marsCenter()));
}
vec3 skyMars(vec3 sky,vec3 ray) {
    if(celestialOptions.z<=0.0)return sky;
    vec3 center=marsCenter();
    float mask=marsDiskMask(ray);
    if(mask<=0.0)return sky;
    vec3 right=normalize(cross(vec3(0,0,1),center));
    vec3 up=cross(center,right);
    vec2 p=vec2(dot(ray,right),dot(ray,up))/sin(celestialOptions.y);
    p/=max(1.0,length(p));
    vec3 n=vec3(p,sqrt(max(0.0,1.0-dot(p,p))));
    vec2 uv=vec2(atan(n.x,n.z)/6.2831853+.5,asin(clamp(n.y,-1.0,1.0))/3.14159265+.5);
    float broad=textureLod(skyCloudPattern,uv*2.1+vec2(.27,.41),0.0).r;
    float detail=textureLod(skyCloudPattern,uv*8.3+vec2(.64,.19),0.0).r;
    float dust=smoothstep(.34,.69,broad*.8+detail*.2);
    vec3 ground=mix(vec3(.25,.105,.071),vec3(.79,.40,.21),dust);
    ground*=.85+.30*detail;
    float cap=smoothstep(.88,.98,abs(n.y+.025*(detail-.5)));
    ground=mix(ground,vec3(.88,.80,.70),cap*.80);
    float phase=clamp(celestialOptions.w,0.0,1.0);
    vec3 light=normalize(vec3(mix(1.0,.52,phase),.23,mix(-.28,.83,phase)));
    float illumination=.018+.982*smoothstep(-.035,.12,dot(n,light))*max(dot(n,light),0.0);
    vec3 color=ground*illumination;
    // A thin dusty limb, not a glowing star; dark side stays opaque.
    color+=vec3(.17,.070,.025)*pow(1.0-n.z,5.0)*max(dot(n,light),0.0);
    return mix(sky,color*sqrt(skyEmissionGain()),mask*celestialOptions.z);
}
