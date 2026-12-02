#include "dystopian_art.generated.glsl"

float artTransmission(int layer,DystopianPalette pal,float haze) {
    return exp(-pal.extinction*haze*(layer==0?1.45:layer==1?.64:.20));
}

// Integer frequencies and folded slopes keep the jagged terrain continuous
// at either representation of the angular seam.
float artRidge(float angle,int layer,int profile,float phase) {
    float baseline=layer==0?-.035:layer==1?-.060:-.109;
    float relief=profile==4?.012:profile==5?.024:profile==3?.045:.058;
    float slopes=1.0-2.0*abs(fract(angle*11.0/skyTurns+phase)-.5);
    float ledges=1.0-2.0*abs(fract(angle*31.0/skyTurns-.6*phase)-.5);
    float ridge=.58*sin(angle*5.0+phase*skyTurns)+.25*slopes+.13*ledges+.04*sin(67.0*angle-phase);
    return baseline+relief*ridge;
}

DystopianSample artTerrain(vec2 direction,int layer,int profile,DystopianPalette pal,
                           float footprint,float haze,float phase) {
    float ridge=artRidge(direction.x,layer,profile,phase);
    float depth=ridge-direction.y;
    float aa=max(.001,footprint);
    float coverage=smoothstep(-aa,aa,depth)*smoothstep(-.94,-.60,direction.y);
    if(coverage<=0.0||dystopianPass.x>.5)
        return DystopianSample(vec3(0),vec3(0),coverage);
    float strata=sin(direction.x*21.0+floor(depth*34.0+cos(direction.x*7.0))*1.1);
    float fracture=cos(direction.x*57.0-depth*34.0+phase*skyTurns);
    float rim=exp(-max(depth,0.0)*41.0)*(.46+.54*fracture);
    float planes=.44+.10*step(-.16,strata)+.12*step(.43,strata*fracture);
    vec3 surface=pal.wall*(planes+rim*.43);
    vec3 color=mix(pal.air,surface,artTransmission(layer,pal,haze))*coverage;
    return DystopianSample(color,vec3(0),coverage);
}

