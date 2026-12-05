// ArcWire scars share the existing decal and additive effect batches.
// Native contact records are authoritative; no renderer-created gameplay effects.
static void drawArcWireThermal(const Uniforms &camera){
    if(!settings.gunImpacts)return;
    P_WcfArcVisitWalls(+[](const wcf_arc_wall *m,void *opaque){
        const auto &view=*static_cast<const Uniforms*>(opaque);
        if(m->line<0||m->line>=numlines||m->side<0||m->side>1)return;
        WallSpan span;if(!wallSpan(lines[m->line],m->side,m->section,span,true)||span.texture<=0||span.texture==skytexture)return;
        float dx=span.b.x-span.a.x,dy=span.b.y-span.a.y,len=std::hypot(dx,dy);if(len<.01f)return;
        float tx=dx/len,ty=dy/len,nx=ty,ny=-tx;
        float x=units(m->x),y=units(m->y),z=span.anchor+units(m->relativeZ);
        if(std::hypot(x-view.eye[0],y-view.eye[1])>1400.f)return;
        if((view.eye[0]-x)*nx+(view.eye[1]-y)*ny<=0.f)return;
        float u=std::clamp((x-span.a.x)*tx+(y-span.a.y)*ty,0.f,len);
        float hw=std::clamp(units(m->halfWidth),7.f,48.f),hh=4.0f;
        float lo=std::max(0.f,u-hw),hi=std::min(len,u+hw),bottom=std::max(span.bottom,z-hh),top=std::min(span.top,z+hh);
        if(hi<=lo||top<=bottom)return;
        WallHit hit{m->line,m->side,m->section};
        const float age=std::clamp((m->age+renderFraction)/(7.f*TICRATE),0.f,1.f);
        const unsigned phase=unsigned(std::lround(age*65535.f));
        const int texture=monsterGlowImage();
        auto vert=[&](float along,float zz,bool hot){
            Vertex q{span.a.x+tx*along+nx*.28f,span.a.y+ty*along+ny*.28f,zz,
                32.f+32.f*(along-u)/hw,32.f-32.f*(zz-z)/hh,.94f,MODE_ARC_THERMAL|MODE_ARC_WALL|(hot?MODE_THERMAL_BODY_HOT:0u)};
            q.statics=phase;q.red=1.f;q.green=1.f;q.blue=float(hash32(uint32_t(m->line)^uint32_t(m->x))&65535u)/65535.f;return q;
        };
        // Clip in short strips so edited wall holes cannot acquire a floating scar.
        const int segments=std::clamp(int(std::ceil((hi-lo)/8.f)),1,12);
        for(int i=0;i<segments;i++){
            float a=lo+(hi-lo)*i/segments,b=lo+(hi-lo)*(i+1)/segments;bool ok=true;
            for(float k:{a,(a+b)*.5f,b})for(float h:{bottom,(bottom+top)*.5f,top})ok=ok&&goreWallSupport(hit,span,k,h);
            if(!ok)continue;
            quad(decalBatches[texture],vert(a,top,false),vert(b,top,false),vert(b,bottom,false),vert(a,bottom,false));
            if(settings.emissive&&age<1.f)quad(effectAddBatches[texture],vert(a,top,true),vert(b,top,true),vert(b,bottom,true),vert(a,bottom,true));
        }
        if(settings.emissive&&m->age<14){
            float t=(m->age+renderFraction)/14.f;
            for(int i=0;i<4;i++){
                float a=(hashUnit(i,2,uint32_t(m->line))-.5f)*2.f;
                float sx=x+nx*(2+t*8)+tx*a*t*hw,sy=y+ny*(2+t*8)+ty*a*t*hw;
                drawHellfireGlow(view,{sx,sy,z+t*(9+i*2)-t*t*6},.8f,1.4f,0,{1.f,.55f,.13f},.75f*(1-t),true,false);
            }
        }
        if(settings.environmentEffects&&age<.7f){
            float t=std::fmod(m->age*.035f+renderFraction*.035f,1.f);
            fluidWeatherSmoke(view,x+nx*3,y+ny*3,z+4+t*12,2+t*4,3+t*5,{.31f,.29f,.27f},.12f*(1-age)*(1-t),t,16);
        }
    },(void*)&camera);
    if(!settings.environmentEffects)return;
    struct BodyFx {const Uniforms *view;int count=0;} ctx{&camera};
    P_WcfArcVisitBodies(+[](const mobj_t *a,const wcf_arc_body *m,void *opaque){
        auto &ctx=*static_cast<BodyFx*>(opaque);const auto &view=*ctx.view;
        if(ctx.count>=12||m->age>=6*TICRATE||std::hypot(units(a->x)-view.eye[0],units(a->y)-view.eye[1])>850.f)return;
        ++ctx.count;
        float x,y,z;interpolatedPosition(*a,renderFraction,x,y,z);z+=units(a->height)*.65f;
        const float time=(m->age+renderFraction)/TICRATE,heat=std::clamp(1.f-time/4.f,0.f,1.f);
        if(settings.emissive&&heat>0.f)for(int i=0;i<3;i++){
            float t=std::fmod(time*.85f+i/3.f,1.f),angle=i*2.399f+time;
            drawHellfireGlow(view,{x+std::cos(angle)*t*10,y+std::sin(angle)*t*10,z+t*12},1.2f,1.2f,0,{1.f,.36f,.045f},.8f*heat*(1-t),true,false);
        }
        float t=std::fmod(time*.7f,1.f);
        fluidWeatherSmoke(view,x+t*2,y,z+3+t*14,2+t*5,3+t*7,{.27f,.26f,.25f},.16f*(1-time/6.f)*(1-t),t,16);
    },&ctx);
}
