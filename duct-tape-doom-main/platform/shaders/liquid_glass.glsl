#ifndef DOOM_LIQUID_GLASS_GLSL
#define DOOM_LIQUID_GLASS_GLSL
// Original window pixel simulation shared without changing its math.
float liquidHash(vec2 p,uint seed) {
    uvec2 q=uvec2(ivec2(floor(p))+32768);
    uint h=q.x*73856093u^q.y*19349663u^seed;
    // Chris Wellons' lowbias32 (hash-prospector, public domain).
    h^=h>>16u;h*=0x7feb352du;h^=h>>15u;h*=0x846ca68bu;h^=h>>16u;
    return float(h&0xffffffu)/16777216.0;
}
float liquidBead(vec2 cell,float t,uint seed,float wet,out vec2 at) {
    at=vec2(-1e4);
    if(liquidHash(cell,seed^0x2a1d64f3u)>wet*0.22) return 0.0;
    float period=4.0+5.0*liquidHash(cell,seed^0x6b43a9b5u),clock=t+liquidHash(cell,seed^0x1e3779b1u)*period;
    float cycle=floor(clock/period);
    if(clock-cycle*period>period*0.85) return 0.0;
    at=cell*vec2(5,6)+floor(vec2(liquidHash(cell+cycle*13.0,seed^0x4cf5ad43u)*5.0,1.0+liquidHash(cell+cycle*17.0,seed^0x7a2b3c4du)*5.0));
    return 1.0;
}
float liquidRunner(float x,float y,float top,float t,uint seed,float wet) {
    float column=floor(x/7.0);
    for(int k=-1;k<=1;++k) {
        float col=column+float(k);
        if(liquidHash(vec2(col,7),seed)>wet*0.7) continue;
        float period=3.0+5.0*liquidHash(vec2(col,8),seed),clock=t+liquidHash(vec2(col,9),seed)*period;
        float cycle=floor(clock/period),age=clock-cycle*period;
        float speed=12.0+14.0*liquidHash(vec2(col,cycle),seed^0x5d0f1a2bu);
        float head=top-1.0-floor(age*speed);
        if(head<-2.0) continue;
        float shift=floor(liquidHash(vec2(col,floor(y/5.0)+cycle*31.0),seed^0x3c1f9e77u)*3.0)-1.0;
        float base=col*7.0+1.0+floor(liquidHash(vec2(col,cycle+50.0),seed)*5.0);
        if(x!=base+shift) continue;
        if(y==head) return 1.0;
        if(y==head-1.0) return -1.0;
        if(y>head&&y<head+10.0&&liquidHash(vec2(x,y+cycle*7.0),seed^0x18a4c3e9u)<0.5*(1.0-(y-head)/10.0)) return 0.5;
    }
    return 0.0;
}
float liquidRainOnGlass(vec2 texel,vec2 extent,bool flipped,uint seed,float wet,float time) {
    float x=floor(flipped?extent.x-texel.x:texel.x),y=floor(texel.y);
    float t=floor(time*35.0)/35.0;
    float run=liquidRunner(x,y,floor(extent.y),t,seed,wet);
    if(run!=0.0) return run;
    vec2 at;
    if(liquidBead(floor(vec2(x/5.0,y/6.0)),t,seed,wet,at)>0.0&&at==vec2(x,y)) return 1.0;
    if(liquidBead(floor(vec2(x/5.0,(y+1.0)/6.0)),t,seed,wet,at)>0.0&&at==vec2(x,y+1.0)) return -1.0;
    return 0.0;
}
// Continuous lens variant for the screen-space visor. A cell-local lens
// contributes two-dimensional displacement, a bright rim and a dark edge.
// All distances are in the cell's square coordinate space.
vec4 liquidLens(vec2 delta,vec2 radius,float strength) {
    vec2 d=delta/max(radius,vec2(.001));
    float r=length(d);
    if(r>=1.15||strength<=0.0)return vec4(0);
    float core=1.0-smoothstep(.55,1.0,r);
    float rim=smoothstep(.64,.91,r)*(1.0-smoothstep(.96,1.15,r));
    float facing=clamp(d.y*.55+.45,0.0,1.0);
    vec2 bend=-d*core*strength;
    return vec4(bend,rim*(.25+.75*facing)*strength,rim*(.85-.55*facing)*strength);
}
vec4 liquidVisorBeads(vec2 p,float time,uint seed,float wet) {
    vec2 cell=floor(p);
    float h=liquidHash(cell,seed^0x2a1d64f3u);
    // Fade thresholds avoid abrupt population changes during drying.
    float live=smoothstep(h-.035,h+.035,wet*.76);
    if(live<=0.0)return vec4(0);
    float period=4.0+5.0*liquidHash(cell,seed^0x6b43a9b5u);
    float clock=time+liquidHash(cell,seed^0x1e3779b1u)*period;
    float cycle=floor(clock/period),age=clock-cycle*period;
    float life=smoothstep(0.0,.22,age)*(1.0-smoothstep(period*.76,period*.93,age));
    vec2 center=vec2(.31)+.38*vec2(liquidHash(cell+cycle*13.0,seed^0x4cf5ad43u),liquidHash(cell+cycle*17.0,seed^0x7a2b3c4du));
    float r=.075+.13*liquidHash(cell+cycle*23.0,seed^0x51ed27u);
    vec2 radius=vec2(r,r*(1.0+.28*liquidHash(cell,seed^0x9e3779b9u)));
    return liquidLens(fract(p)-center,radius,live*life*sqrt(wet));
}
// One local lane (with margin inside its bounds), distinct running head and
// fading residual trail. Once shelter is entered no new cycle can start.
vec4 liquidVisorRunner(vec2 p,float time,float lastSupply,uint seed,float wet) {
    float lane=floor(p.x),h=liquidHash(vec2(lane,7),seed);
    float live=smoothstep(h-.035,h+.035,wet*.72);
    if(live<=0.0)return vec4(0);
    float period=3.5+4.5*liquidHash(vec2(lane,8),seed);
    float phase=liquidHash(vec2(lane,9),seed)*period;
    float clock=time+phase,cycle=floor(clock/period),birth=cycle*period-phase;
    if(birth>lastSupply+1e-4)return vec4(0);
    float age=clock-cycle*period;
    float speed=.21+.19*liquidHash(vec2(lane,cycle),seed^0x5d0f1a2bu);
    float head=-.04+age*speed;
    if(head>1.24)return vec4(0);
    float base=.28+.44*liquidHash(vec2(lane,cycle+50.0),seed);
    // Slow lateral deviations, always inside this lane.
    float x=fract(p.x)-base-.055*sin(p.y*38.0+h*17.0);
    float y=p.y-head;
    float strength=live*sqrt(wet);
    vec4 result=liquidLens(vec2(x,y),vec2(.105,.018),strength);
    float reach=.09+.09*liquidHash(vec2(lane,cycle+31.0),seed);
    float tail=(1.0-smoothstep(.008,.040,abs(x)))*smoothstep(-reach,-reach*.65,y)*(1.0-smoothstep(-.006,.006,y));
    float breakup=.48+.52*liquidHash(vec2(lane,floor(p.y*92.0)+cycle*7.0),seed^0x18a4c3e9u);
    result.xy+=vec2(-x*7.0,0.0)*tail*strength*.32;
    result.z=max(result.z,tail*strength*.37*breakup);
    result.w=max(result.w,tail*strength*.21);
    return result;
}
#endif
