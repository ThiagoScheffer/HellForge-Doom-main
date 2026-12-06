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

#include "liquid_glass.glsl"
#include "bcont_atlas.glsl"
// Use a virtual 540-row pixel grid. Even at high output resolution the
// droplets remain consistent with the retro texture presentation.
vec4 visorLiquidRain(vec2 q,vec2 extent,float wet,float time,float lastSupply,int quality) {
    if(wet<=.0001)return vec4(0);
    vec2 uv=q*.5+.5;
    float stepSize=max(1.0,extent.y/540.0);
    uv=(floor(uv*extent/stepSize)+.5)*stepSize/extent;
    float aspect=extent.x/max(extent.y,1.0);
    float beadTime=min(time,lastSupply);
    vec4 result=liquidVisorBeads(uv*vec2(29.0*aspect,29.0),beadTime,0x46ab513du,wet);
    if(quality>=2) {
        vec4 small=liquidVisorBeads(uv*vec2(54.0*aspect,54.0)+vec2(.37,.18),beadTime,0x5d0f1a2bu,wet*.75);
        result.xy+=small.xy*.58;result.zw=max(result.zw,small.zw*.8);
    }
    if(quality>=3) {
        vec4 large=liquidVisorBeads(uv*vec2(16.0*aspect,16.0)+vec2(.19,.53),beadTime,0x18a4c3e9u,wet*.65);
        result.xy+=large.xy*.8;result.zw=max(result.zw,large.zw);
    }
    vec4 run=liquidVisorRunner(vec2(uv.x*24.0*aspect,uv.y),time,lastSupply,0x6b43a9b5u,wet);
    return vec4(clamp(result.xy+run.xy,vec2(-1),vec2(1)),max(result.zw,run.zw));
}
float bcontMask(int variant,vec2 uv) {
    if(any(lessThan(uv,vec2(0)))||any(greaterThan(uv,vec2(1))))return 0.0;
    vec2 size=bcontSize[variant];
    // Exact padded atlas rectangles. Mask has a zero-valued one-texel border.
    vec2 atlasPixel=vec2(2.0,2.0+float(variant)*132.0)+uv*size;
    return textureLod(visorAtlas,atlasPixel/vec2(textureSize(visorAtlas,0)),0.0).r;
}
// Anchored blood runoff: identical ease-out law to wall drips, in screen
// space with an independent leading bead. No motion of the source stamp.
float bcontRunoff(vec2 uv,vec2 anchor,float age,float lengthScale,float width) {
    float t=clamp(floor(max(0.0,age-.3)*35.0/4.0)*4.0/35.0/3.0,0.0,1.0);
    float reach=lengthScale*(1.0-(1.0-t)*(1.0-t));
    if(reach<=0.001)return 0.0;
    vec2 d=uv-anchor;
    float bend=.012*sin(d.y*17.0+anchor.x*23.0)*clamp(d.y*5.0,0.0,1.0);
    float x=d.x-bend;
    float tail=(1.0-smoothstep(width*.55,width,abs(x)))*step(0.0,d.y)*(1.0-smoothstep(reach-.012,reach+.004,d.y));
    float bead=1.0-smoothstep(.65,1.0,length(vec2(x/(width*1.65),(d.y-reach)/.021)));
    return max(tail*.77,bead*.94);
}
vec3 bcontTint(int tint) {
    if(tint==1)return vec3(.045,.105,.42);
    if(tint==2)return vec3(.07,.31,.085);
    if(tint==4)return vec3(.065,.046,.072);
    if(tint==5)return vec3(.48,.014,.045);
    return vec3(.40,.035,.048);
}
vec3 visorBcontComposite(vec3 color,vec2 q,vec2 halfExtent) {
    // Center remains clear even when the accumulated layers overlap.
    float aimMask=smoothstep(.24,.48,length(q));
    if(aimMask<=0.0)return color;
    float used=0.0;
    for(int i=0;i<4;++i) {
        vec4 st=visorStainPos[i],data=visorStainData[i];
        if(data.x<=.0001||st.w<=0.0)continue;
        int variant=clamp(int(data.z+.5),0,3);
        vec2 halfSize=vec2(abs(st.z)*bcontSize[variant].x/bcontSize[variant].y*halfExtent.y/max(1.0,halfExtent.x),st.w);
        vec2 uv=(q-st.xy)/(2.0*halfSize)+.5;
        if(st.z<0.0)uv.x=1.0-uv.x;
        if(uv.x<-.07||uv.x>1.07||uv.y<0.0||uv.y>1.75)continue;
        float coverage=bcontMask(variant,uv);
        if(visorLiquid.w>.5) {
            vec4 anchors=bcontAnchors[variant];
            coverage=max(coverage,bcontRunoff(uv,anchors.xy,data.y,.51,.012));
            coverage=max(coverage,bcontRunoff(uv,anchors.zw,data.y,.36,.009));
        }
        float opacity=clamp(coverage*data.x*aimMask,0.0,.91);
        // Cap total coverage, not just individual layers.
        opacity=min(opacity,max(0.0,(.94-used)/max(1.0-used,.001)));
        if(opacity<=0.0)continue;
        vec3 tint=bcontTint(int(data.w+.5));
        float luma=dot(color,vec3(.299,.587,.114));
        vec3 pigment=tint*(.42+.58*min(luma,1.0)) + color*.10;
        if(int(data.w+.5)==5) pigment+=vec3(.16,.012,.018)*coverage*(1.0-smoothstep(0.0,3.0,data.y));
        color=mix(color,pigment,opacity);
        used+=opacity*(1.0-used);
    }
    return color;
}

