// Direction-anchored procedural stars; no textures, time-dependent noise,
// bloom pass, or world light. Five upper-hemisphere cube faces avoid the
// longitude seam and zenith singularity of a spherical texture.
uint starHash(uint h) {
    h=(h^(h>>16u))*0x7feb352du;
    h=(h^(h>>15u))*0x846ca68bu;
    return h^(h>>16u);
}
float starRandom(uint h) {return float(starHash(h)&0xffffffu)/16777216.0;}
float starDot(float distanceToStar,float radius,float footprint) {
    // Broaden unresolved dots while reducing their peak to conserve energy
    // approximately. Support stays within the cell's empty border.
    float width=max(radius,min(0.20,footprint*0.65));
    float energy=radius/width;
    return (1.0-smoothstep(0.12*width,width,distanceToStar))*energy*energy;
}
// A fixed galactic plane, not a rotating texture or a camera-space effect.
// Noise comes from the existing sky texture only within the broad band.
vec3 nightGalacticBand(vec3 ray) {
    const vec3 axis=vec3(0.80,-0.48,0.36); // unit vector
    float latitude=dot(ray,axis);
    float envelope=1.0-smoothstep(.055,.23,abs(latitude));
    if(envelope<=0.0)return vec3(0.0);
    vec3 east=normalize(cross(vec3(0,0,1),axis));
    vec3 north=cross(axis,east);
    float longitude=atan(dot(ray,north),dot(ray,east))/6.2831853;
    vec2 uv=vec2(longitude*4.0,latitude*2.4);
    float broad=textureLod(skyCloudPattern,uv+vec2(.19,.41),0.0).r;
    float fine=textureLod(skyCloudPattern,uv*vec2(3.0,2.0)+vec2(.63,.11),0.0).r;
    float laneDistance=(latitude+.035*(broad-.5))/.022;
    float lane=1.0-.68*exp(-laneDistance*laneDistance);
    float dust=smoothstep(.29,.77,broad*.72+fine*.28);
    return vec3(.58,.68,.88)*(.012+.047*dust)*envelope*lane*
        smoothstep(.10,.40,ray.z);
}
vec3 nightStarField(vec3 ray,float angularFootprint) {
    vec3 a=abs(ray);
    float major=max(a.x,max(a.y,a.z));
    vec2 uv;
    uint face;
    if(a.z>=a.x&&a.z>=a.y) {uv=ray.xy/major;face=4u;}
    else if(a.x>=a.y) {uv=ray.yz/major;face=ray.x>=0.0?0u:1u;}
    else {uv=ray.xz/major;face=ray.y>=0.0?2u:3u;}
    vec2 grid=clamp((uv*0.5+0.5)*96.0,vec2(0.0),vec2(95.999));
    uvec2 cell=uvec2(floor(grid));
    uint seed=starHash(cell.x+96u*cell.y+9216u*face+0x2ca35d19u);
    vec3 galaxy=nightGalacticBand(ray);
    float band=1.0-smoothstep(.02,.23,abs(dot(ray,vec3(.80,-.48,.36))));
    if(starRandom(seed)>=0.12+0.10*band)return galaxy;
    vec2 center=vec2(0.32)+0.36*vec2(starRandom(seed^0x8241ac39u),starRandom(seed^0x5ca8de17u));
    float type=starRandom(seed^0x8cf73a21u);
    float radius=mix(0.045,0.095,type*type);
    float footprint=48.0*angularFootprint/(major*major);
    float distanceToStar=length(fract(grid)-center);
    float core=starDot(distanceToStar,radius,footprint);
    float magnitude=mix(0.26,0.95,type*type);
    // Rare bright points get a tiny soft edge, not a screen-wide glow.
    float halo=type>0.94?0.11*starDot(distanceToStar,0.16,footprint):0.0;
    vec3 tint=mix(vec3(0.78,0.87,1.0),vec3(1.0,0.92,0.80),starRandom(seed^0xabc27c91u));
    // A very small population of planet-like colored points. They are
    // artistic fixed markers, not a simulated solar-system ephemeris.
    float planet=starRandom(seed^0x2d113ba7u);
    if(planet<.003) {
        tint=planet<.001?vec3(1.0,.52,.28):planet<.002?vec3(.99,.83,.45):vec3(.55,.84,1.0);
        core=starDot(distanceToStar,.115,footprint);magnitude=.92;halo=0.04*starDot(distanceToStar,.16,footprint);
    }
    float horizon=smoothstep(0.06,0.38,ray.z);
    float resolved=1.0-smoothstep(0.32,0.85,footprint);
    return galaxy+tint*(magnitude*core+halo)*horizon*resolved;
}