DystopianSample artArchitecture(vec2 direction,int layer,int profile,DystopianPalette pal,
                                float footprint,float haze,float phase) {
    DystopianSample empty=DystopianSample(vec3(0),vec3(0),0.0);
    int count=layer==0?32:layer==1?18:9;
    float sector=fract(-direction.x/skyTurns)*float(count);
    uint index=uint(floor(sector));
    uint seed=uint(dystopianOptions.w);
    uint ring=dystopianHash(seed+uint(profile)*809u+uint(layer)*131u);
    uint key=dystopianHash(ring+index*4099u);
    bool landmark=index==ring%uint(count);

    // One bounded candidate per sector. A wrapped district signal makes
    // adjacent sectors denser together and leaves sightlines to the other rings.
    float districtAngle=(float(index)+.5)/float(count)*skyTurns;
    float district=.64*sin(districtAngle*3.0+phase*skyTurns)+.36*sin(districtAngle*5.0-phase*9.0);
    float density=profile==4?.66:profile==3?.28:profile==5?.52:profile==6?.32:.45;
    density=clamp(density+.13*dystopian.z+district*.29+(layer==0?.09:0.0),.05,.97);
    if(!landmark&&dystopianRand(key,1u)>density)return empty;

    int pool=(profile-2)*3+layer;
    int id=artPool[pool*6+int(dystopianRand(key,2u)*6.0)];
    if(landmark)id=layer==1&&dystopian.y==2.0?artMediumLandmarks[profile-2]:artLandmarks[pool];
    vec4 rect=artRects[id];
    vec4 traits=artTraits[id];
    float aspect=rect.z/rect.w;
    float angularCell=skyTurns/float(count);
    float height=(layer==0?.21:layer==1?.34:.50)*mix(.46,.91,dystopianRand(key,3u));
    if(landmark)height*=1.36;
    if(profile==3||profile==6)height*=.85;
    if(traits.w<.5)height*=.84;
    // Fit the sprite at its native aspect. The broad structures use almost
    // the entire sector and their overhangs, piers and bridges are in the bake.
    float maxWidth=angularCell*(landmark?.98:mix(.59,.95,dystopianRand(key,4u)));
    float width=min(height*aspect,maxWidth);
    height=width/aspect;
    float offset=(dystopianRand(key,5u)-.5)*max(0.0,1.0-width/angularCell)*.82;
    float centerAngle=-(float(index)+.5+offset)*angularCell;
    float ground=artRidge(centerAngle,layer,profile,phase)-.009;
    vec2 uv=vec2((fract(sector)-.5-offset)*angularCell/width+.5,
                 traits.x-(direction.y-ground)/height);
    if(uv.y<-.45||uv.y>1.15)return empty;

    bool visible=dystopianPass.x<.5;
    bool lit=dystopianOptions.x>.5&&dystopian.w!=3.0;
    float transmission=artTransmission(layer,pal,haze);
    float time=dystopianOptions.z>.5?c.fog.w:0.0;
    float coverage=0.0;
    vec3 color=vec3(0),emission=vec3(0);
    if(all(greaterThanEqual(uv,vec2(0)))&&all(lessThanEqual(uv,vec2(1)))) {
        float pixels=rect.w/height;
        float lod=clamp(log2(max(1.0,footprint*pixels)),0.0,artMaxLod);
        vec2 atlasUV=(rect.xy+uv*rect.zw)/artAtlasSize;
        vec4 surface=textureLod(dystopianColorAtlas,atlasUV,lod);
        coverage=surface.a;
        if(visible) {
            vec3 tint=mix(vec3(1),normalize(pal.wall)*1.69,.58);
            float exposure=(layer==0?.49:layer==1?.66:.78)*mix(.81,1.13,dystopianRand(key,6u));
            if(profile==6)exposure*=.84;
            color=surface.rgb*tint*transmission*exposure+pal.air*(1.0-transmission)*coverage;
        }
        if(lit&&coverage>0.0) {
            vec4 masks=textureLod(dystopianEmissionAtlas,atlasUV,lod);
            // Broad slanted floors and contiguous wings of rooms share power.
            uint floorId=uint(clamp(floor((uv.y-.16*uv.x)*12.0)+2.0,0.0,15.0));
            uint wing=uint(min(floor(uv.x*3.0),2.0));
            uint floorKey=dystopianHash(key+floorId*37u);
            float powered=dystopian.w==0.0?.94:dystopian.w==1.0?.38:.035;
            float circuit=step(dystopianRand(floorKey,7u),powered)*
                step(dystopianRand(floorKey+wing*173u,8u),.87);
            if(dystopianOptions.z>.5&&dystopianRand(floorKey,9u)<.13) {
                float flicker=fract(time*.051+dystopianRand(floorKey,10u));
                circuit*=mix(.28,1.0,smoothstep(.015,.075,flicker));
            }
            float service=dystopian.w==0.0?1.05:dystopian.w==1.0?.77:.57;
            float beacon=dystopianOptions.z>.5?
                mix(.11,1.0,smoothstep(.59,.71,fract(time*.38+dystopianRand(key,11u)))):1.0;
            emission=(pal.warm*(masks.r*circuit*.78+masks.b*service*.97)+
                pal.cool*masks.g*circuit*.62+vec3(1,.075,.026)*masks.a*beacon)*transmission;
        }
    }

    if(haze>0.0) {
        float drift=sin(time*.081+dystopianRand(key,12u)*skyTurns)*.055;
        float horizontal=1.0-smoothstep(.24,.49,abs(fract(sector)-.5));
        float local=haze*(profile==6?.22:1.0)*horizontal;
        float bank=exp(-pow((uv.y-traits.x+drift)*5.0,2.0))*
            (1.0-smoothstep(.39,.76,abs(uv.x-.5)));
        float smoke=0.0;
        if(traits.y>0.0&&dystopian.y>=3.0) {
            float lift=traits.z-uv.y;
            float spine=uv.x-traits.y-lift*.40-drift;
            smoke=exp(-pow(spine/max(.04,.11+lift*.47),2.0))*
                smoothstep(-.03,.14,lift)*(1.0-smoothstep(.18,.51,lift));
        }
        float mist=clamp((bank*(profile==3?.27:.15)+smoke*.37)*local,0.0,.52);
        coverage=mix(coverage,1.0,mist);
        emission*=1.0-mist;
        if(visible) {
            color=mix(color,pal.air,mist);
            if(lit) {
                // Scatter along the footprint of the sign or entry that lights
                // the air. Optical bloom still only receives the source mask.
                vec4 source=artGlow[id];
                vec2 off=(uv-source.xy)/source.zw;
                float glow=exp(-dot(off,off)*1.4);
                color+=pal.warm*glow*local*transmission*(traits.w>.5?.063:.025)*
                    (dystopian.w==2.0?.59:1.0);
            }
        }
    }
    return DystopianSample(color,emission,coverage);
}

