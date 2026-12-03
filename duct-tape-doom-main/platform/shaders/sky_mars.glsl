// Mars is authored pixel-art, not a procedurally repainted sphere. The embedded
// 1024x1024 RGBA artwork is mapped into the existing angular celestial disc.
// If the optional texture cannot be allocated, retain the former procedural
// sphere as a safe fallback. Lighting below is a small render-time grade only;
// the source texture and its surface detail are never rewritten.
vec3 marsCenter() {
    // Align the HD Deimos hero disc with the approved panorama at its reference view.
    if(int(dystopian.x)==3&&dystopianPass.w>.5)return sunDirectionFromAngles(-0.46,.80);
    return sunDirectionFromAngles(-0.9,celestialOptions.y>0.25?0.75:0.65);
}
float marsDiskMask(vec3 ray) {
    float edge=cos(celestialOptions.y);
    return smoothstep(edge-0.0006,edge+0.0006,dot(ray,marsCenter()));
}
vec3 marsProceduralFallback(vec3 ray,vec3 right,vec3 up) {
    vec2 p=vec2(dot(ray,right),dot(ray,up))/max(sin(celestialOptions.y),1e-4);
    p/=max(1.0,length(p));
    vec3 n=vec3(p,sqrt(max(0.0,1.0-dot(p,p))));
    vec2 uv=vec2(atan(n.x,n.z)/6.2831853+.5,asin(clamp(n.y,-1.0,1.0))/3.14159265+.5);
    float broad=textureLod(skyCloudPattern,uv*2.1+vec2(.27,.41),0.0).r;
    float detail=textureLod(skyCloudPattern,uv*8.3+vec2(.64,.19),0.0).r;
    float dust=smoothstep(.34,.69,broad*.8+detail*.2);
    vec3 ground=mix(vec3(.25,.105,.071),vec3(.79,.40,.21),dust);
    ground*=.85+.30*detail;
    float cap=smoothstep(.88,.98,abs(n.y+.025*(detail-.5)));
    ground=mix(ground,vec3(.88,.80,.70),cap*.80);
    float phase=clamp(celestialOptions.w,0.0,1.0);
    vec3 light=normalize(vec3(mix(1.0,.52,phase),.23,mix(-.28,.83,phase)));
    float illumination=.018+.982*smoothstep(-.035,.12,dot(n,light))*max(dot(n,light),0.0);
    vec3 color=ground*illumination;
    color+=vec3(.17,.070,.025)*pow(1.0-n.z,5.0)*max(dot(n,light),0.0);
    return color;
}
vec3 skyMars(vec3 sky,vec3 ray) {
    if(celestialOptions.z<=0.0)return sky;
    vec3 center=marsCenter();
    // Projected radial distance is also small behind a disc; do not draw its halo there.
    if(int(dystopian.x)==3&&dystopianPass.w>.5&&dot(ray,center)<=0.0)return sky;
    vec3 right=normalize(cross(vec3(0,0,1),center));
    vec3 up=cross(center,right);
    vec2 projected=vec2(dot(ray,right),dot(ray,up))/max(sin(celestialOptions.y),1e-4);
    float radial=length(projected);
    float disk=marsDiskMask(ray);
    float phase=clamp(celestialOptions.w,0.0,1.0);
    vec3 result=sky;
    if(disk>0.0) {
        if(textureSize(marsPlanet,0).x>1) {
            // The original planet occupies a 780.6px diameter within the
            // 1024px source. Sample that exact region without resizing or
            // repainting the 1024px source artwork.
            // Only the Deimos hero view turns the existing artwork toward its
            // brighter hemisphere. No resampling or new planetary texture.
            bool hero=int(dystopian.x)==3&&dystopianPass.w>.5;
            vec2 artDirection=hero?-projected:projected;
            vec2 uv=vec2(.496582,.497559)+vec2(artDirection.x,-artDirection.y)*.381152;
            vec4 artwork=texture(marsPlanet,uv);
            float coverage=disk*artwork.a*celestialOptions.z;
            if(coverage>0.0001) {
                // A restrained warm-orange lift strengthens the authored
                // highlights while leaving the dark geological regions intact.
                vec3 warmGain=mix(vec3(1.025,1.000,.980),vec3(1.140,1.045,.940),phase);
                vec3 color=artwork.rgb*warmGain;
                if(hero){
                    // Reference-relative colour grade: preserve relief and pixels,
                    // restrain the very bright orange limb at this enlarged size.
                    float grey=dot(color,vec3(.299,.587,.114));
                    color=mix(color,vec3(grey),.14)*vec3(.87,.90,.96);
                    coverage*=mix(.45,1.0,smoothstep(.11,.37,ray.z));
                }
                float luminance=dot(artwork.rgb,vec3(.299,.587,.114));
                color+=vec3(.035,.009,.0015)*smoothstep(.08,.62,luminance)*phase;
                float innerRim=exp(-pow((1.0-radial)*10.0,2.0))*phase;
                color+=vec3(.075,.020,.0035)*innerRim;
                result=mix(sky,color*sqrt(skyEmissionGain()),coverage);
            }
        } else {
            // The original noise-based Mars remains available if the embedded
            // artwork texture cannot be created on the current GPU.
            vec3 fallback=marsProceduralFallback(ray,right,up);
            result=mix(sky,fallback*sqrt(skyEmissionGain()),disk*celestialOptions.z);
        }
    }
    // A very soft amber atmospheric rim sits outside the opaque pixel-art
    // silhouette. It is composited before clouds, fog and foreground geometry.
    float halo=exp(-pow((radial-1.035)/.065,2.0))*.055*celestialOptions.z;
    result+=vec3(1.0,.29,.075)*halo*sqrt(skyEmissionGain());
    return result;
}
