// HELLFORGE Storm Milestone B — analytic, deterministic distant sky lightning.
// Uses existing Camera.style.yzw (azimuth, bolt intensity, branch seed).
// No mesh, bolt texture, global shader uniform, gameplay actor or RNG draws.
// Angles use the world-space sky cylinder so strikes do not track camera yaw.
float hellforgeBoltLine(vec2 p,vec2 a,vec2 b,float radius) {
    vec2 d=b-a;
    float t=clamp(dot(p-a,d)/max(dot(d,d),0.000001),0.0,1.0);
    return 1.0-smoothstep(radius,radius*2.6,length(p-(a+t*d)));
}
// One stable seven-segment path with two-segment branches.
float hellforgeBoltHash(float key) {
    uint x=uint(key);
    x^=x>>16; x*=0x7feb352du; x^=x>>15; x*=0x846ca68bu; x^=x>>16;
    return float(x&65535u)/65536.0;
}
float hellforgeBoltMask(float az,float rise,float strikeAz,float seed,int layer) {
    float dx=atan(sin(az-strikeAz),cos(az-strikeAz));
    // The largest branch reaches .203 radians, including stroke falloff.
    if(abs(dx)>.24||rise<-.20||rise>1.09)return 0.0;
    float width=layer==2?.006:layer==1?.0048:.0036;
    float top=layer==2?1.04:.90;
    float bottom=layer==2?-.14:layer==1?.02:.20;
    float key=floor(seed*4096.0)*31.0;
    vec2 p=vec2(dx,rise);
    vec2 nodes[8];
    nodes[0]=vec2(0.0,top);
    float stroke=0.0;
    for(int i=1;i<8;++i) {
        float u=float(i)/7.0;
        float zig=(hellforgeBoltHash(key+float(i)*137.0)-.5)*.105;
        nodes[i]=vec2(zig+(seed-.5)*u*.08,mix(top,bottom,u));
        stroke=max(stroke,hellforgeBoltLine(p,nodes[i-1],nodes[i],width*mix(1.0,.65,u)));
    }
    for(int i=0;i<3;++i) {
        float spread=(i==1?1.0:-1.0)*(.055+.055*hellforgeBoltHash(key+float(i)*231.0));
        vec2 a=nodes[2+i];
        vec2 b=a+vec2(spread*.55,-.08);
        vec2 d=b+vec2(spread*.45,-.11);
        stroke=max(stroke,.78*hellforgeBoltLine(p,a,b,width*.55));
        stroke=max(stroke,.78*hellforgeBoltLine(p,b,d,width*.35));
    }
    return stroke;
}
vec3 hellforgeCompositeLightning(vec3 background,vec3 core,float amount) {
    return mix(background,max(background,core),clamp(amount,0.0,.95));
}
float hellforgeBoltHalo(float az,float rise,float strikeAz) {
    float dx=atan(sin(az-strikeAz),cos(az-strikeAz));
    return exp(-dx*dx/0.08)*exp(-(rise-0.46)*(rise-0.46)/0.12);
}
