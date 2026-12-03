// Preserve indexed WAD silhouettes, turn warm fire into violet radiance.
// This is an artwork heuristic: a neutral skull is dark, only warm texels emit.
bool abyssalSprite(uint mode) {
    return (mode&(MODE_SPRITE|MODE_ABYSSAL_SOUL|MODE_SOFT|MODE_SCREEN|MODE_WOUND)) == (MODE_SPRITE|MODE_ABYSSAL_SOUL);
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
