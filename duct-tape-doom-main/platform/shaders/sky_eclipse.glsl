vec3 bloodEclipseCenter(bool bloodHellRidge) {
    return bloodHellRidge?vec3(0.566719,-0.725368,0.390731):vec3(0.874620,0.0,0.484810);
}
vec3 hellBloodEclipse(vec3 ray,vec3 sky,bool bloodHellRidge,float transmission) {
    // M1 uses east at 29 degrees. On layered Blood Hell artwork, use a
    // fixed heading over the painted central ridge to show the depth.
    vec3 center=bloodEclipseCenter(bloodHellRidge);
    vec3 up=bloodHellRidge?vec3(-0.240558,0.307900,0.920505):vec3(-0.484810,0.0,0.874620);
    vec3 right=bloodHellRidge?vec3(0.788011,0.615661,0.0):vec3(0.0,1.0,0.0);
    const float radius=0.131; // Chord radius, approximately 15 degrees across.
    float distanceSquared=2.0-2.0*dot(ray,center);
    // Evaluate derivatives before the spatial cutoff.
    float edge=clamp(fwidth(distanceSquared)/(2.0*radius),0.0006,0.004);
    if(distanceSquared>=0.23*0.23)return sky;

    float distance=sqrt(max(0.0,distanceSquared));
    float offset=distance-radius;
    float disc=1.0-smoothstep(-edge,edge,offset);
    float limb=smoothstep(-0.024,0.0,offset);
    vec3 result=mix(sky,vec3(0.006,0.002,0.003)+vec3(0.028,0.004,0.003)*limb,disc);
    if(offset < -0.009)return result;

    // Integer angular frequencies meet across the angle wrap. Independent,
    // slow phase changes give the rim motion without rotating the disc.
    float angle=atan(dot(ray,up),dot(ray,right));
    float time=c.fog.w;
    float uneven=sin(5.0*angle+0.35*sin(time*0.21))+0.45*sin(13.0*angle-time*0.18);
    float filament=pow(max(0.0,sin(9.0*angle+0.8*sin(4.0*angle)+time*0.15)),5.0);
    float rim=1.0-smoothstep(0.001,0.008+0.002*uneven,abs(offset-0.002));
    float wisps=(1.0-smoothstep(0.004,0.025+0.011*filament,offset))*filament;
    float haze=1.0-smoothstep(0.006,0.23-radius,offset);
    float flicker=0.90+0.06*sin(3.0*angle+time*0.47)+0.04*sin(7.0*angle-time*0.31);
    vec3 corona=vec3(0.76,0.18,0.064)*rim*(0.78+0.13*uneven)*flicker;
    corona+=vec3(0.24,0.040,0.016)*wisps+vec3(0.12,0.019,0.021)*haze*haze;
    return result+corona*(1.0-disc)*transmission;
}

// Radiance is separate from sky color and remains in floating point during
// selective extraction. Chord distance is anchored to the canonical source.
struct EclipseRadiance { vec3 light; float disc; };
EclipseRadiance enhancedEclipse(vec3 ray,bool ridge,float transmission,vec4 options) {
    const float radius=.131;
    vec3 center=bloodEclipseCenter(ridge);
    vec3 up=ridge?vec3(-.240558,.307900,.920505):vec3(-.484810,0,.874620);
    vec3 right=ridge?vec3(.788011,.615661,0):vec3(0,1,0);
    float d2=max(0.0,2.0-2.0*dot(ray,center));
    float aa=clamp(fwidth(d2)/(2.0*radius*radius),.004,.035);
    float r=sqrt(d2)/radius;
    float disc=1.0-smoothstep(1.0-aa,1.0+aa,r);
    float horror=step(1.5,options.x);
    float limit=mix(3.6,4.0,horror);
    if(r>=limit||r<1.0-aa)return EclipseRadiance(vec3(0),disc);
    float a=atan(dot(ray,up),dot(ray,right));
    float t=c.fog.w*options.w;
    float u=max(0.0,r-1.0);
    float curve=a+.19*u*sin(3.0*a+.035*t)+.07*u*u;
    float groups=pow(.5+.5*sin(3.0*a+.7*sin(2.0*a)+.018*t),3.0);
    float strands=pow(.5+.5*sin(17.0*curve+.4*sin(7.0*a-.025*t)),5.0);
    float fine=pow(.5+.5*sin(43.0*curve+.7*sin(11.0*a+.032*t)),7.0);
    float rimDistance=(u-.012)/max(.028,aa);
    float rim=exp(-rimDistance*rimDistance);
    float inner=exp(-u*4.5)*(.35+.45*strands+.20*fine);
    float streamer=exp(-u/(.24+.83*groups))*(.20+.65*strands+.15*fine);
    float prominenceDistance=(u-.09)/.055;
    float prominence=pow(.5+.5*sin(7.0*a+1.3*sin(3.0*a)+.04*t),24.0)*exp(-prominenceDistance*prominenceDistance);
    float haze=exp(-u*1.8)*(.45+.55*groups);
    vec3 hot=vec3(1.0,.81,.55)*rim*2.4;
    vec3 plasma=vec3(1.0,.29,.075)*inner*1.6;
    vec3 rays=mix(vec3(1,.42,.16),vec3(1,.13,.075),horror)*streamer*.90;
    vec3 air=mix(vec3(.68,.075,.055),vec3(.88,.035,.075),horror)*haze*.48;
    vec3 light=(hot+plasma+rays+air+vec3(1,.07,.025)*prominence*.65);
    light*=clamp(transmission,0.0,1.0)*clamp(options.z,.25,2.0)*(1.0-disc);
    light*=1.0-smoothstep(limit-.55,limit,r);
    return EclipseRadiance(light,disc);
}
