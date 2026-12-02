#include "dystopian_art.generated.glsl"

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

// Other profiles use the same rigid projection with independent art pools.
DystopianSample profileDistrict(vec2 direction,vec3 ray,vec3 eye,float radius,
    int layer,int profile,DystopianPalette pal,float footprint,float haze) {
    DystopianSample empty=DystopianSample(vec3(0),vec3(0),0.0);
    // Even counts guarantee adjacency differs at 360 degrees. Urban rings are denser.
    const int counts[20]=int[](8,8,10,6,12, 8,10,10,6,12, 8,8,10,6,12, 8,8,10,6,12);
    const int starts[5]=int[](0,2,4,6,9);
    const int sizes[5]=int[](2,2,2,3,2);
    const float grounds[20]=float[](.085,.025,-.025,-.120,-.190, .115,.065,-.015,-.090,-.185, .075,.035,-.020,-.120,-.185, .075,.025,-.025,-.115,-.190);
    const float optical[5]=float[](1.60,1.10,.65,.28,.12);
    const float lodBias[5]=float[](.75,.45,.25,.05,0.0);
    const float exposure[5]=float[](.83,.82,.92,1.12,1.07);
    int offset=(profile-3)*12;
    int count=counts[(profile-3)*5+layer];float cell=skyTurns/float(count);
    uint index=uint(floor(fract(-direction.x/skyTurns)*float(count)));
    uint ring=dystopianHash(uint(dystopianOptions.w)+uint(layer)*131u+809u*uint(profile));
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
    int localId=starts[layer]+choice;int id=offset+localId;
    float ground=grounds[(profile-3)*5+layer];
    float atmospheric=profile==6?0.0:haze*(profile==3?1.22:profile==5?1.10:1.0);
    float transmission=exp(-optical[layer]*atmospheric);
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
        vec3 mineralTint=profile==3?vec3(.18,.22,.27):profile==4?vec3(.16,.20,.21):profile==5?vec3(.23,.22,.17):vec3(.24,.25,.28);
        vec3 soil=mineralTint*variation*(.84+.16*exp(-max(0.0,depth)*50.0));
        if(layer==4||layer==2||layer==3) {
            vec4 sr=depthRects[offset+11];
            // Integer angular repeats, continuous at 360 degrees. Sample
            // the isolated soil tile with explicit bounded mip footprint.
            vec2 suv=fract(vec2(direction.x/skyTurns*28.0,depth*9.0));
            float slod=clamp(log2(max(1.0,footprint*sr.z*9.0)),0.0,artMaxLod);
            vec3 mineral=textureLod(dystopianColorAtlas,(sr.xy+suv*sr.zw)/artAtlasSize,slod).rgb;
            soil=mix(soil,mineral*.50+mineralTint*.28,layer==4?.75:.44);
            // Low retaining courses across the stable foundation, not a dark
            // wavy foreground curtain. Keep natural landscapes less regular.
            if(profile==4||profile==5) {
                float course=1.0-smoothstep(.07,.23,abs(fract(depth*85.0)-.5));
                soil*=1.0-.12*course*exp(-max(depth,0.0)*17.0);
            }
        }
        terrain=mix(pal.air,soil,transmission)*land;
    }
    DystopianSample base=DystopianSample(terrain,vec3(0),land);
    // Geological layers meet at a common ground datum; manmade sectors retain
    // a small gap. Density affects infrastructure spacing, not geology.
    float fill=(layer==0||layer==2)?1.0:mix(profile==3||profile==6?.65:.84,profile==3||profile==6?.92:.98,clamp(dystopian.z*.5,0.0,1.0));
    float width=2.0*halfSpan*fill;
    vec4 rect=depthRects[id];float height=width*rect.w/rect.z;
    vec2 uv=vec2(tx/width+.5,depthAnchors[localId]-(hit.z-ground)/height);
    float px=footprint*rect.z/width*max(1.0,travel/radius)/max(.55,denom);
    float lod=clamp(log2(max(1.0,px))+lodBias[layer]*(profile==6?1.0:min(haze,1.0)),0.0,artMaxLod);
    float coverage=0.0;vec3 color=vec3(0),emission=vec3(0);
    float service=dystopian.w==0.0?1.05:dystopian.w==1.0?.85:.52;
    float powered=dystopian.w==0.0?.94:dystopian.w==1.0?.38:.035;
    if(all(greaterThanEqual(uv,vec2(0)))&&all(lessThanEqual(uv,vec2(1)))) {
        vec2 at=(rect.xy+uv*rect.zw)/artAtlasSize;
        vec4 surface=textureLod(dystopianColorAtlas,at,lod);coverage=surface.a;
        if(visible) {
            vec3 tint=profile==6?vec3(.92,.98,1.08):vec3(1.0);
            // Permanent wear is baked. Abandoned/emergency additionally dim
            // surfaces and emphasize existing oxidized warm material tones.
            if(dystopian.w==1.0||dystopian.w==2.0)tint*=vec3(.98,.96,.92);
            color=surface.rgb*tint*exposure[layer]*(profile==6?mix(.72,1.0,float(layer)/4.0):1.0)*transmission+pal.air*(1.0-transmission)*coverage;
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
        float soot=0.0,steam=0.0;
        float mist=clamp(bank*atmospheric*(layer==0?.07:layer==1?.12:layer==2?.14:.09),0.0,.32);
        // Industrial exhaust is emitted only at atlas-authored stack mouths.
        if(profile==5&&dystopian.w<3.0&&(layer==1||layer==3)) {
            float t=dystopianOptions.z>.5?c.fog.w:0.0;
            float smoke=0.0,vapor=0.0;
            for(int j=0;j<3;++j) {
                vec3 src=depthSmoke[id*3+j];if(src.x<0.0)continue;
                float lift=src.y-uv.y;
                float spine=uv.x-src.x-.23*lift-.018*sin(lift*16.0+t*.055+float(j)*2.0);
                float plume=exp(-pow(spine/max(.012,.018+lift*.19),2.0))*smoothstep(-.018,.065,lift)*(1.0-smoothstep(.20,.60,lift));
                if(src.z>.5)vapor+=plume;else smoke+=plume;
            }
            float edge=1.0-smoothstep(.90,1.0,abs(tx)/halfSpan);
            float activity=dystopian.w==0.0?.42:dystopian.w==1.0?.25:.075;
            soot=clamp(smoke*edge*min(haze,2.0)*activity,0.0,.48);
            steam=clamp(vapor*edge*min(haze,2.0)*activity*.85,0.0,.42);
        }
        // Vacuum: no distance extinction, no broad fog banks. Only a small
        // localized excavation dust cloud on the two authored mining districts.
        if(profile==6&&layer==3&&(localId==6||localId==8)) {
            float t=dystopianOptions.z>.5?c.fog.w:0.0;
            vec2 d=(uv-vec2((localId==6?.24:.08)+.015*sin(t*.06),.83))/vec2(.07,.10);
            mist=exp(-dot(d,d)*2.0)*min(haze,2.0)*.055;
        }
        result=dystopianOver(result,DystopianSample(visible?pal.air*mist:vec3(0),vec3(0),mist));
        // Soot and steam have distinct material colours, never enter emission.
        if(soot>0.0)result=dystopianOver(result,DystopianSample(visible?mix(pal.air,vec3(.06,.065,.06),transmission*.70)*soot:vec3(0),vec3(0),soot));
        if(steam>0.0)result=dystopianOver(result,DystopianSample(visible?mix(pal.air,vec3(.50,.50,.45),transmission*.55)*steam:vec3(0),vec3(0),steam));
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
            result.color+=pal.warm*(soft.r*powered+soft.b*service)*min(haze,2.0)*(profile==6?.09:.32)*transmission*edge*sectorFade;
        }
    }
    return result;
}
