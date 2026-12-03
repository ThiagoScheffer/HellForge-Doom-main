// Dystopian Ambient 1.0. Original modular procedural facade artwork.
// No map actors, geometry, CPU simulation, extra samplers or gameplay RNG.
struct DystopianSample { vec3 color; vec3 emission; float coverage; };
struct DystopianPalette { vec3 air; vec3 wall; vec3 warm; vec3 cool; float extinction; };
DystopianPalette dystopianPalette(int profile) {
    if(profile==2)return DystopianPalette(vec3(.35,.23,.12),vec3(.095,.069,.052),vec3(1.0,.53,.15),vec3(.83,.81,.60),.70);
    if(profile==3)return DystopianPalette(vec3(.19,.32,.40),vec3(.042,.071,.095),vec3(1.0,.34,.095),vec3(.49,.80,.92),1.0);
    if(profile==4)return DystopianPalette(vec3(.12,.32,.36),vec3(.035,.075,.085),vec3(1.0,.30,.10),vec3(.46,.88,.85),.80);
    if(profile==5) {
        if(dystopianPass.y>.5)return DystopianPalette(vec3(.24,.31,.26),vec3(.075,.083,.070),vec3(1.0,.50,.12),vec3(.80,.85,.62),.92);
        return DystopianPalette(vec3(.32,.26,.15),vec3(.079,.078,.058),vec3(1.0,.50,.12),vec3(.80,.85,.62),.92);
    }
    if(profile==7)return DystopianPalette(vec3(.52,.105,.055),vec3(.10,.026,.018),vec3(1.0,.20,.035),vec3(.60,.055,.025),.85);
    return DystopianPalette(vec3(.12,.14,.19),vec3(.085,.09,.105),vec3(1.0,.56,.18),vec3(.66,.77,.93),0.0);
}
uint dystopianHash(uint x) {
    x^=x>>16u;x*=0x7feb352du;x^=x>>15u;x*=0x846ca68bu;return x^(x>>16u);
}
float dystopianRand(uint key,uint channel) {
    return float(dystopianHash(key+channel*0x9e3779b9u)&0x00ffffffu)/16777216.0;
}
// Signed distances in cell-normalized units. No divergent derivatives:
// the angular footprint is computed once before the architecture branch.
float dystopianBox(vec2 p,vec2 center,vec2 halfSize) {
    vec2 d=abs(p-center)-halfSize;
    return max(d.x,d.y); // square facade corners, cheap Chebyshev distance
}
float dystopianMask(float sd,float aa) {return 1.0-smoothstep(-aa,aa,sd);}
float dystopianRect(vec2 p,vec2 center,vec2 halfSize,float aa) {
    return dystopianMask(dystopianBox(p,center,halfSize),aa);
}
DystopianSample dystopianOver(DystopianSample back,DystopianSample front) {
    return DystopianSample(back.color*(1.0-front.coverage)+front.color,
        back.emission*(1.0-front.coverage)+front.emission,
        front.coverage+back.coverage*(1.0-front.coverage));
}
#include "sky_dystopian_art.glsl"
#include "sky_inferno.glsl"

