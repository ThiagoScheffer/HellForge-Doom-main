// Preserve indexed WAD silhouettes, turn warm fire into violet radiance.
// This is an artwork heuristic: a neutral skull is dark, only warm texels emit.
bool abyssalSprite(uint mode) {
    return (mode&(MODE_SPRITE|MODE_SOFT|MODE_SCREEN|MODE_WOUND))==MODE_SPRITE &&
           (mode&(MODE_ABYSSAL_SOUL|MODE_ABYSSAL_GHOUL|MODE_ABYSSAL_PORTAL|MODE_ABYSSAL_CRIMSON|MODE_ABYSSAL_BLOODY|MODE_ABYSSAL_BLOOD_SHOT|MODE_ABYSSAL_INDEXED))!=0u;
}
float abyssalFlame(vec3 art) {
    float warmth=(art.r-art.b)/max(art.r,.001);
    return smoothstep(.34,.70,warmth)*smoothstep(.13,.52,art.r)*smoothstep(.02,.18,art.r-art.g*.80);
}
vec3 abyssalFlameColor(vec3 art) {
    float energy=clamp(max(art.r,art.g),0.,1.);
    return mix(vec3(.19,.025,.40),vec3(.76,.44,1.0),energy*energy);
}
vec3 abyssalPaint(vec3 art) {
    float value=dot(art,vec3(.299,.587,.114));
    return mix(vec3(.40,.35,.46)*value,abyssalFlameColor(art),abyssalFlame(art));
}
vec3 abyssalRadiance(vec3 art) {return abyssalFlameColor(art)*abyssalFlame(art);}

// Separate profiles: the body remains charcoal, luminous fire and portal fog
// retain their WAD silhouettes. The mask is intentionally conservative on VILE.
float ghoulEnergy(vec3 art,uint mode) {
    float value=max(art.r,max(art.g,art.b));
    if((mode&MODE_ABYSSAL_PORTAL)!=0u)return smoothstep(.12,.70,value);
    if((mode&MODE_ABYSSAL_CRIMSON)!=0u)return smoothstep(.12,.72,value);
    return abyssalFlame(art)*smoothstep(.68,.95,value)*.45;
}
vec3 ghoulEmissionColor(vec3 art,uint mode) {
    float value=max(art.r,max(art.g,art.b));
    if((mode&MODE_ABYSSAL_PORTAL)!=0u)return mix(vec3(.095,.012,.24),vec3(.62,.32,1.),value*value);
    return mix(vec3(.30,.012,.038),vec3(1.,.24,.13),value*value);
}
float corruptedEnergy(vec3 art,uint mode) {
    float value=max(art.r,max(art.g,art.b));
    if((mode&MODE_ABYSSAL_BLOOD_SHOT)!=0u)return smoothstep(.09,.85,value);
    // Dark eye texels never emit. Prefer saturated red/warm paint over bone.
    return smoothstep(.18,.78,value)*(.22+.78*abyssalFlame(art));
}
vec3 corruptedColor(vec3 art){float v=max(art.r,max(art.g,art.b));return mix(vec3(.15,.004,.018),vec3(.83,.055,.085),v*v);}
uint abyssalIndexedProfile(uint mode){return (mode>>MODE_ABYSSAL_PROFILE_SHIFT)&63u;}
vec3 harbingerRadiance(vec3 art,uint profile){
    float value=max(art.r,max(art.g,art.b));
    float warm=abyssalFlame(art),g=max(0.,art.g-max(art.r,art.b));
    if(profile==1u)return mix(vec3(.26,.012,.10),vec3(.83,.16,.42),value)*warm*smoothstep(.45,.90,value)*.55;
    if(profile==2u)return vec3(.27,.82,.46)*smoothstep(.14,.48,g)*smoothstep(.44,.86,value)*.17;
    if(profile==4u)return mix(vec3(.04,.30,.13),vec3(.66,1.,.74),value*value)*smoothstep(.10,.85,value);
    return mix(vec3(.19,.018,.26),vec3(.85,.20,.57),value*value)*smoothstep(.08,.84,value);
}
vec3 harbingerPaint(vec3 art,uint profile){
    float l=dot(art,vec3(.299,.587,.114));
    vec3 base=profile==2u?vec3(.34,.42,.37)*l:profile==1u?vec3(.44,.41,.45)*l:profile==4u?vec3(.06,.36,.15)*l:vec3(.26,.07,.29)*l;
    return max(base,harbingerRadiance(art,profile));
}
vec3 abyssalRadiance(vec3 art,uint mode) {
    if((mode&MODE_ABYSSAL_INDEXED)!=0u)return harbingerRadiance(art,abyssalIndexedProfile(mode));
    if((mode&(MODE_ABYSSAL_BLOODY|MODE_ABYSSAL_BLOOD_SHOT))!=0u)return corruptedColor(art)*corruptedEnergy(art,mode);
    if((mode&MODE_ABYSSAL_SOUL)!=0u)return abyssalRadiance(art);
    return ghoulEmissionColor(art,mode)*ghoulEnergy(art,mode);
}
vec3 abyssalPaint(vec3 art,uint mode) {
    if((mode&MODE_ABYSSAL_INDEXED)!=0u)return harbingerPaint(art,abyssalIndexedProfile(mode));
    if((mode&(MODE_ABYSSAL_BLOODY|MODE_ABYSSAL_BLOOD_SHOT))!=0u){
        float l=dot(art,vec3(.299,.587,.114));
        return mix(vec3(.32,.055,.075)*l,corruptedColor(art),corruptedEnergy(art,mode));
    }
    if((mode&MODE_ABYSSAL_SOUL)!=0u)return abyssalPaint(art);
    float l=dot(art,vec3(.299,.587,.114));
    vec3 base=(mode&MODE_ABYSSAL_PORTAL)!=0u?vec3(.20,.08,.38)*l:vec3(.39,.25,.29)*l;
    return mix(base,ghoulEmissionColor(art,mode),ghoulEnergy(art,mode));
}
