// Procedural internal optical reflections, in viewport-height units.
// Visibility is reduced separately; no depth probes or ray marching per pixel.
float lensRing(vec2 q,float radius,float width) {
    float d=length(q);
    float v=(d-radius)/max(width,.0001);
    return exp(-v*v);
}
float lensDisc(vec2 q,float radius) {
    return 1.0-smoothstep(radius*.72,radius,length(q));
}
vec3 lensGhost(vec2 q,float radius,vec3 tint,float chroma) {
    if(dot(q,q)>radius*radius*1.96)return vec3(0.0);
    float edge=lensRing(q,radius,radius*.075);
    float interior=lensDisc(q,radius)*.045;
    vec3 split=vec3(lensRing(q,radius*(1.0+chroma),radius*.035),
                    edge,lensRing(q,radius*(1.0-chroma),radius*.035));
    return tint*(edge*.46+interior)+split*.18;
}
vec3 lensOptics(vec2 uv,vec2 source,float aspect,vec3 energy,bool solar,vec3 controls) {
    // Controls: optical style, streak strength, ghost strength.
    vec2 scale=vec2(aspect,1.0),q=(uv-source)*scale;
    float style=controls.x,streak=controls.y,ghost=controls.z;
    float cinematic=style==1.0?1.0:0.0,anamorphic=style==2.0?1.0:0.0;
    float a=max(energy.r,max(energy.g,energy.b));
    if(a<=.00001)return vec3(0.0);
    vec3 tint=energy/a;
    float core=solar?.035:.027;
    float halo=exp(-dot(q,q)/(core*core));
    float spread=solar?.23:.17;
    spread*=1.0+.75*cinematic+1.8*anamorphic;
    float stripe=exp(-abs(q.x)/spread)*exp(-abs(q.y)/(solar?.0030:.0020));
    // Soft diffraction; no full-screen star cross.
    float rays=exp(-length(q)/(solar?.065:.034))*
        (exp(-abs(q.x)*210.0)+exp(-abs(q.y)*210.0)+
         cinematic*(exp(-abs(q.x+q.y)*180.0)+exp(-abs(q.x-q.y)*180.0)));
    vec3 light=tint*(halo*.23+stripe*streak*(.50+.30*anamorphic)+rays*.045);
    vec2 axis=vec2(.5)-source;
    float axisFade=smoothstep(.015,.13,length(axis*scale));
    int count=solar?5:2;
    const float offsets[5]=float[5](.32,.70,1.24,1.66,2.10);
    const float sizes[5]=float[5](.040,.024,.077,.118,.048);
    const float strengths[5]=float[5](.60,.48,.72,.56,.35);
    for(int i=0;i<count;++i) {
        float f=solar?offsets[i]:(i==0?.65:1.58);
        float radius=(solar?sizes[i]:(i==0?.025:.052))*(1.0+.25*cinematic);
        vec2 delta=(uv-(source+axis*f))*scale;
        delta.x/=1.0+.65*anamorphic;
        vec3 coating=solar?mix(tint,i%2==0?vec3(.43,.82,.68):vec3(.95,.68,.38),.35):tint;
        light+=lensGhost(delta,radius,coating,.025+.02*cinematic)*
            ghost*axisFade*(solar?strengths[i]:.42)*(.40+.28*cinematic);
    }
    return max(light,vec3(0.0))*a*(solar?1.0:1.65);
}
