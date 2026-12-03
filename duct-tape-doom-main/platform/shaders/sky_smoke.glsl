// Shared Burning City / Industrial plume kernel.
float skyEffectNoise(vec2 uv,float phase) {
    return textureLod(skyCloudPattern,uv+vec2(phase,phase*.37),0.0).r;
}

float skySmokeDensity(SkyFireSource source,vec2 local,float time,float wind) {
    if(source.smoke.z<=0.0)return 0.0;
    float h=local.y/source.smoke.y;
    if(h<=0.0||h>=1.0)return 0.0;

    float phase=source.motion.z, turbulence=source.motion.y;
    float x=local.x/source.smoke.x;
    if(turbulence<0.0) {
        if(abs(x)>=1.20)return 0.0;
        float lateral=1.0-smoothstep(.30,1.20,abs(x));
        float vertical=smoothstep(0.0,.24,h)*(1.0-smoothstep(.34,1.0,h));
        float drift=time*(.013+.036*wind*source.motion.x);
        float rise=h*1.55-time*source.smoke.w*.11;
        float broad=skyEffectNoise(vec2(x*.62-drift,rise),phase);
        float roll=skyEffectNoise(vec2(x*1.28-drift*.54,rise*1.68),phase+.41);
        return smoothstep(.17,.76,mix(broad,roll,.21))*lateral*vertical*source.smoke.z;
    }
    // Wind sweeps the top farther than the base. The slower lateral roll
    // changes the silhouette as new billows emerge.
    float lean=wind*source.motion.x*h*(.14+.60*h);
    float roll=sin(h*8.4-time*.55+phase*skyTurns)*turbulence*h*.45;
    float width=mix(.36,.96,smoothstep(0.0,.79,h));
    float across=(x-lean-roll)/width;
    if(abs(across)>1.32)return 0.0;

    float rising=h*.95-time*source.smoke.w*.089;
    float broad=skyEffectNoise(vec2(x*.47+rising*.35,rising-x*.27),phase);
    vec2 rollField=vec2(x*.91+(broad-.5)*.38+rising*.61,rising*2.31-x*.56);
    float detail=skyEffectNoise(rollField,phase+.31);
    float mass=mix(broad,detail,.28);
    float edge=abs(across)+(mass-.56)*(.86+turbulence);
    float envelope=1.0-smoothstep(.37,1.04,edge);
    float billows=smoothstep(.29+smoothstep(.46,.98,h)*.11,.65,mass);
    float vertical=smoothstep(0.0,.095,h)*(1.0-smoothstep(.63,1.0,h));
    return clamp((.40+.72*billows)*envelope*vertical*source.smoke.z,0.0,1.0);
}