// HELLFORGE death visor: stable fractures and gravity-aligned blood tracks.
// Coordinates use viewport height, so a circular impact stays circular.
float hfDeathSegment(vec2 p,vec2 a,vec2 b){
    vec2 d=b-a;return length(p-a-d*clamp(dot(p-a,d)/max(dot(d,d),1e-6),0.0,1.0));
}
vec3 hfDeathVisor(vec3 scene,vec2 q,vec2 extent,float broken,float blood){
    if(broken<=0.0&&blood<=0.0)return scene;
    float aspect=extent.x/max(extent.y,1.0);
    vec2 p=q*vec2(aspect,1.0);
    // Snap the artwork to the same stable retro grid at all render scales.
    p=(floor(p*270.0)+.5)/270.0;
    vec2 origin=vec2(-.51*aspect,-.37);
    float crack=10.0;
    for(int i=0;i<7;++i){
        float k=float(i),h=visorHash(vec2(k,61.0));
        float angle=k*.8975979+(h-.5)*.32;
        vec2 dir=vec2(cos(angle),sin(angle));
        vec2 a=origin+dir*(.18+.14*h),b=a+vec2(cos(angle+.24),sin(angle+.24))*(.25+.35*h);
        vec2 end=b+vec2(cos(angle-.28),sin(angle-.28))*(.45+.5*h);
        crack=min(crack,hfDeathSegment(p,origin,a));
        crack=min(crack,hfDeathSegment(p,a,b));
        crack=min(crack,hfDeathSegment(p,b,end));
        vec2 branch=a+vec2(cos(angle-.8),sin(angle-.8))*(.16+.21*h);
        crack=min(crack,hfDeathSegment(p,a,branch));
        // Short polygonal bridges near the impact, rather than a regular grid.
        float next=(k+1.0)*.8975979;
        vec2 bridge=origin+vec2(cos(next),sin(next))*(.19+.08*h);
        crack=min(crack,hfDeathSegment(p,a,bridge));
    }
    float shade=(1.0-smoothstep(.002,.012,crack))*broken;
    float glint=(1.0-smoothstep(.0015,.0045,abs(crack-.006)))*broken;
    scene*=1.0-.65*shade;
    scene=mix(scene,vec3(.65,.75,.79),glint*.66);
    // Persistent peripheral splashes and downward streaks. The center is
    // deliberately less opaque so the death scene and HUD remain readable.
    float stain=0.0;
    for(int i=0;i<8;++i){
        float k=float(i),h=visorHash(vec2(k,29.0)),h2=visorHash(vec2(k,73.0));
        float side=i%2==0?-1.0:1.0;
        vec2 a=vec2(side*aspect*(.35+.56*h),-1.02+.4*h2);
        float y=p.y-a.y,dx=p.x-a.x-.025*sin(y*9.0+k);
        float reach=.19+blood*(.42+.98*h);
        float width=.025+.075*h2;
        float trail=(1.0-smoothstep(width*.35,width,abs(dx)))*smoothstep(-.035,.04,y)*(1.0-smoothstep(reach-.065,reach,y));
        vec2 drop=vec2(dx,y-reach)/vec2(width*.85,.065+.05*h);
        float bead=1.0-smoothstep(.65,1.0,length(drop));
        vec2 splash=vec2(dx,y)/vec2(width*2.9,.14+.12*h);
        float splat=1.0-smoothstep(.58,.98,length(splash)+.10*sin(splash.x*11.0+splash.y*7.0));
        stain=max(stain,max(trail*.68,max(bead*.85,splat)));
    }
    float edge=smoothstep(.40,1.1,abs(q.x))*.24;
    float cover=clamp((stain*.83+edge)*blood,0.0,.86);
    return mix(scene,vec3(.135,.008,.014)+scene*vec3(.19,.035,.04),cover);
}
