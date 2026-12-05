// Sector light across the map: seams between sectors, contact shading,
// sun patches and sky sectors, and light flowing through openings.
// Part of world.frag, which declares the resources these read.
// Sector light blended across open lines, from cells of this sector or of
// the neighbor it blends with, by the floor or the ceiling weight. Other cells
// (void, unrelated sectors) are skipped.
float seamLight(vec2 xy,uint sector,bool ceiling,float fallback) {
    vec2 g=(xy-c.map.xy)*c.map.z-0.5;ivec2 q=ivec2(floor(g));vec2 f=fract(g);
    ivec2 size=textureSize(seams,0);
    float value=0.0,total=0.0;
    for(int n=0;n<4;++n) {
        ivec2 o=ivec2(n&1,n>>1);
        uvec4 cell=uvec4(round(texelFetch(seams,clamp(q+o,ivec2(0),size-1),0)*65535.0));
        if(cell.x!=sector&&cell.y!=sector) continue;
        float w=(o.x!=0?f.x:1.0-f.x)*(o.y!=0?f.y:1.0-f.y);
        float l=sectorInfo[cell.x].x;
        if(cell.y!=0xFFFFu) l=mix(l,sectorInfo[cell.y].x,float(ceiling?cell.z>>8:cell.z&255u)/510.0);
        value+=l*w;total+=w;
    }
    return total>0.0001?value/total:fallback;
}
// Contact shading: floors and ceilings darken near walls, walls near their
// sector's floor and (non-sky) ceiling and in inside corners, each as a
// crease: darkest at the contact and mostly gone within half its reach.
// Sector heights follow moving floors. Distances in the contact map run to
// contactRange (scene3d/map.cpp).
const float contactRange=48.0;
float crease(float distance,float reach) {float open=1.0-saturate(distance/reach);return open*open;}
// A floor's or ceiling's distance to the nearest wall, blended from the four
// nearest cells of this sector only, so the bright cells on top of a step
// do not wash out the crease at its foot.
float flatContact(vec2 xy,uint sector,bool ceiling) {
    vec2 g=(xy-c.map.xy)*c.map.z-0.5;ivec2 q=ivec2(floor(g));vec2 f=fract(g);
    ivec2 size=textureSize(contact,0);
    float value=0.0,total=0.0;
    for(int n=0;n<4;++n) {
        ivec2 o=ivec2(n&1,n>>1),cell=clamp(q+o,ivec2(0),size-1);
        if(uint(round(texelFetch(seams,cell,0).x*65535.0))!=sector) continue;
        float w=(o.x!=0?f.x:1.0-f.x)*(o.y!=0?f.y:1.0-f.y)+1e-4;
        vec4 v=texelFetch(contact,cell,0);
        value+=(ceiling?v.g:v.r)*w;total+=w;
    }
    return total>0.0?value/total*contactRange:contactRange;
}
float contactShade(vec3 world,vec3 normal,uint sector) {
    vec4 info=sectorInfo[sector];
    if(normal.z>0.5) return 1.0-0.5*crease(flatContact(world.xy,sector,false),40.0);
    if(normal.z<-0.5) return 1.0-0.4*crease(flatContact(world.xy,sector,true),32.0);
    float shade=1.0-0.45*crease(world.z-info.y,40.0);
    if(info.w==0.0) shade*=1.0-0.35*crease(info.z-world.z,32.0);
    // Inside corners: a point cornerReach out from the wall lies that far
    // from the wall itself, but only as far from a wall meeting this one as
    // the fragment is from the corner. Walls holding up both floor and
    // ceiling shade the corner's full height; low and high ones (ledges,
    // steps, lintels) only near the floor or ceiling.
    const float cornerReach=32.0;
    vec2 uv=(world.xy+normal.xy*cornerReach-c.map.xy)*c.map.z/vec2(textureSize(contact,0));
    vec2 near=textureLod(contact,uv,0.0).rg*contactRange;
    vec2 corner=vec2(crease(near.x,cornerReach),crease(near.y,cornerReach));
    float cornered=max(min(corner.x,corner.y),
        max(corner.x*crease(world.z-info.y,48.0),info.w==0.0?corner.y*crease(info.z-world.z,48.0):0.0));
    return shade*(1.0-0.5*cornered);
}
// Sky sectors: x how enclosed their opening is (0 open air, 1 a hole in a
// ceiling), y the outdoor floor; unpacks packOutdoor in scene3d/bake_sun.cpp.
vec2 outdoorShape(uint sector) {
    float v=sectorInfo[sector].w-1.0;
    return vec2(floor(v)/255.0,round(fract(v)*256.0)/255.0);
}
// Sky sectors drop whole Doom light steps in shadow; indoor surfaces rise
// toward the outdoor level where sun falls through an opening, and so do
// enclosed sky sectors, by their enclosure. share is the sunlit part of the
// result, which takes the sun's tint. Keep sunLightAt in scene3d/bake_sun.cpp equivalent.
// Project the broad periodic cloud field used by sky_clouds.glsl along the
// canonical sun ray. The two planes/scales match the sky deck's .31/14000
// and .46/5700 projections. Tiny puff detail is omitted to keep fragment cost
// bounded. The F4 toggle is encoded in style.z<0 to preserve the existing
// 400-byte Camera uniform and descriptor layout.
float globalCloudTransmission(vec3 world) {
    if(c.style.z>=0.0||c.sun.w<=0.0)return 1.0;
    return celestialCloudTransmission(world,sunDirectionFromAngles(c.fx2.z,c.outdoor.w),c.weather.yz,c.fog.w,celestialCloudProjectionScale(c.outdoor.z));
}
float sunLight(uint sector,float light,float visible,float cloudTransmission,out float share) {
    float sunLevel=c.sun.w*cloudTransmission;
    float shade=c.outdoor.x*cloudTransmission,gain=c.outdoor.y*cloudTransmission;
    float lift=round(max(0.0,sunLevel-light)*visible*16.0)/16.0;
    if(sectorInfo[sector].w>0.0) {
        // Outdoors shade drops c.outdoor.x of the light and sun adds c.outdoor.y.
        // Wall-facing is supplied from the geometric normal by sectorLighting;
        // the baked wall alpha now contains visibility only.
        float shaded=light-round(light*shade*(1.0-visible)*16.0)/16.0+round(light*gain*visible*16.0)/16.0;
        float result=round(mix(shaded,light+lift,outdoorShape(sector).x)*16.0)/16.0;
        share=max(0.0,result-light)/max(result,0.001);
        return result;
    }
    share=lift/max(light+lift,0.001);
    return light+lift;
}
// Preserve the previous stylized wall-facing response for the sector-light
// baseline. The new direct-sun term uses the unscaled Lambert cosine instead.
float sunWallFacing(vec3 normal,vec3 direction) {
    float horizontalLength=length(direction.xy);
    if(horizontalLength<0.0001) return 0.0;
    return clamp(dot(normal.xy,direction.xy/horizontalLength)*1.5,0.0,1.0);
}
// Conservative first-pass direct energy; the CPU sector-light baseline stays
// intact and this term adds a visible directional response on exposed faces.
const float globalSunDirectScale=0.35;
// Sector light flow (bakeFlow): the cell's light rises toward the current
// light of the sector it sees through openings, in 1/16 steps. Walls read
// the cell one step toward their visible side. Keep flowLightAt in
// scene3d/bake_indirect.cpp equivalent.
float flowLight(vec3 world,vec3 normal,uint sector,float light) {
    vec2 at=abs(normal.z)>0.5?world.xy:world.xy+normal.xy/c.map.z;
    if((uint(c.flashlightTint.w)&FEATURE_TEXEL_BAKE)!=0u&&abs(normal.z)>0.5) at=floor(at)+0.5;
    ivec2 cell=clamp(ivec2(floor((at-c.map.xy)*c.map.z)),ivec2(0),textureSize(seams,0)-1);
    uvec4 s=uvec4(round(texelFetch(seams,cell,0)*65535.0));
    if(s.x!=sector||s.w==0xFFFFu) return light;
    return light+round(max(0.0,sectorInfo[s.w].x-light)*texelFetch(contact,cell,0).a*0.8*16.0)/16.0;
}
// The light a fragment takes from its sector and the bakes, in Doom's 1/16
// steps: seams and flow across sector edges, contact shading, the baked
// surface data, sun and sky light, occlusion and the distance fade. shown is
// the light before contact shading; sunShare and skyShare the parts that take
// the sun's and the sky's tint.
struct SectorLit { float light,shown,sunShare,skyShare,occlusion,sunTransmission,skyFill; vec4 baked,direction; vec3 bounce,solarGlass,solarBounce; };
SectorLit sectorLighting(vec3 normal,bool mapped,uint sector,uint bakeFlags) {
    float light=vLight,sunShare=0.0;
    // With global daylight disabled, cap sky-sector base illumination at
    // night ambient even if a cached vertex still carries its daytime value.
    // Seam/flow lighting runs afterwards, so real nearby lamp spill can remain.
    if(mapped&&c.outdoor.z<0.0&&sectorInfo[sector].w>0.0)light=min(light,0.12);
    if(mapped&&(uint(c.map.w)&WORLD_SOFT_LIGHT)!=0u&&abs(normal.z)>0.5) light=seamLight(vWorld.xy,sector,normal.z<0.0,light);
    if(mapped&&(bakeFlags&FEATURE_LIGHT_FLOW)!=0u) light=flowLight(vWorld,normal,sector,light);
    // Static light fills the headroom above this light, which seams and flow
    // already carry smoothly across sector edges, so a bright sector beside a
    // dark one shows no edge in the lamp's color.
    float shownLight=light;
    // Contact shading darkens the baked lamp and bounce light too (through
    // occlusion), or lamp-lit rooms would wash their corners out.
    float contact=mapped&&(uint(c.map.w)&WORLD_SOFT_LIGHT)!=0u?contactShade(vWorld,normal,sector):1.0;
    light*=contact;
    vec3 bounce=vec3(0),solarGlass=vec3(0),solarBounce=vec3(0);vec2 ambient=vec2(0,1);vec4 direction=vec4(0.5,0.5,0,0);
    vec4 baked=mapped?bakedSurface(normal,sector,bounce,ambient,direction,solarGlass,solarBounce):vec4(0,0,0,-1);
    bool outdoors=mapped&&sectorInfo[sector].w>0.0;
    // A zero-visibility indoor sample has no direct energy or shadow shade.
    // Outdoor shadow contrast still needs cloud transmission even at zero visibility.
    bool needsCloud=baked.a>0.0||(outdoors&&baked.a>=0.0)||
        any(greaterThan(solarGlass,vec3(0)))||any(greaterThan(solarBounce,vec3(0)));
    float sunTransmission=mapped&&c.sun.w>0.0&&needsCloud?globalCloudTransmission(vWorld):1.0;
    // Reflected solar energy has its own baked coefficient. Use receiver-side
    // cloud projection as a broad approximation to the nearby bounce sources.
    // Lamp flicker has already been applied only to layer 0 in bakedSurface.
    solarBounce*=c.sun.rgb*(c.sun.w*sunTransmission);
    // Under a sky, sun shadow and sky occlusion stop at the light of the
    // indoor sectors the sector opens into (see outdoorShape).
    float outdoorFloor=outdoors?min(light,outdoorShape(sector).y):0.0;
    if(mapped&&c.sun.w>0.0&&baked.a>=0.0) {
        vec3 sunDirection=sunDirectionFromAngles(c.fx2.z,c.outdoor.w);
        float sectorVisibility=baked.a;
        if(abs(normal.z)<=0.5) sectorVisibility*=sunWallFacing(normal,sunDirection);
        light=sunLight(sector,light,sectorVisibility,sunTransmission,sunShare);
    }
    // Atmospheric diffuse illumination is independent of direct celestial
    // shadows and baked lamps. Read the same sky-access mask used by the
    // ambient bake; no per-fragment ray and no auxiliary texture required.
    float skyShare=0.0,skyFill=0.0;
    if(mapped&&c.fx2.y>0.0&&c.outdoor.z>=0.0) {
        int controls=int(c.outdoor.z);
        bool skyEnabled=(controls&16)!=0;
        float windowStrength=float(controls&15)*0.25;
        float skyCast=fract(c.outdoor.z)*2.0;
        float visible=saturate(ambient.x);
        float gain=outdoors?(skyEnabled?1.0:0.0):((skyEnabled?0.35:0.0)+0.75*windowStrength);
        skyFill=clamp(c.fx2.y*saturate(visible*1.2)*gain,0.0,0.60);
        if(outdoors&&skyEnabled) {
            float enclosed=outdoorShape(sector).x;
            // Preserve the authored sector-light baseline and its sheltered
            // contrast. Only the independent diffuse RGB is added later.
            // Diffuse visibility is already reconstructed from the bake;
            // do not turn it into extra sector-light brightness plateaus.
            light*=1.0-0.25*(1.0-visible)*(1.0-enclosed);
            skyShare=skyCast*visible*(1.0-enclosed)*0.65;
        }
    }
    light=max(light,outdoorFloor);
    // Baked occlusion (FEATURE_BAKED_OCCLUSION) darkens the sector and baked light, not dynamic lights.
    float occlusion=1.0;
    if(mapped&&(bakeFlags&FEATURE_BAKED_OCCLUSION)!=0u) {occlusion=round((1.0-0.45*(1.0-ambient.y))*16.0)/16.0;light*=occlusion;}
    occlusion*=contact;
    if(c.effects.z==0.0) light*=clamp(1.0-vDistance/3200.0,0.35,1.0);
    else light=1.0;
    return SectorLit(light,shownLight,sunShare,skyShare,occlusion,sunTransmission,skyFill,baked,direction,bounce,solarGlass,solarBounce);
}