DystopianSample dystopianLayer(vec2 direction,int layer,int profile,DystopianPalette pal,
    float footprint,vec3 eyeBasis,float haze) {
    DystopianSample empty=DystopianSample(vec3(0.0),vec3(0.0),0.0);
    // Each ring makes exactly one turn; no fourfold stock sky repetition.
    int count=layer==0?36:layer==1?24:16;
    float cell=fract(-direction.x/skyTurns)*float(count);
    int index=int(floor(cell));
    uint key=dystopianHash(uint(index)+uint(layer)*131u+uint(profile)*809u+uint(dystopianOptions.w)*4099u);
    float occupancy=profile==4?.66:profile==3?.30:profile==5?.46:.37;
    occupancy=clamp(occupancy+.16*dystopian.z+(layer==0?.14:0.0),.1,.97);
    // One landmark per ring remains present even on the sparsest setting.
    // Its location varies by profile, not by the map-specific seed.
    bool landmark=index==(profile*7+layer*11)%count;
    if(!landmark&&dystopianRand(key,1u)>occupancy)return empty;
    if(landmark)key=dystopianHash(uint(profile)*701u+uint(layer)*317u);
    float width=mix(.25,.64,dystopianRand(key,2u));
    float height=mix(.32,.90,dystopianRand(key,3u));
    float angularHeight=layer==0?.26:layer==1?.42:.55;
    if(profile==4){height*=1.16;width*=.82;}
    if(profile==3)width*=.78;
    if(profile==6)height*=.72;
    if(landmark){height=.99;width=.62;}
    float base=layer==0?-.075:layer==1?-.12:-.23;
    vec2 p=vec2(fract(cell)-.5,(direction.y-base)/angularHeight);
    float aa=clamp(footprint*max(float(count)/skyTurns,1.0/angularHeight)*.7,.001,.035);
    if(p.y<-.13||p.y>1.25)return empty;
    int kind=int(dystopianRand(key,4u)*6.0);
    if(profile==2)kind=kind==3||kind==4?1:kind;
    if(profile==3)kind=kind%3==0?0:kind%3==1?2:5;
    if(profile==4)kind=kind==3||kind==4?0:kind;
    if(profile==5)kind=kind%2==0?3:4;
    if(profile==6)kind=kind%2==0?1:5;
    if(landmark)kind=profile==5?3:profile==6?5:0;
    // The width of the side wall responds to transverse camera movement.
    float sideShift=clamp(eyeBasis.y/3600.0,-.085,.085)*float(count)/8.0;
    float sideWidth=clamp(.065+sideShift,.018,.13);
    float bodyHeight=height,bodyWidth=width;
    if(kind==1||kind==5){bodyHeight=height*.55;bodyWidth=min(.78,width*1.35);}
    if(kind==2){bodyWidth=width*.40;bodyHeight=height*.96;}
    if(kind==4){bodyWidth=width*.48;bodyHeight=height*.78;}
    vec2 center=vec2(-sideWidth*.5,bodyHeight*.5);
    vec2 halfSize=vec2(bodyWidth*.5,bodyHeight*.5);
    float front=dystopianRect(p,center,halfSize,aa);
    float side=dystopianRect(p,vec2(center.x+halfSize.x+sideWidth*.5,center.y),vec2(sideWidth*.5,halfSize.y),aa);
    // Six silhouette families: stepped tower, terminal, antenna, cooling
    // tower, stack complex, raised outpost. All stay inside their ring cell.
    float roof=0.0,detail=0.0;
    if(kind==0) {
        roof=dystopianRect(p,vec2(center.x,bodyHeight+.055),vec2(bodyWidth*.31,.055),aa);
        detail=dystopianRect(p,vec2(center.x,bodyHeight+.125),vec2(.011,.075),aa);
    } else if(kind==1) {
        roof=dystopianRect(p,vec2(center.x,bodyHeight+.034),vec2(bodyWidth*.55,.034),aa);
        detail=dystopianRect(p,vec2(center.x-bodyWidth*.29,.13),vec2(.032,.13),aa);
    } else if(kind==2) {
        roof=dystopianRect(p,vec2(center.x,bodyHeight+.025),vec2(bodyWidth*.85,.025),aa);
        detail=dystopianRect(p,vec2(center.x,bodyHeight+.105),vec2(.010,.10),aa);
        detail=max(detail,dystopianRect(p,vec2(center.x,bodyHeight+.085),vec2(.074,.008),aa));
        detail=max(detail,dystopianRect(p,vec2(center.x,bodyHeight+.145),vec2(.047,.006),aa));
        front*=.80+.20*dystopianRect(p,center,vec2(bodyWidth*.26,halfSize.y),aa);
    } else if(kind==3) {
        // A cooling tower's waist is narrower than its top and foot.
        float t=clamp(p.y/max(bodyHeight,.01),0.0,1.0);
        float w=bodyWidth*(.33+.25*pow(abs(2.0*t-1.0),1.7));
        front=dystopianMask(max(abs(p.x-center.x)-w,max(-p.y,p.y-bodyHeight)),aa);
        side=0.0;
        roof=dystopianRect(p,vec2(center.x,bodyHeight),vec2(bodyWidth*.58,.019),aa);
    } else if(kind==4) {
        roof=dystopianRect(p,vec2(center.x,bodyHeight+.019),vec2(bodyWidth*.60,.019),aa);
        detail=dystopianRect(p,vec2(center.x+bodyWidth*.89,bodyHeight*.36),vec2(bodyWidth*.35,bodyHeight*.36),aa);
    } else {
        // A raised laboratory with dark space under its overhanging volume.
        front=dystopianRect(p,vec2(center.x,bodyHeight*.69),vec2(halfSize.x,bodyHeight*.31),aa);
        side=dystopianRect(p,vec2(center.x+halfSize.x+sideWidth*.5,bodyHeight*.69),vec2(sideWidth*.5,bodyHeight*.31),aa);
        detail=max(dystopianRect(p,vec2(center.x-bodyWidth*.28,bodyHeight*.19),vec2(.027,bodyHeight*.19),aa),
                   dystopianRect(p,vec2(center.x+bodyWidth*.28,bodyHeight*.19),vec2(.027,bodyHeight*.19),aa));
    }
    // Earth and Phobos get occasional adjoining annexes/skybridges inside
    // their cell; the gaps remain empty and reveal the more distant ring.
    if((profile==4||profile==2)&&kind==0&&dystopianRand(key,15u)<.46) {
        float annexX=-.34,annexH=bodyHeight*.55;
        float annex=dystopianRect(p,vec2(annexX,annexH*.5),vec2(.075,annexH*.5),aa);
        float bridgeY=annexH*.73;
        float bridge=dystopianRect(p,vec2((annexX+center.x)*.5,bridgeY),
            vec2(abs(center.x-annexX)*.5,.022),aa);
        detail=max(detail,max(annex,bridge));
    }
    float shape=max(max(front,side),max(roof,detail));
    vec3 wall=pal.wall*mix(.72,1.22,dystopianRand(key,5u));
    wall*=mix(.58,1.0,front);
    if(dystopian.y>=3.0) {
        // Broad structural bands, rather than noisy individual random pixels.
        float rib=1.0-smoothstep(.07,.15,abs(fract((p.x-center.x)*13.0)-.5));
        float slab=1.0-smoothstep(.04,.12,abs(fract(p.y*11.0)-.5));
        wall*=1.0-.13*rib-.12*slab;
    }
    // No window emission on reactor towers or stacks. Other building types
    // use stable floor/column IDs, with entire dark floors and grouped circuits.
    vec3 light=vec3(0.0);vec3 scatter=vec3(0.0);
    float time=dystopianOptions.z>.5?c.fog.w:0.0;
    int power=int(dystopian.w);
    float litRatio=power==0?.82:power==1?.28:power==2?.05:0.0;
    if(dystopianOptions.x>.5&&power!=3) {
        if((kind==0||kind==1||kind==5)&&front>0.0) {
            vec2 grid=vec2((p.x-center.x+halfSize.x)*18.0,p.y*19.0);
            ivec2 room=ivec2(floor(grid));
            uint floorKey=dystopianHash(key+uint(max(room.y,0))*37u);
            uint roomKey=dystopianHash(floorKey+uint(max(room.x,0))*173u);
            float group=dystopianRand(floorKey,7u);
            float circuitOn=step(group,litRatio)*step(dystopianRand(roomKey,8u),.80);
            if(dystopianOptions.z>.5&&dystopianRand(floorKey,9u)<.13)
                circuitOn*=mix(.15,1.0,smoothstep(.01,.13,fract(time*.031+dystopianRand(floorKey,10u))));
            vec2 uv=abs(fract(grid)-.5);
            float window=(1.0-smoothstep(.23,.23+aa*18.0,uv.x))*(1.0-smoothstep(.12,.12+aa*19.0,uv.y));
            float inset=dystopianRect(p,center,halfSize*vec2(.82,.88),aa);
            vec3 tint=mix(pal.warm,pal.cool,step(.52,dystopianRand(floorKey,11u)));
            light+=tint*window*circuitOn*front*inset*.78;
        }
        if(kind==1||kind==5) {
            vec2 doorAt=vec2(center.x,bodyHeight*.13);
            float door=dystopianRect(p,doorAt,vec2(.035,bodyHeight*.13),aa)*shape;
            float lintel=dystopianRect(p,doorAt+vec2(0.0,bodyHeight*.13),vec2(.045,.010),aa)*shape;
            light+=pal.warm*(door*.24+lintel*.90);
            vec2 delta=(p-doorAt)*vec2(4.5,3.2);
            scatter+=pal.warm*exp(-dot(delta,delta)*3.0)*.09;
        }
        if(kind==0&&(profile==4||profile==3)&&dystopianRand(key,16u)<.48) {
            // A single vertical emergency circuit on a monumental facade.
            vec2 strip=vec2(center.x+bodyWidth*.39,bodyHeight*.52);
            float core=dystopianRect(p,strip,vec2(.012,bodyHeight*.36),aa)*front;
            float level=power==2?.5:.87;
            light+=pal.warm*core*level;
            vec2 delta=(p-strip)*vec2(8.0,1.6);
            scatter+=pal.warm*exp(-dot(delta,delta)*2.4)*level*.11;
        }
        if(kind==3||kind==4) {
            // A row of amber service lights along the cooling tower's foot.
            float lamps=1.0-smoothstep(.12,.12+aa*25.0,abs(fract((p.x-center.x)*25.0)-.5));
            float service=dystopianRect(p,vec2(center.x,.055),vec2(bodyWidth*.35,.014),aa)*shape;
            light+=pal.warm*lamps*service*(power==2?.32:.72);
            vec2 delta=(p-vec2(center.x,.055))*vec2(3.8,7.0);
            scatter+=pal.warm*exp(-dot(delta,delta)*2.0)*.09;
        }
        float warning=power==2?1.0:mix(.55,1.0,dystopianRand(key,12u));
        float pulse=dystopianOptions.z>.5?mix(.13,1.0,smoothstep(.56,.75,fract(time*.37+dystopianRand(key,13u)))):1.0;
        vec2 beacon=vec2(center.x,bodyHeight+(kind==0?.10:kind==2?.16:.01));
        float beaconCore=dystopianRect(p,beacon,vec2(.009,.009),aa);
        light+=vec3(1.0,.09,.035)*beaconCore*pulse*warning;
        vec2 signAt=vec2(center.x,bodyHeight*.84);
        if(kind==1||kind==0||kind==5) {
            float signOn=power==2?.45:1.0;
            float signCore=dystopianRect(p,signAt,vec2(bodyWidth*.32,.018),aa)*front;
            light+=pal.warm*signCore*signOn*.85;
            vec2 delta=(p-signAt)*vec2(2.4,3.6);
            scatter+=pal.warm*exp(-dot(delta,delta)*4.0)*signOn*.17;
        }
        scatter+=vec3(1.0,.14,.045)*exp(-dot(p-beacon,p-beacon)*95.0)*pulse*.065;
    }
    float opticalDepth=pal.extinction*haze*(layer==0?1.70:layer==1?.84:.32);
    // Global fog off means no additional atmospheric extinction or haze.
    float transmission=exp(-opticalDepth);
    vec3 color=mix(pal.air,wall,transmission)*shape;
    light*=transmission;
    // Low, local illuminated haze; never a full-screen tint. Lunar dust is
    // localized around structures, not an invented dense lunar atmosphere.
    float dust=profile==6?.28:1.0;
    float hazeAmount=haze*dust;
    if(dystopian.y>=2.0&&hazeAmount>0.0) {
        float drift=dystopianOptions.z>.5?sin(time*.035+dystopianRand(key,14u)*6.2831853)*.055:0.0;
        float plume=0.0;
        if((kind==3||kind==4)&&dystopianOptions.z>.5&&profile!=6) {
            vec2 smoke=vec2((p.x-center.x-drift-(p.y-bodyHeight)*.18)*9.0,(p.y-bodyHeight-.14)*4.0);
            plume=exp(-dot(smoke,smoke)*2.0)*smoothstep(bodyHeight-.015,bodyHeight+.07,p.y)*.24;
        }
        float bank=exp(-pow((p.y-.08-drift)*5.5,2.0))*(1.0-smoothstep(.24,.48,abs(p.x)));
        float mist=clamp((plume+bank*.18)*hazeAmount,0.0,.40);
        color=mix(color,pal.air,mist);
        light*=1.0-mist;
        shape=shape+(1.0-shape)*mist;
        scatter*=hazeAmount*transmission;
        // Scattering is bounded to this architectural cell and not sent to
        // the optical bloom pass a second time.
        color+=scatter*(1.0-smoothstep(.36,.49,abs(p.x)));
    }
    float edgeFade=1.0-smoothstep(.445,.5,abs(p.x));
    return DystopianSample(color*edgeFade,light*edgeFade,clamp(shape,0.0,1.0)*edgeFade);
}
// Low continuous terrain band underneath each ring. Integer angular
// frequencies make the terrain continuous across the panorama seam.
DystopianSample dystopianGround(vec2 direction,int layer,int profile,DystopianPalette pal,float footprint,float haze) {
    float base=layer==0?-.075:layer==1?-.12:-.23;
    float phase=float(profile)*1.7+float(layer)*2.4;
    float relief=profile==4?.005:profile==2||profile==6?.035:.023;
    float ridge=base-.018+relief*(.48*sin(direction.x*7.0+phase)+.33*sin(direction.x*19.0-phase)+.19*sin(direction.x*31.0+phase*2.0));
    float aa=max(.003,footprint);
    float coverage=(1.0-smoothstep(ridge-aa,ridge+aa,direction.y))*smoothstep(-.72,-.48,direction.y);
    float tau=pal.extinction*haze*(layer==0?1.70:layer==1?.84:.32);
    vec3 ground=mix(pal.air,pal.wall*.60,exp(-tau));
    return DystopianSample(ground*coverage,vec3(0.0),coverage);
}
DystopianSample dystopianScene(vec3 ray,float angle,float rise,float footprint,vec3 weatherAir) {
    DystopianSample result=DystopianSample(vec3(0.0),vec3(0.0),0.0);
    if(int(dystopian.x)!=7&&(ray.z>.78||ray.z<-.65))return result;
    int profile=int(dystopian.x),quality=int(dystopian.y);
    DystopianPalette pal=dystopianPalette(profile);
    vec3 eye=skyDepthEye(c.eye.xyz,depthOrigin.xyz,3600.0);
    vec2 axis=vec2(cos(angle),sin(angle));
    vec3 eyeBasis=vec3(dot(eye.xy,axis),dot(eye.xy,vec2(-axis.y,axis.x)),eye.z);
    float haze=dystopianOptions.y>.5&&c.materials.z>0.0?1.0:0.0;
    haze*=1.0+.45*clamp(c.haze.w,0.0,1.0)+.22*clamp(c.weather.x,0.0,1.0);
    bool atlas=dystopianPass.y>.5;
    if(profile==7) {
        if(!atlas||ray.z>.90)return result;
        return infernoScene(ray,angle,rise,footprint,haze,eyeBasis,quality);
    }
    // Dedicated Phobos depth system. Sky/celestial/weather passes are shared;
    // only architecture/terrain and their own atmosphere are replaced.
    if(atlas&&profile==2) {
        pal.air=mix(vec3(.55,.285,.135),weatherAir,.30+.24*clamp(c.weather.x,0.0,1.0));
        pal.warm=vec3(1.0,.70,.23);
        haze*=clamp(dystopianPass.z,.0,2.0);
        // Architecture-owned low dust veil; sky/clouds are not replaced or
        // recoloured above it. Fog off removes the entire additional veil.
        float veil=(1.0-smoothstep(.01,.44,rise))*min(.38,haze*.18);
        result=DystopianSample(dystopianPass.x<.5?pal.air*veil:vec3(0),vec3(0),veil);
        const float radii[5]=float[](144000.0,72000.0,36000.0,12000.0,3600.0);
        for(int layer=0;layer<5;++layer) {
            if(quality==1&&layer!=0&&layer!=3)continue;
            if(quality==2&&layer!=1&&layer!=3&&layer!=4)continue;
            float radius=radii[layer];
            vec2 direction=skyShellDirection(angle,rise,eyeBasis,radius);
            result=dystopianOver(result,phobosDistrict(direction,ray,eye,radius,layer,pal,footprint,haze));
        }
        return result;
    }
    if(atlas&&profile>=3&&profile<=6) {
        // Weather tint follows the existing sky horizon; Lunar retains vacuum.
        float weather=clamp(c.weather.x,0.0,1.0);
        if(profile==3)pal.air=mix(vec3(.25,.36,.46),weatherAir,.23+.20*weather);
        else if(profile==4)pal.air=mix(vec3(.13,.32,.35),weatherAir,.22+.22*weather);
        else if(profile==5)pal.air=mix(vec3(.31,.34,.26),weatherAir,.24+.22*weather);
        else pal.air=vec3(.20,.22,.26);
        pal.warm=profile==4?vec3(1.0,.53,.17):vec3(1.0,.67,.25);
        haze*=clamp(dystopianPass.z,0.0,2.0);
        if(profile!=6) {
            float veil=(1.0-smoothstep(.01,.44,rise))*min(.38,haze*(profile==3?.21:.16));
            result=DystopianSample(dystopianPass.x<.5?pal.air*veil:vec3(0),vec3(0),veil);
        }
        const float radii[5]=float[](144000.0,72000.0,36000.0,12000.0,3600.0);
        for(int layer=0;layer<5;++layer) {
            if(quality==1&&layer!=0&&layer!=3)continue;
            if(quality==2&&layer!=1&&layer!=3&&layer!=4)continue;
            float radius=radii[layer];
            vec2 direction=skyShellDirection(angle,rise,eyeBasis,radius);
            result=dystopianOver(result,profileDistrict(direction,ray,eye,radius,layer,profile,pal,footprint,haze));
        }
        return result;
    }
    // Low: middle only. Medium: far + middle. High: all three.
    for(int layer=0;layer<3;++layer) {
        if((quality==1&&layer!=1)||(quality==2&&layer==2))continue;
        float radius=layer==0?36000.0:layer==1?12000.0:3600.0;
        vec2 direction=skyShellDirection(angle,rise,eyeBasis,radius);
        result=dystopianOver(result,dystopianGround(direction,layer,profile,pal,footprint,haze));
        result=dystopianOver(result,dystopianLayer(direction,layer,profile,pal,footprint,eyeBasis,haze));
    }
    return result;
}
