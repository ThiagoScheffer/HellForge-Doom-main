// Live equipment presentation only. No light source or optical-emission changes.
vec3 equipmentWeaponLift(vec3 shaded,vec3 albedo){return max(shaded,albedo*.78);}
vec3 equipmentAdaptiveLift(vec3 shaded,vec3 albedo){
    float l=dot(max(shaded,vec3(0)),vec3(.2126,.7152,.0722));
    float gain=(1.0-smoothstep(.15,.72,l))*.68;
    return max(shaded,albedo*gain);
}
vec3 equipmentBlood(vec3 shaded,vec3 albedo,uint tag){
    float l=max(albedo.r,max(albedo.g,albedo.b));
    vec3 tint=tag==SPECTRAL_CORRUPTED_TAG?vec3(.86,.12,.29):tag==SPECTRAL_PITCH_TAG?vec3(.43,.15,.70):vec3(.76,.24,1.0);
    return mix(shaded,tint*(.54+.46*l),.88);
}
vec3 equipmentBleeding(vec3 shaded,vec3 albedo){
    float l=max(albedo.r,max(albedo.g,albedo.b));
    return max(shaded,albedo*.60+vec3(.21,.065,.30)*(.55+.45*l));
}
vec3 equipmentSpectre(vec3 shaded,vec3 albedo){
    return max(shaded*.60,albedo*vec3(.64,.22,.24)+vec3(.17,.025,.035));
}
bool equipmentSpectralActor(uint mode){
    return (mode&(MODE_SCREEN|MODE_SOFT|MODE_WOUND|MODE_SPRITE|MODE_SPECTRAL_MONSTER))==(MODE_SPRITE|MODE_SPECTRAL_MONSTER);
}