// Phobos: five independent vertical facet rings, far to near. The bounded
// cylinder hit selects an adjacent tangent plane; art itself is never curved.
// Depth-specific pools: geological horizon, megacity, crater belt, main, near.
DystopianSample phobosDistrict(vec2 direction,vec3 ray,vec3 eye,float radius,
    int layer,DystopianPalette pal,float footprint,float haze) {
    DystopianSample empty=DystopianSample(vec3(0),vec3(0),0.0);
    const int counts[5]=int[](8,8,10,6,12);
    const int starts[5]=int[](0,3,6,9,13);
    const int sizes[5]=int[](3,3,3,4,3);
    const float grounds[5]=float[](.105,.040,-.012,-.120,-.185);
    const float optical[5]=float[](1.60,1.10,.65,.28,.12);
    const float lodBias[5]=float[](.75,.45,.25,.05,0.0);
    const float exposure[5]=float[](.83,.82,.92,1.12,1.07);
    int count=counts[layer];float cell=skyTurns/float(count);
    uint index=uint(floor(fract(-direction.x/skyTurns)*float(count)));
    uint ring=dystopianHash(uint(dystopianOptions.w)+uint(layer)*131u+809u*2u);
    float center=-(float(index)+.5)*cell;
    vec2 normal=vec2(cos(center),sin(center));vec2 tangent=vec2(normal.y,-normal.x);
    float denom=dot(ray.xy,normal);if(denom<=.001)return empty;
    float travel=(radius-dot(eye.xy,normal))/denom;if(travel<=0.0)return empty;
    vec3 hit=(eye+ray*travel)/radius;
    float halfSpan=tan(.5*cell);float tx=dot(hit.xy,tangent);
    if(abs(tx)>halfSpan) {
        index=uint((int(index)+(tx>0.0?1:-1)+count)%count);
        center=-(float(index)+.5)*cell;normal=vec2(cos(center),sin(center));tangent=vec2(normal.y,-normal.x);
        denom=dot(ray.xy,normal);if(denom<=.001)return empty;
        travel=(radius-dot(eye.xy,normal))/denom;if(travel<=0.0)return empty;
        hit=(eye+ray*travel)/radius;tx=dot(hit.xy,tangent);
    }
    uint key=dystopianHash(ring+index*4099u);
    // Even/odd pools prohibit adjacent identical choices, including wrap.
    int parity=int((index+ring)%2u);
    int choice=parity;
    if(parity+2<sizes[layer]&&dystopianRand(key,2u)>.5)choice+=2;
    int id=starts[layer]+choice;
    float ground=grounds[layer];float transmission=exp(-optical[layer]*haze);
    bool visible=dystopianPass.x<.5;
    bool lit=dystopianOptions.x>.5&&dystopian.w!=3.0&&layer!=0;
    float aa=max(.001,footprint*travel/radius);
    float depth=ground-hit.z;
    // Every ring's ground lies behind its own architecture. The lower rings
    // cannot put a dark ridge across the upper portions of the main buildings.
    float land=smoothstep(-aa,aa,depth)*smoothstep(-.94,-.65,hit.z);
    vec3 terrain=vec3(0);
    if(visible&&land>0.0) {
        float rock=sin(direction.x*73.0+depth*75.0+sin(direction.x*17.0)*2.0);
        float stratum=cos(direction.x*29.0+depth*150.0);
        float variation=.93+.035*rock+.025*stratum;
        vec3 soil=vec3(.25,.135,.073)*variation+vec3(.048,.024,.012)*exp(-max(0.0,depth)*50.0);
        if(layer==4) {
            vec4 sr=phobosDepthRects[16];
            // Integer angular repeats, continuous at 360 degrees. Sample
            // the isolated soil tile with explicit bounded mip footprint.
            vec2 suv=fract(vec2(direction.x/skyTurns*28.0,depth*9.0));
            float slod=clamp(log2(max(1.0,footprint*sr.z*9.0)),0.0,artMaxLod);
            vec3 mineral=textureLod(dystopianColorAtlas,(sr.xy+suv*sr.zw)/artAtlasSize,slod).rgb;
            soil=mix(soil,mineral*.84,.80);
        }
        terrain=mix(pal.air,soil,transmission)*land;
    }
    DystopianSample base=DystopianSample(terrain,vec3(0),land);
    // Geological layers meet at a common ground datum; manmade sectors retain
    // a small gap. Density affects infrastructure spacing, not geology.
    float fill=(layer==0||layer==2)?1.0:mix(.84,.98,clamp(dystopian.z*.5,0.0,1.0));
    float width=2.0*halfSpan*fill;
    vec4 rect=phobosDepthRects[id];float height=width*rect.w/rect.z;
    vec2 uv=vec2(tx/width+.5,phobosDepthAnchors[id]-(hit.z-ground)/height);
    float px=footprint*rect.z/width*max(1.0,travel/radius)/max(.55,denom);
    float lod=clamp(log2(max(1.0,px))+lodBias[layer]*min(haze,1.0),0.0,artMaxLod);
    float coverage=0.0;vec3 color=vec3(0),emission=vec3(0);
    float service=dystopian.w==0.0?1.05:dystopian.w==1.0?.85:.52;
    float powered=dystopian.w==0.0?.94:dystopian.w==1.0?.38:.035;
    if(all(greaterThanEqual(uv,vec2(0)))&&all(lessThanEqual(uv,vec2(1)))) {
        vec2 at=(rect.xy+uv*rect.zw)/artAtlasSize;
        vec4 surface=textureLod(dystopianColorAtlas,at,lod);coverage=surface.a;
        if(visible) {
            vec3 tint=vec3(1.08,.95,.81);
            // Permanent wear is baked. Abandoned/emergency additionally dim
            // surfaces and emphasize existing oxidized warm material tones.
            if(dystopian.w==1.0||dystopian.w==2.0)tint*=vec3(1.02,.94,.88);
            color=surface.rgb*tint*exposure[layer]*transmission+pal.air*(1.0-transmission)*coverage;
        }
        if(lit&&coverage>0.0) {
            vec4 mask=textureLod(dystopianEmissionAtlas,at,lod);
            uint floorId=uint(clamp(floor(uv.y*28.0),0.0,27.0));
            uint wing=uint(clamp(floor(uv.x*12.0),0.0,11.0));
            uint circuitKey=dystopianHash(key+floorId*37u+wing*173u);
            float circuit=step(dystopianRand(circuitKey,7u),powered);
            float time=dystopianOptions.z>.5?c.fog.w:0.0;
            if(dystopianOptions.z>.5&&dystopianRand(circuitKey,9u)<.13)
                circuit*=mix(.28,1.0,smoothstep(.015,.075,fract(time*.051+dystopianRand(circuitKey,10u))));
            float beacon=dystopianOptions.z>.5?mix(.11,1.0,smoothstep(.59,.71,fract(time*.38+dystopianRand(key+wing,11u)))):1.0;
            emission=(pal.warm*(mask.r*circuit*.85+mask.b*service*1.12)+pal.cool*mask.g*circuit*.62+vec3(1,.075,.026)*mask.a*beacon)*transmission;
        }
    }
    DystopianSample result=dystopianOver(base,DystopianSample(color,emission,coverage));
    if(haze>0.0) {
        // Continuous inter-layer dust (not a fullscreen blur). Seam fade
        // affects source-local glow only, not the broad horizon haze.
        float bank=exp(-pow((hit.z-ground-.035)/(.045+float(4-layer)*.014),2.0));
        float mist=clamp(bank*haze*(layer==0?.07:layer==1?.12:layer==2?.14:.09),0.0,.28);
        result=dystopianOver(result,DystopianSample(visible?pal.air*mist:vec3(0),vec3(0),mist));
        // Bounded source-near scattering in air, including transparent pixels.
        // Use a coarse mask footprint and a small vertical offset, no atlas
        // cross-entry reads or additional full-screen passes. Never bloom haze.
        if(visible&&lit&&all(greaterThan(uv,vec2(-.07)))&&all(lessThan(uv,vec2(1.07)))) {
            vec2 cl=clamp(uv,vec2(0),vec2(1));
            vec2 p0=(rect.xy+cl*rect.zw)/artAtlasSize;
            vec2 p1=(rect.xy+clamp(cl+vec2(0,.045),vec2(0),vec2(1))*rect.zw)/artAtlasSize;
            vec2 p2=(rect.xy+clamp(cl-vec2(0,.045),vec2(0),vec2(1))*rect.zw)/artAtlasSize;
            vec4 soft=(textureLod(dystopianEmissionAtlas,p0,artMaxLod)*.5+
                       textureLod(dystopianEmissionAtlas,p1,artMaxLod)*.25+
                       textureLod(dystopianEmissionAtlas,p2,artMaxLod)*.25);
            float edge=1.0-smoothstep(.0,.07,length(uv-cl));
            float sectorFade=1.0-smoothstep(.91,1.0,abs(tx)/halfSpan);
            result.color+=pal.warm*(soft.r*powered+soft.b*service)*min(haze,2.0)*.32*transmission*edge*sectorFade;
        }
    }
    return result;
}
