// Lighting of walls and flats.
// Part of world.frag, which declares the resources these read.
// Walls and flats: the static light from the bake (shaped by its direction
// with bake-only lights), bounce, and dynamic lights with bump detail and
// gloss, added to pulse; highlights and wet blood glints into specular.
// glassy surfaces use the glass dome (screenNormal) for their normal.
float solarReflectionGlare(float directSun,float highlight,float gloss,float facing,float grazing,float strength) {
    float edge=1.0-saturate(facing);
    float fresnel=.06+.94*edge*edge*edge*edge*edge;
    float shoulder=sqrt(max(highlight,0.0));
    float response=clamp(gloss,0.0,1.0)*(.65*highlight+.35*shoulder)*(.35+.65*fresnel);
    return min(.55,directSun*response*2.6)*strength*grazing;
}
void surfaceLight(SectorLit lit,bool mapped,vec3 normal,vec3 screenNormal,bool glassy,bool blood,vec4 color,
                  vec3 dp1,vec3 dp2,vec2 duv1,vec2 duv2,LivingShading living,LiquidSurface liquid,float water,float rainFilm,inout vec3 pulse,inout vec3 specular,inout vec3 pickupTint) {
    uint bakeFlags=uint(c.flashlightTint.w);
    vec4 baked=lit.baked,direction=lit.direction;vec3 bounce=lit.bounce;float shownLight=lit.shown,occlusion=lit.occlusion;
    vec3 specularBefore=specular;
    uvec2 mask=vLightMask;
    // Bake-only lights: the bake's direction (share in b) stands in
    // for the static lights' dynamic copies, so its light also takes
    // bump detail and gloss where it is bright enough to show them.
    bool useBake=mapped&&c.bake.x>0.0;
    float staticKept=useBake?bakeKept(baked.rgb,bakeHeadroom(shownLight)):1.0;
    vec3 staticLight=useBake?baked.rgb*staticKept*occlusion:vec3(0);
    float staticShare=useBake&&c.bake.z>0.0?direction.b:0.0;
    bool staticDetail=staticShare>0.05&&dot(staticLight,vec3(0.299,0.587,0.114))>0.02;
    uint material=uint(frameMean.a)&15u;
    bool ice=material==1u&&!blood&&!glassy;
    // The old lamp-only detail gate left unlit metal/palette materials with
    // zero gloss even when the global source or the sky reached them.
    // Do not enable extra relief work on explicitly matte materials.
    bool skyGlossMaterial=material<=2u||material==4u||material==6u||material==8u;
    bool celestialDetail=mapped&&skyGlossMaterial&&!blood&&!glassy&&
        (c.sun.w*max(baked.a,0.0)*lit.sunTransmission>0.001||lit.skyFill>0.002);
    bool detail=liquid.kind==0u&&(vMode&MODE_ROCK)==0u&&(bakeFlags&FEATURE_SURFACE_DETAIL)!=0u&&
                (any(notEqual(mask,uvec2(0)))||staticDetail||ice||celestialDetail);
    // Glass is smooth: its bulge replaces the artwork's bump detail,
    // and it takes a tighter, stronger highlight than painted metal.
    float busy=0.0;
    bool tiles=(bakeFlags&(normal.z>0.5?FEATURE_UNEVEN_TILES:FEATURE_UNEVEN_WALLS))!=0u&&!blood;
    vec3 bumped=glassy?screenNormal:detail?detailNormal(vUV,normal,dp1,dp2,duv1,duv2,tiles,busy):normal;
    bool livingRelief=any(notEqual(living.slope,vec2(0)));
    if(livingRelief) {
        vec3 tangent,bitangent;
        textureFrame(normal,dp1,dp2,duv1,duv2,tangent,bitangent);
        bumped=normalize(bumped-living.slope.x*tangent-living.slope.y*bitangent);
    }
    if(water>0.015) {
        float fade=(1.0-smoothstep(240.0,640.0,length(vWorld-c.eye.xyz)))*
            (1.0-smoothstep(1.5,4.0,max(length(dp1.xy),length(dp2.xy))));
        vec2 phase=vec2(dot(vWorld.xy,vec2(0.36,0.19)),dot(vWorld.xy,vec2(-0.21,0.42)))-c.fog.w*vec2(4.3,3.1);
        vec3 waterNormal=normalize(normal-vec3(sin(phase)*0.025*fade,0.0));
        bumped=normalize(mix(bumped,waterNormal,water));
    }
    if(calmWaterSurface())
        bumped=normalize(mix(bumped,normal,0.8*smoothstep(192.0,1024.0,length(vWorld-c.eye.xyz))));
    if(liquid.kind!=0u) {
        // Existing bubble slope (when present) combines with the analytic wave
        // slope, but the dry wall/flat relief is not added a second time.
        bumped=(liquid.kind&LM_FALL)!=0u?
            tiltNormal(bumped,liquid.slope,dp1,dp2,duv1,duv2):liquidFloorNormal(bumped,liquid.slope);
        livingRelief=true;
    }
    float gloss=0.0,shininess=glassy?64.0:24.0;
    if(glassy) gloss=0.9;
    else if(ice&&detail) {gloss=0.8;shininess=56.0;}
    else if(detail) {
        ivec2 p=wrapTexel(ivec2(floor(vUV)),textureSize(image,0));
        uint index=uint(round(texelFetch(image,p,0).r*255.0));
        float ramp=0.0;
        if(material>=2u) materialGloss(material,index,gloss,ramp);
        else {gloss=paletteGloss(index);ramp=paletteShininess(index);}
        // FEATURE_VARIED_HIGHLIGHTS: each ramp's sharpness is
        // halved where the artwork is grainy and doubled where it runs
        // smooth, per texel. The highlight keeps its energy, so broad
        // ones dim and tight ones brighten against the dark around them;
        // grainy artwork also loses up to a quarter of its gloss.
        if((bakeFlags&FEATURE_VARIED_HIGHLIGHTS)!=0u) {
            shininess=ramp*exp2(1.0-2.0*busy);
            gloss*=(shininess+2.0)/26.0*(1.0-0.25*busy);
        }
        // Worn plates (plateWear) have lost their polish: a broad, dim
        // sheen on the bare metal, none where grime sits.
        if(plateWear>=0.0) {shininess*=0.5;gloss*=0.4*(1.0-plateWear);}
    }
    if(living.finish>0.0&&plateWear<0.0) {
        gloss=mix(gloss,living.gloss,living.finish);
        shininess=mix(shininess,living.sharpness,living.finish);
    }
    if(rainFilm>0.0) {
        // Thin wet film on actual materials. Retain the relief normal and
        // the underlying art: no puddle ripple or mirror on vertical walls.
        float metal=material==4u?1.0:material<=2u?saturate(gloss*2.0):0.0;
        float targetGloss=mix(0.29,0.82,metal);
        float targetShine=mix(20.0,52.0,metal);
        if(material==5u||material==7u||material==9u) {targetGloss=0.16;targetShine=14.0;}
        float wetPatch=0.65+0.35*wearNoise(vUV,5.0,0x72bc48a1u);
        float amount=saturate(rainFilm*wetPatch*1.6);
        gloss=mix(gloss,max(gloss,targetGloss),amount);
        shininess=mix(shininess,targetShine,amount);
    }
    if(liquid.kind!=0u) {
        gloss=mix(liquid.gloss,living.gloss,living.finish);
        shininess=mix(liquid.sharpness,living.sharpness,living.finish);
    }
    gloss=mix(gloss,0.82,water);
    shininess=mix(shininess,46.0,water);
    vec3 view=normalize(c.eye.xyz-vWorld);
    vec3 lampSpecular=vec3(0);
    // Only actual ice uses the broader frosted lobe. The blizzard fog toggle
    // must not affect material roughness. Do not change local lamp highlights.
    bool frostIce=ice&&c.style.w<=-3.0&&c.style.w>-5.0;
    // Existing geometric sky access supplies broad reflected sky radiance.
    // A surface with zero sky access gets none; an overcast surface may reflect the sky
    // without a coherent solar highlight. Water uses its existing ripple normal.
    // True liquid mirrors already sample the rendered sky: do not add a second
    // analytic diffuse reflection to them. Keep the existing monitor glass sheen.
    if(mapped&&!blood&&!glassy&&(vMode&(MODE_MIRROR_FLOOR|MODE_ROCK))==0u&&
       (bakeFlags&FEATURE_SURFACE_DETAIL)!=0u&&lit.skyFill>0.0&&gloss>0.0) {
        vec3 reflected=reflect(-view,bumped);
        float weight=atmosphericReflectionWeight(lit.skyFill*occlusion,gloss,
            dot(bumped,view),reflected.z,frostIce);
        specular+=c.fx.yzw*weight;
    }
    // Wet blood glints under local and direct celestial lights, in a brighter palette
    // color of its own red rather than white: a small, sharp highlight
    // in two hard steps, so a flat splat never lights up as a whole.
    bool wet=blood&&vTint.r>0.0;
    vec3 wetColor=wet?(vTint.g<0.0?vec3(1):texelFetch(paletteLUT,ivec3(round(saturate(color.rgb*1.8+0.04)*31.0)),0).rgb):vec3(0);
    // The global sun is directional just like a distant area light: its
    // visibility comes from the sun bake and its highlight follows the
    // material's bumped normal, gloss and roughness. Keep this outside the
    // local-lamp overload budget; there is only one global source.
    if(mapped&&c.sun.w>0.0&&lit.baked.a>0.0&&(gloss>0.0||wet)) {
        vec3 sunDirection=sunDirectionFromAngles(c.fx2.z,c.outdoor.w);
        float sunFacing=max(dot(normal,sunDirection),0.0);
        float sunVisibility=clamp(lit.baked.a,0.0,1.0);
        float directSun=c.sun.w*globalSunDirectScale*sunVisibility*sunFacing*lit.sunTransmission;
        if(directSun>0.0) {
            vec3 halfVector=sunDirection+view;
            halfVector*=inversesqrt(max(dot(halfVector,halfVector),1e-8));
            float highlight=pow(saturate(dot(bumped,halfVector)),frostIce?shininess*0.65:shininess);
            float grazing=saturate(sunFacing*4.0);
            specular+=c.sun.rgb*directSun*highlight*gloss*grazing*(frostIce?0.34:0.45);
            // Optical reflection is not diffuse light: it follows the same
            // geometric visibility, weather, material normal and gloss as
            // the original solar highlight. No contribution in shadow.
            if(c.equipmentVision.w>0.0&&!blood&&(vMode&MODE_ROCK)==0u&&gloss>0.0) {
                float glare=solarReflectionGlare(directSun,highlight,gloss,dot(bumped,view),grazing,c.equipmentVision.w);
                specular+=c.sun.rgb*glare;
            }
            if(wet) {
                float wetHighlight=pow(saturate(dot(bumped,halfVector)),40.0);
                wetHighlight=wetHighlight>0.6?1.0:wetHighlight>0.3?0.5:0.0;
                specular+=wetColor*c.sun.rgb*directSun*wetHighlight*vTint.r*0.6*grazing;
            }
        }
    }
    // Static lights come from the bake; their dynamic copies only add
    // what it lacks: flicker, bump detail and gloss. The bake's flicker
    // groups (bakeFlicker) are already applied to it. With bake-only lights
    // the bake supplies the rest itself: shading from where the light comes
    // from.
    // A pool's own surface (alpha without a group: its share) is lit
    // by the glow hugging it, not from above: it takes no overhead
    // highlight but a sheen where its ripples mirror the horizon,
    // which shows from afar at grazing angles.
    if(useBake&&c.bake.z>0.0) {
        uint packed=uint(round(direction.a*255.0)),group=packed>>4u;
        float sheenShare=group==0u?float(packed&15u)/15.0:0.0;
        if(staticShare>0.0) {
            vec2 frame=direction.rg*2.0-1.0;
            vec3 t=abs(normal.z)>0.5?vec3(1,0,0):vec3(-normal.y,normal.x,0);
            vec3 b=abs(normal.z)>0.5?vec3(0,1,0):vec3(0,0,1);
            vec3 toLight=normalize(t*frame.x+b*frame.y+normal*sqrt(saturate(1.0-dot(frame,frame))));
            vec3 shaded=staticLight;
            if(detail||livingRelief) {
                float flatFacing=mix(1.0,saturate(dot(normal,toLight)),0.75);
                float bumpFacing=mix(1.0,saturate(dot(bumped,toLight)),0.75);
                shaded*=mix(1.0,bumpFacing/flatFacing,staticShare);
            }
            float grazing=saturate(dot(normal,toLight)*4.0);
            if(gloss>0.0) {
                float highlight=pow(saturate(dot(bumped,normalize(toLight+view))),shininess);
                lampSpecular+=staticLight*staticShare*(1.0-sheenShare)*highlight*gloss*grazing;
                if(sheenShare>0.0) {
                    float horizon=pow(1.0-saturate(dot(reflect(-view,bumped),normal)),6.0);
                    lampSpecular+=staticLight*sheenShare*horizon*gloss*1.5;
                }
            }
            if(wet) {
                float highlight=pow(saturate(dot(bumped,normalize(toLight+view))),40.0);
                highlight=highlight>0.6?1.0:highlight>0.3?0.5:0.0;
                specular+=wetColor*staticLight*staticShare*highlight*vTint.r*0.6*grazing;
            }
            staticLight=shaded;
        }
    }
    // Ice glints where the edges of its grooves tilt the room's light
    // toward the eye: only what they catch beyond the flat surface's own
    // grazing sheen, so the glints sit on ridges over the dark ice, not as
    // a wash over the whole floor.
    if(ice&&detail) {
        float flatSheen=pow(1.0-saturate(dot(reflect(-view,normal),normal)),8.0);
        float ridge=pow(1.0-saturate(dot(reflect(-view,bumped),normal)),8.0);
        specular+=vec3(lit.light*saturate(ridge-flatSheen)*0.6);
    }
    vec3 indirect=mapped?bounce*c.bake.y*occlusion:vec3(0);
    vec3 lampPulse=staticLight+indirect;
    float stipple=flashStipple(vWorld,normal);
    while(any(notEqual(mask,uvec2(0)))) {
        uint word=mask.x!=0u?0u:1u;
        uint i=word*32u+uint(findLSB(mask[word]));
        mask[word]&=mask[word]-1u;
        float amount=flashAt(vWorld,normal,i,stipple);
        if(amount<=0.0) continue;
        // A pickup's colored pool also tints the existing sector light.
        // Multiplication alone on grey stone rounds back to grey in PLAYPAL.
        // The same occluded falloff bounds this tint and it leaves on pickup.
        if(lights[i].direction.w<0.0) {
            vec3 hue=lights[i].color.rgb/max(max(lights[i].color.r,lights[i].color.g),lights[i].color.b);
            pickupTint*=mix(vec3(1),hue,saturate(amount*0.8));
        }
        float bakedShare=useBake?lights[i].baked:0.0;
        amount*=mix(1.0,staticKept,bakedShare);
        if(classicBeam(i)) beamLight+=lights[i].color.rgb*beamSteps(amount)*flashFacing(vWorld,bumped,i);
        else {
            vec3 added=lights[i].color.rgb*amount*(flashFacing(vWorld,bumped,i)-bakedShare*flashFacing(vWorld,normal,i));
            if(lights[i].baked>0.0) lampPulse+=added;
            else {pulse+=added;addedLight+=max(added,vec3(0));}
        }
        if(gloss>0.0) {
            vec3 toLight=normalize(lights[i].position.xyz-vWorld);
            float highlight=pow(saturate(dot(bumped,normalize(toLight+view))),shininess);
            vec3 shine=lights[i].color.rgb*amount*highlight*gloss*saturate(dot(normal,toLight)*4.0);
            if(lights[i].baked>0.0) lampSpecular+=shine;
            else specular+=shine;
        }
        if(wet) {
            vec3 toLight=normalize(lights[i].position.xyz-vWorld);
            float highlight=pow(saturate(dot(bumped,normalize(toLight+view))),40.0);
            highlight=highlight>0.6?1.0:highlight>0.3?0.5:0.0;
            specular+=wetColor*lights[i].color.rgb*amount*highlight*vTint.r*0.6*saturate(dot(normal,toLight)*4.0);
        }
    }
    // Include the live bump/gloss copies in the same local lamp budget.
    // Otherwise hundreds of overlapping emitters bypass the baked limiter.
    float combinedKept=bakeOverloadScale(max(lampPulse+lampSpecular,vec3(0)));
    pulse+=lampPulse*combinedKept;
    lampLight+=max(lampPulse,vec3(0))*combinedKept;
    specular+=lampSpecular*combinedKept;
    // Ice glints in its own deep blue, not white, so the ridges keep the
    // contrast of the original art instead of washing it pale.
    if(ice&&detail) {
        vec3 hue=color.rgb/max(max(color.r,color.g),max(color.b,0.05));
        specular=specularBefore+(specular-specularBefore)*mix(vec3(1),hue,0.8);
    }
}
