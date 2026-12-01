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
    if(starRandom(seed)>=0.12)return vec3(0.0);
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
    float horizon=smoothstep(0.06,0.38,ray.z);
    float resolved=1.0-smoothstep(0.32,0.85,footprint);
    return tint*(magnitude*core+halo)*horizon*resolved;
}
