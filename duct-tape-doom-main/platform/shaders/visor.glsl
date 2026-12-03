// Cosmetic glass only. All coordinates are in the actual world viewport.
float visorHash(vec2 p) { return fract(sin(dot(p,vec2(127.1,311.7)))*43758.5453); }
vec2 visorCoords(vec2 pixel,vec2 center,vec2 halfExtent) {
    return (pixel-center)/max(halfExtent,vec2(1.0));
}
float visorRadius2(vec2 q,vec2 halfExtent) {
    // Pixel-space radius normalized to the viewport diagonal (aspect compensated).
    vec2 p=q*halfExtent;return dot(p,p)/max(dot(halfExtent,halfExtent),1.0);
}
// Three local drip tracks; stable glass coordinates with slow downward flow.
vec2 visorRain(vec2 q,vec2 halfExtent,float wet,float time) {
    if(wet<=0.0)return vec2(0.0);
    vec2 p=(q*.5+.5)*vec2(24.0*halfExtent.x/max(halfExtent.y,1.0),24.0);
    float lane=floor(p.x),h=visorHash(vec2(lane,17.0));
    float x=fract(p.x)-(.23+.54*h)-.07*sin(p.y*.8+h*19.0);
    float phase=fract(p.y/(3.0+h*4.0)-time*(.19+.23*h)+h*7.0);
    float body=(1.0-smoothstep(.025,.10,abs(x)))*smoothstep(.16,.28,phase)*(1.0-smoothstep(.81,.98,phase));
    float bead=(1.0-smoothstep(.07,.22,length(vec2(x*1.9,(phase-.81)*3.0))));
    float density=smoothstep(h-.12,h+.12,wet);
    float mask=clamp((body*.45+bead*.65)*density*wet,0.0,1.0);
    return vec2(mask,clamp(x*mask*7.0,-1.0,1.0));
}
float visorContamination(vec2 q,float amount,float age,float seed) {
    if(amount<=0.0)return 0.0;
    // A few small peripheral stains, no world-space injury or particle work.
    float m=0.0;
    for(int i=0;i<7;++i){
        float f=float(i);float h=visorHash(vec2(f+2.0,seed*71.0));
        float side=h>.5?1.0:-1.0;
        vec2 center=vec2(side*(.65+.27*visorHash(vec2(f,seed+2.0))),-.75+1.35*h+min(age,8.0)*.025);
        vec2 d=(q-center)/vec2(.055+.12*h,.035+.08*visorHash(vec2(f,seed+7.0)));
        float r=length(d);float uneven=.12*sin(d.x*8.0+d.y*4.0+h*19.0);
        m=max(m,1.0-smoothstep(.65,.99,r+uneven));
    }
    return m*amount*.72*smoothstep(.45,.72,abs(q.x));
}
