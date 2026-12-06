// Palette-indexed texel reads: R holds the PLAYPAL index, G the WAD coverage.
// Walls and flats also carry palette mip levels (see paletteMips in scene3d/images.cpp);
// uv is in texels of the level read.
vec4 texelAt(sampler2D image,sampler2D palette,ivec2 p,bool wrap,int level) {
    ivec2 size=textureSize(image,level);
    p=wrap?wrapTexel(p,size):clamp(p,ivec2(0),size-1);
    vec2 s=texelFetch(image,p,level).rg;
    vec4 color=texelFetch(palette,ivec2(int(round(s.r*255.0)),0),0);color.a=s.g;
    return color;
}
vec4 texel(sampler2D image,sampler2D palette,ivec2 p,bool wrap) {return texelAt(image,palette,p,wrap,0);}
vec4 indexedAt(sampler2D image,sampler2D palette,vec2 uv,bool filtered,bool wrap,int level) {
    if(!filtered) return texelAt(image,palette,ivec2(floor(uv)),wrap,level);
    vec2 p=uv-0.5;ivec2 q=ivec2(floor(p));vec2 f=fract(p);
    vec4 a=texelAt(image,palette,q,wrap,level),b=texelAt(image,palette,q+ivec2(1,0),wrap,level);
    vec4 c=texelAt(image,palette,q+ivec2(0,1),wrap,level),d=texelAt(image,palette,q+ivec2(1,1),wrap,level);
    a.rgb*=a.a;b.rgb*=b.a;c.rgb*=c.a;d.rgb*=d.a;
    vec4 result=mix(mix(a,b,f.x),mix(c,d,f.x),f.y);
    if(result.a>0.0) result.rgb/=result.a;
    return result;
}
vec4 indexed(sampler2D image,sampler2D palette,vec2 uv,bool filtered,bool wrap) {return indexedAt(image,palette,uv,filtered,wrap,0);}
// Sharp bilinear: texel coordinates that hold each texel flat and blend only
// a band of the given width (in texels, at most one) across its edges. Read
// bilinearly, a band one screen pixel wide gives clean edges with no blur.
vec2 sharpen(vec2 uv,vec2 width) {
    vec2 p=uv-0.5,q=floor(p),w=clamp(width,vec2(1e-3),vec2(1.0))*0.5;
    return q+smoothstep(0.5-w,0.5+w,p-q)+0.5;
}
// Glowing eyes (platform/sprite_eyes.h, stamped in scene3d/images.cpp) sit
// in sprite normals no silhouette has: x all the way right, y over halfway
// down. Returns the glow: 1 at the painted spot, 2/3 where it spread.
float eyeGlow(sampler2D image,vec2 uv) {
    vec2 n=texelFetch(image,clamp(ivec2(floor(uv)),ivec2(0),textureSize(image,0)-1),0).ba;
    return n.x>0.995&&n.y>0.74?(n.y*255.0-192.0)/63.0:0.0;
}
// Masks (texture B channel) read as nearest or bilinear with repeat; the
// image is bound with a linear repeat sampler.
float maskAt(sampler2D image,vec2 uv,bool filtered) {
    if(filtered) return textureLod(image,uv/vec2(textureSize(image,0)),0.0).b;
    return texelFetch(image,wrapTexel(ivec2(floor(uv)),textureSize(image,0)),0).b;
}

float weaponEmission(sampler2D image,vec2 uv,uint mode) {
    const uint flags=MODE_SCREEN|MODE_SPRITE|MODE_WEAPON_EMISSION;
    if((mode&(flags|MODE_FUZZ))!=flags)return 0.0;
    ivec2 size=textureSize(image,0);
    bool relit=(mode&MODE_RELIT)!=0u;
    int width=relit?(size.x-2)/2:size.x;
    ivec2 p=clamp(ivec2(floor(uv)),ivec2(0),ivec2(width,size.y)-1);
    if(relit)return texelFetch(image,p+ivec2(width+2,0),0).g;
    return texelFetch(image,p,0).b;
}

float monsterHandEmission(sampler2D image,vec2 uv,uint mode) {
    const uint flags=MODE_SPRITE|MODE_MONSTER_HAND_FIRE;
    if((mode&(flags|MODE_SCREEN|MODE_FUZZ|MODE_SOFT|MODE_WOUND))!=flags)return 0.0;
    ivec2 p=clamp(ivec2(floor(uv)),ivec2(0),textureSize(image,0)-1);
    vec2 sampleColor=texelFetch(image,p,0).rg;
    float index=round(sampleColor.r*255.0);
    return index>=112.0&&index<=127.0?(1.0-.6*(index-112.0)/15.0)*sampleColor.g:0.0;
}

float signalMaskTexel(sampler2D image,ivec2 p,ivec2 size,float pulse) {
    vec4 sampleColor=texelFetch(image,wrapTexel(p,size),0);
    int index=int(round(sampleColor.r*255.0));
    return sampleColor.b*(index>=176&&index<=191?pulse:1.0);
}

// Pulse the red palette ramp before filtering so adjacent steady LEDs stay lit.
float signalMaskAt(sampler2D image,vec2 uv,bool filtered,float time) {
    ivec2 size=textureSize(image,0);
    float pulse=signalGlow(time);
    if(!filtered)return signalMaskTexel(image,ivec2(floor(uv)),size,pulse);
    vec2 p=uv-0.5,f=fract(p);
    ivec2 q=ivec2(floor(p));
    return mix(mix(signalMaskTexel(image,q,size,pulse),signalMaskTexel(image,q+ivec2(1,0),size,pulse),f.x),
               mix(signalMaskTexel(image,q+ivec2(0,1),size,pulse),signalMaskTexel(image,q+ivec2(1,1),size,pulse),f.x),f.y);
}

// Isolated module artwork uses a separate cached blue-channel mask. No
// emission on native sprites, wounds, decals, or sector-packed soft sprites.
vec3 moduleSpriteRadiance(sampler2D art,vec2 uv,uint mode,uint tint,vec3 paint){
    const uint flags=MODE_SPRITE|MODE_MODULE_EMISSION;
    if((mode&(flags|MODE_SCREEN|MODE_SOFT|MODE_WOUND|MODE_FUZZ))!=flags)return vec3(0.0);
    ivec2 p=clamp(ivec2(floor(uv)),ivec2(0),textureSize(art,0)-1);
    float e=texelFetch(art,p,0).b;
    vec3 hue=tint==0u?paint/max(max(paint.r,max(paint.g,paint.b)),.001):unpackUnorm4x8(tint).rgb;
    return hue*e;
}
