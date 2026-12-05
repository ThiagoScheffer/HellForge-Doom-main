// Hellfire thermal contacts. Included by impacts.cpp after the existing
// monster-projectile wall-melt renderer. Cosmetic, no native actor ownership.
int hellfireWallImpact(line_t *line,int side,fixed_t fx,fixed_t fy,fixed_t fz){
    if(!line||side<0||side>1||!thermalWallMeltEnabled()||!p_hellfire_visuals||!P_HellfireEnabled())return 0;
    if(line->sidenum[side]<0)return 0;
    const float x=units(fx),y=units(fy),z=units(fz);
    const auto *back=side?line->frontsector:line->backsector;
    int part=!back?0:z>=units(back->ceilingheight)?1:z<=units(back->floorheight)?2:-1;
    WallSpan span;
    if(part<0||!wallSpan(*line,side,part,span,true)||span.texture<=0||span.texture==skytexture||
       z<span.bottom-.05f||z>span.top+.05f||!monsterProjectileNearPlayer(x,y,z)||SV_Edited(x,y,z))return 0;
    float dx=span.b.x-span.a.x,dy=span.b.y-span.a.y,len=std::hypot(dx,dy);
    if(len<.01f)return 0;
    float u=std::clamp(((x-span.a.x)*dx+(y-span.a.y)*dy)/len,0.f,len),nx=dy/len,ny=-dx/len;
    resetMonsterProjectileEffects();
    // Use the original Mancubus profile, including its clipping, heat/cooling,
    // scorch/drip animation and edited-surface support validation.
    WallHit hit{int(line-lines),side,part,0.f};
    const float radius=addThermalWallMelt(hit,u,z-span.anchor,nx,ny,MT_FATSHOT);
    if(radius>0&&settings.emissive)
        sparkFlash(x+nx,y+ny,z,radius*2.8f,.72f*thermalWallIntensity(),{1.f,.62f,.19f});
    return 1; // Also handles a same-tic duplicate; don't add a bullet decal.
}
struct HellfireBodyMelt {
    float localX=0,localY=0,height=.5f,seed=0;
    int born=0;
};
static constexpr int hellfireBodyLife=12*TICRATE;
static constexpr size_t maxHellfireBodies=48;
static std::unordered_map<const mobj_t *,HellfireBodyMelt> hellfireBodyMelts;
static unsigned hellfireBodyLevel=~0u;
static size_t hellfireBodyVertices=0;
void beginHellfireBodyFrame(){hellfireBodyVertices=0;}
void clearHellfireBodyMelts(){hellfireBodyMelts.clear();hellfireBodyLevel=r_levelserial;}
void forgetHellfireBodyMelt(const mobj_t *a){hellfireBodyMelts.erase(a);}
static bool hellfireBodyEnabled(){return settings.accelerated&&p_hellfire_visuals&&p_hellfire_char&&P_HellfireEnabled()&&gamestate==GS_LEVEL;}
static bool hellfireBodyAlive(const HellfireBodyMelt &m){return leveltime>=m.born&&leveltime-m.born<hellfireBodyLife;}
bool hellfireBodyMeltActive(const mobj_t *a){
    if(settings.accelerated&&settings.gunImpacts&&P_WcfArcBody(a,nullptr))return true;
    if(hellfireBodyMelts.empty()||hellfireBodyLevel!=r_levelserial||!hellfireBodyEnabled())return false;
    auto it=hellfireBodyMelts.find(a);return it!=hellfireBodyMelts.end()&&hellfireBodyAlive(it->second);
}
void hellfireBodyImpact(const mobj_t *a,float hx,float hy,float hz){
    if(!a||a->player||(!(a->flags&MF_COUNTKILL)&&a->type!=MT_SKULL)||!hellfireBodyEnabled()||
       !std::isfinite(hx)||!std::isfinite(hy)||!std::isfinite(hz))return;
    if(hellfireBodyLevel!=r_levelserial)clearHellfireBodyMelts();
    for(auto it=hellfireBodyMelts.begin();it!=hellfireBodyMelts.end();)
        if(!hellfireBodyAlive(it->second))it=hellfireBodyMelts.erase(it);else ++it;
    if(!hellfireBodyMelts.count(a)&&hellfireBodyMelts.size()>=maxHellfireBodies){
        auto it=std::min_element(hellfireBodyMelts.begin(),hellfireBodyMelts.end(),[](const auto &x,const auto &y){return x.second.born<y.second.born;});
        hellfireBodyMelts.erase(it);
    }
    float angle=a->angle*(2.f*doomPi/4294967296.f),cs=std::cos(angle),sn=std::sin(angle);
    hx=std::clamp(hx,-1.f,1.f);hy=std::clamp(hy,-1.f,1.f);hz=std::clamp(hz,.12f,.88f);
    const float seed=float(hash32(uint32_t(a->x)^hash32(uint32_t(a->y))^uint32_t(leveltime))&65535u)/65535.f;
    hellfireBodyMelts[a]={hx*cs+hy*sn,-hx*sn+hy*cs,hz,seed,leveltime};
    if(settings.emissive){
        const float h=a->info?units(a->info->height):units(a->height);
        sparkFlash(units(a->x)+hx*units(a->radius),units(a->y)+hy*units(a->radius),units(a->z)+hz*h,68.f,.68f,{1.f,.63f,.21f});
    }
}
void drawHellfireBodyMelt(const mobj_t *a,const Uniforms &camera,const Image &image,int key,bool flipped,
                          float rx,float ry,const std::vector<Vertex> &geometry,size_t first){
    if(!hellfireBodyMeltActive(a)||key>=0||first>=geometry.size()||image.width<=0||image.height<=0)return;
    // Reuse the actual drawn triangles (including pose and wound cuts). Shader
    // samples the same texture's coverage. No separate floating body decal.
    wcf_arc_body arc{};
    const bool arcMark=settings.gunImpacts&&P_WcfArcBody(a,&arc);
    HellfireBodyMelt mark;
    if(arcMark){mark.localX=arc.localX;mark.localY=arc.localY;mark.height=arc.height;
        mark.seed=float(hash32(uint32_t(a->type)*7919u+uint32_t(arc.height*65535.f))&65535u)/65535.f;
        mark.born=leveltime-arc.age;
    }else mark=hellfireBodyMelts.find(a)->second;
    float angle=a->angle*(2.f*doomPi/4294967296.f),cs=std::cos(angle),sn=std::sin(angle);
    float dx=mark.localX*cs-mark.localY*sn,dy=mark.localX*sn+mark.localY*cs;
    float u=std::clamp(.5f+.30f*(dx*rx+dy*ry),.12f,.88f);
    if(flipped)u=1.f-u;
    float v=1.f-mark.height;
    const float life=arcMark?4.f*TICRATE:float(hellfireBodyLife);
    const float age=std::clamp((leveltime-mark.born+std::clamp(renderFraction,0.f,1.f))/life,0.f,1.f);
    const unsigned phase=unsigned(std::lround(age*65535.f));
    const float radiusX=arcMark?.68f:std::clamp(16.f/image.width,.08f,.33f),radiusY=arcMark?.075f:std::clamp(14.f/image.height,.10f,.40f);
    const float glow=std::clamp(settings.infernalEmission/100.f,0.f,1.f);
    const bool hotLayer=settings.emissive&&glow>0&&age<(arcMark?1.f:.40f);
    const size_t count=geometry.size()-first;
    // A single body mark per actor, bounded generated geometry. Complex
    // ragdoll/voxel meshes do not use this sprite overlay.
    const size_t cost=count*(hotLayer?2:1);
    if(count>4096||hellfireBodyVertices+cost>12288)return;
    hellfireBodyVertices+=cost;
    auto &base=effectBatches[-1-key];auto &hot=effectAddBatches[-1-key];
    for(size_t i=first;i<geometry.size();++i){
        Vertex b=geometry[i];b.mode=MODE_THERMAL_BODY_MELT|(arcMark?MODE_ARC_THERMAL:0u)|(arcMark&&arc.gib?MODE_ARC_GIB:0u);
        b.x-=camera.forward[0]*.18f;b.y-=camera.forward[1]*.18f;b.z-=camera.forward[2]*.18f;
        b.sunU=u;b.sunV=v;b.statics=phase;b.red=radiusX;b.green=radiusY;b.blue=mark.seed;b.light=.92f;
        base.push_back(b);
        if(hotLayer){b.mode|=MODE_THERMAL_BODY_HOT;b.light=.55f+.45f*glow;hot.push_back(b);}
    }
}
