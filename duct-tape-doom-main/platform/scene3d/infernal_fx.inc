// Render-only Hellfire effects; included by impacts.cpp inside doom3d.
// No damage, actor spawning, or native random draws.
namespace infernal = doom_infernal_fx;
static infernal::Pool infernalPool;
static infernal::MicroFirePool microfirePool;
std::vector<Vertex> infernalEmissionVertices;
static int infernalLastTic=-1;
static bool infernalActive(){return settings.infernalFX&&settings.infernalStyle!=0&&p_hellfire_visuals&&P_HellfireEnabled();}
static infernal::Config infernalConfig(){
    auto pct=[](float v,float max){return std::isfinite(v)?std::clamp(v*.01f,0.f,max):0.f;};
    return {std::clamp(settings.infernalQuality,0,2),pct(settings.infernalDensity,1.5f),
        pct(settings.infernalTurbulence,1.f),pct(settings.infernalSmoke,1.f),pct(settings.infernalEmission,1.f),
        settings.infernalSurface!=0,settings.hellfireSteam!=0};
}
static void resetInfernalFX(){infernalPool.reset(r_levelserial);microfirePool.clear();infernalLastTic=-1;infernalEmissionVertices.clear();}
static void checkInfernalLevel(){if(infernalPool.serial!=r_levelserial||(infernalLastTic>=0&&leveltime<infernalLastTic))resetInfernalFX();}
static bool infernalWet(infernal::Vec p){
    const auto *sector=R_PointInSubsector(fixed_t(p.x*FRACUNIT),fixed_t(p.y*FRACUNIT))->sector;
    int s=int(sector-sectors);return (s>=0&&size_t(s)<sectorMist.size()&&sectorMist[s].liquid&&p.z<=units(sector->floorheight)+1.f)
        ||outdoorRainExposureAt(s,p.x,p.y)>.15f;
}
static infernal::Contact traceInfernal(infernal::Vec from,infernal::Vec step){
    using namespace infernal;
    // Refuse invalid/beyond-map fixed-point positions before conversion.
    const auto valid=[](Vec v){return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z)&&std::abs(v.x)<32760.f&&std::abs(v.y)<32760.f&&std::abs(v.z)<32760.f;};
    if(!valid(from)||!valid(from+step))return {false,from,{},false};
    auto hit=[&](Vec point,Vec normal){point=point+normal*.2f;if(!valid(point)||!valid(normal))return Contact{false,from,{},false};return Contact{true,point,normal,infernalWet(point)};};
    if(SV_Active()){
        float point[6];int owner=0;
        if(SV_Trace(from.x,from.y,from.z,step.x,step.y,step.z,point,&owner)<1.f)
            return hit({point[0],point[1],point[2]},{point[3],point[4],point[5]});
        return {false,from+step,{},false};
    }
    auto *sec=R_PointInSubsector(fixed_t(from.x*FRACUNIT),fixed_t(from.y*FRACUNIT))->sector;
    float start=0;int checks=0;
    // Sector-local swept segment, including height changes and invisible blocking lines.
    for(int crossings=0;crossings<12;++crossings){
        float best=1.0001f;line_t *edge=nullptr;
        for(int i=0;i<sec->linecount;++i){
            if(++checks>256)return {false,from,{},false}; // bounded conservative fallback
            line_t *l=sec->lines[i];float ax=units(l->v1->x),ay=units(l->v1->y),ex=units(l->dx),ey=units(l->dy);
            float det=step.x*ey-step.y*ex;if(std::abs(det)<1e-6f)continue;
            float ox=ax-from.x,oy=ay-from.y,t=(ox*ey-oy*ex)/det,u=(ox*step.y-oy*step.x)/det;
            if(t>start+1e-5f&&t<=1.f&&u>=0&&u<=1&&t<best){best=t;edge=l;}
        }
        const float low=units(sec->floorheight)+.1f,high=units(sec->ceilingheight)-.1f;
        if(high<=low)return {false,from,{},false};
        float current=from.z+step.z*start;
        if(current<low||current>high)return {false,from,{},false};
        if(step.z<-.0001f){float t=(low-from.z)/step.z;if(t>=start&&t<=std::min(best,1.f))return hit(from+step*t,{0,0,1});}
        if(step.z>.0001f){float t=(high-from.z)/step.z;if(t>=start&&t<=std::min(best,1.f))return hit(from+step*t,{0,0,-1});}
        if(!edge)return {false,from+step,{},false};
        auto *next=edge->frontsector==sec?edge->backsector:edge->frontsector;
        Vec at=from+step*best;
        if(next&&!(edge->flags&ML_BLOCKING)&&at.z>std::max(low,units(next->floorheight)+.1f)&&at.z<std::min(high,units(next->ceilingheight)-.1f)){
            sec=next;start=best;continue;
        }
        const float len=std::hypot(units(edge->dx),units(edge->dy));if(len<.001f)return {false,from,{},false};
        Vec n={units(edge->dy)/len,-units(edge->dx)/len,0};if(dot(n,step)>0)n=n*-1.f;
        return hit(at,n);
    }return {false,from,{},false};
}
static void tickInfernalFX(){
    checkInfernalLevel();
    if(!infernalActive()){if(!infernalPool.particles.empty()||!infernalPool.emitters.empty()||!microfirePool.items.empty())resetInfernalFX();return;}
    if(infernalLastTic==leveltime)return;infernalLastTic=leveltime;
    const auto c=infernalConfig();
    infernalPool.tick(c,traceInfernal);
    if(settings.infernalStyle==1)microfirePool.clear();
    microfirePool.tick(traceInfernal,[&](const infernal::MicroFire &p,bool arrived,bool contact,bool wet){
        if(arrived&&(!contact||!c.surface))return;
        uint32_t rng=infernal::hash(p.seed+uint32_t(leveltime));
        const bool steam=arrived&&c.steam&&(wet||infernalWet(p.pos));
        auto layer=arrived?(steam?infernal::Layer::Steam:infernal::Layer::Surface):infernal::Layer::Flame;
        const int cap=infernal::quality(c.quality).capacity;
        if(arrived){
            // A confirmed visual arrival gets a short hot core and expanding
            // contact cloud; smoke remains governed by the smoke control.
            if(c.density>0){
                infernalPool.add(infernal::Layer::Ignition,p.pos,{0,0,0},.11f,11.f,rng,cap);
                for(int i=0;i<std::max(1,int(std::ceil(c.density*3.f)));++i){
                    float angle=infernal::random(rng)*2.f*doomPi;
                    infernalPool.add(layer,p.pos,{std::cos(angle)*12.f,std::sin(angle)*12.f,16.f},.38f,8.f,rng,cap);
                }
            }
            if(infernal::random(rng)<c.smoke)infernalPool.add(steam?infernal::Layer::Steam:infernal::Layer::Smoke,p.pos,{0,0,18.f},.65f,8.f,rng,cap);
        }else if(infernal::random(rng)<c.density)
            infernalPool.add(layer,p.pos,{0,0,8.f},.25f,4.f,rng,cap);
    });
}
static void dischargeInfernalFX(mobj_t *source){
    checkInfernalLevel();const float yaw=source->angle*(2.f*doomPi/4294967296.f);
    // Use the last native aim slope, including ordinary autoaim, not the render camera.
    const float slope=std::clamp(units(P_HellfireShotSlope()),-4.f,4.f);
    const float norm=1.f/std::sqrt(1+slope*slope);
    infernal::Vec dir={std::cos(yaw)*norm,std::sin(yaw)*norm,slope*norm};
    infernal::Vec origin={units(source->x),units(source->y),units(P_HellfireShotZ(source))};
    // Move the visible ignition just forward of the camera, but never across a wall.
    auto front=traceInfernal(origin,dir*8.f);auto c=infernalConfig();
    const int style=std::clamp(settings.infernalStyle,0,3);
    if(style==1||style==3)infernalPool.burst(front.point,dir,c);
    if(style>=2){
        hf_visual_trace_t traces[FA_HELLFIRE_PELLETS];
        const int count=P_HellfireVisualTraces(source,traces,FA_HELLFIRE_PELLETS);
        for(int i=0;i<count;++i){const auto &t=traces[i];
            microfirePool.add({units(t.x1),units(t.y1),units(t.z1)},
                {units(t.x2),units(t.y2),units(t.z2)},t.contact!=0,infernal::hash(infernalPool.seed++));
        }
        // A synchronous native trace snapshot is required; never invent hit paths.
        if(style==2&&count==0)infernalPool.burst(front.point,dir,c);
    }
}
static void actorInfernalFX(const mobj_t *actor,bool burning,bool wet){
    checkInfernalLevel();auto c=infernalConfig();uint32_t rng=infernal::hash(infernalPool.seed++);
    const float a=infernal::random(rng)*2.f*doomPi,r=units(actor->radius)*.65f;
    infernal::Vec pos={units(actor->x)+std::cos(a)*r,units(actor->y)+std::sin(a)*r,units(actor->z)+units(actor->height)*(.2f+.6f*infernal::random(rng))};
    const auto l=wet&&c.steam?infernal::Layer::Steam:burning?infernal::Layer::Flame:infernal::Layer::Smoke;
    if(infernal::random(rng)>=(infernal::vapor(l)?c.smoke:std::min(1.f,c.density)))return;
    infernalPool.add(l,pos,{std::cos(a)*5.f,std::sin(a)*5.f,18.f},burning?.55f:.85f,10.f,rng,infernal::quality(c.quality).capacity);
}
static int infernalAtlasImage(){
    constexpr int key=-1-infernal::atlasKey;
    if(!images.count(key)){static const auto data=infernal::atlas();images.emplace(key,upload(infernal::atlasSize,infernal::atlasSize,data.data()));}
    return infernal::atlasKey;
}
static void drawInfernalFX(const Uniforms &camera){
    infernalEmissionVertices.clear();checkInfernalLevel();
    if(!infernalActive()||(infernalPool.particles.empty()&&microfirePool.items.empty()))return;
    const int key=infernalAtlasImage();auto &alpha=effectBatches[key],&add=effectAddBatches[key];
    const auto c=infernalConfig();const float f=std::clamp(renderFraction,0.f,1.f);
    struct Draw{const infernal::Particle *p;infernal::Vec pos;float depth;};std::vector<Draw> sorted;sorted.reserve(infernalPool.particles.size());
    infernal::Vec eye{camera.eye[0],camera.eye[1],camera.eye[2]},right{camera.right[0],camera.right[1],camera.right[2]},up{camera.up[0],camera.up[1],camera.up[2]},forward{camera.forward[0],camera.forward[1],camera.forward[2]};
    for(const auto &p:infernalPool.particles){auto pos=p.previous+(p.pos-p.previous)*f;float d=infernal::dot(pos-eye,forward);if(d>2&&d<1000)sorted.push_back({&p,pos,d});}
    std::stable_sort(sorted.begin(),sorted.end(),[](const Draw &a,const Draw &b){return a.depth>b.depth;});
    // MANF coverage silhouettes retain the Mancubus shape, with a hot procedural
    // core and separate optical contribution. Missing artwork uses the atlas only.
    if(settings.infernalStyle>=2)for(const auto &p:microfirePool.items){
        auto pos=p.previous+(p.pos-p.previous)*f;float depth=infernal::dot(pos-eye,forward);
        if(depth<=2||depth>=1000)continue;
        float fade=p.arrived?infernal::unit((p.life-p.age+infernal::dt*(1-f))/(2*infernal::dt)):1.f;
        float half=std::min((p.arrived?5.f:3.8f),depth*.45f);
        auto emit=[&](std::vector<Vertex> &out,float w,float h,float u,float t,float U,float V,float opacity,std::array<float,3> tint,unsigned mode){
            auto vertex=[&](float a,float b,float x,float y){auto at=pos+right*a+up*b;Vertex v={at.x,at.y,at.z,x,y,opacity,mode};v.red=tint[0];v.green=tint[1];v.blue=tint[2];v.sunU=v.sunV=0;return v;};
            quad(out,vertex(-w,h,u,t),vertex(w,h,U,t),vertex(w,-h,U,V),vertex(-w,-h,u,V));
        };
        int frame=(int(p.age/(4*infernal::dt))+int(p.seed&1u))&1;
        int lump=W_CheckNumForName((char*)(frame?"MANFB0":"MANFA0"));
        if(lump>=0){auto &im=lumpImage(lump,false);if(im.width>0&&im.height>0){
            float h=half*std::clamp(float(im.height)/im.width,.6f,1.8f);
            emit(effectAddBatches[lump],half,h,0,0,float(im.width),float(im.height),fade*.8f,{1.f,.34f,.06f},0);
        }}
        int tile=infernal::frameIndex(false,int(p.age/infernal::dt)+int(p.seed%8));
        float u=tile%4*infernal::tileSize+2.f,t=tile/4*infernal::tileSize+2.f;
        emit(add,half*1.3f,half*1.3f,u,t,u+124,t+124,fade*.76f,{1.f,.72f,.29f},MODE_INFERNAL_FX);
        emit(add,half*.56f,half*.56f,u,t,u+124,t+124,fade*.9f,{1.f,.95f,.77f},MODE_INFERNAL_FX);
        if(c.emission>0)emit(infernalEmissionVertices,half,half,u,t,u+124,t+124,fade*.8f*c.emission,{1.f,.71f,.26f},MODE_INFERNAL_FX);
    }
    for(auto &d:sorted){const auto &p=*d.p;auto v=infernal::sample(p,std::max(0.f,p.age-infernal::dt*(1-f)));
        if(v.alpha<.005f)continue;
        // Limit near-camera projected coverage to prevent heavy overdraw and full-screen blobs.
        float h=std::min(v.size*.5f,d.depth*.62f),w=h;
        float roll=v.rotation;
        if(p.layer==infernal::Layer::Core||p.layer==infernal::Layer::Ember){
            const float vx=infernal::dot(p.velocity,right),vy=infernal::dot(p.velocity,up);
            if(std::hypot(vx,vy)>.1f)roll=std::atan2(vy,vx);
            w=std::min(h*(p.layer==infernal::Layer::Core?3.5f:2.4f),d.depth*.65f);
        }
        const bool smoke=infernal::vapor(p.layer);int frame=infernal::frameIndex(smoke,int(v.frame)),next=infernal::frameIndex(smoke,int(v.frame)+1);
        const float blend=v.frame-std::floor(v.frame),cs=std::cos(roll),sn=std::sin(roll);
        auto emit=[&](std::vector<Vertex>&out,float opacity,float scale){
            if(opacity<.005f)return;
            auto vertex=[&](float a,float b,float u,float t){auto pos=d.pos+right*(cs*a-sn*b)+up*(sn*a+cs*b);
                Vertex x={pos.x,pos.y,pos.z,u,t,opacity,MODE_INFERNAL_FX};x.red=v.color[0]*scale;x.green=v.color[1]*scale;x.blue=v.color[2]*scale;
                x.sunU=float(next%4-frame%4)*infernal::tileSize;x.sunV=float(next/4-frame/4)*infernal::tileSize;x.statics=uint32_t(std::lround(blend*65535.f));return x;};
            const float u=frame%4*infernal::tileSize+2.f,t=frame/4*infernal::tileSize+2.f,U=u+124.f,V=t+124.f;
            quad(out,vertex(-w,h,u,t),vertex(w,h,U,t),vertex(w,-h,U,V),vertex(-w,-h,u,V));
        };
        if(v.additive)emit(add,v.alpha,1.f);else {emit(alpha,v.alpha,1.f);if(!smoke)emit(add,v.emission*.35f,1.f);}
        if(!smoke&&c.emission>0)emit(infernalEmissionVertices,v.emission*c.emission,1.f);
    }
}
// Choose spatially separated hot particle centres, not one light per sprite.
static std::vector<const infernal::Particle*> infernalHotCenters(const Uniforms &camera,int limit){
    std::vector<const infernal::Particle*> hot;
    if(limit<=0||!infernalActive()||infernalPool.serial!=r_levelserial)return hot;
    struct Candidate{const infernal::Particle *p;float score;};std::vector<Candidate> candidates;
    const infernal::Vec eye{camera.eye[0],camera.eye[1],camera.eye[2]};
    for(const auto &p:infernalPool.particles){
        if(p.layer!=infernal::Layer::Flame&&p.layer!=infernal::Layer::Surface)continue;
        auto d=p.pos-eye;float distance2=infernal::dot(d,d);if(distance2>480.f*480.f||distance2<16.f)continue;
        const auto v=infernal::sample(p,p.age);if(v.emission<.12f)continue;
        candidates.push_back({&p,v.emission/(1.f+distance2/4096.f)});
    }
    std::stable_sort(candidates.begin(),candidates.end(),[](const auto &a,const auto &b){return a.score>b.score;});
    for(auto &candidate:candidates){bool overlap=false;for(auto p:hot){auto d=p->pos-candidate.p->pos;if(infernal::dot(d,d)<32.f*32.f){overlap=true;break;}}
        if(!overlap){hot.push_back(candidate.p);if(int(hot.size())==limit)break;}}
    return hot;
}
void collectInfernalFXLights(const Uniforms &camera){
    if(!settings.emissive)return;
    const int count=std::clamp(settings.infernalQuality,0,2)+1;
    int used=0;
    // Give the leading micro-fireballs priority within the existing light budget.
    if(infernalActive()&&infernalPool.serial==r_levelserial&&settings.infernalStyle>=2){
        const infernal::Vec eye{camera.eye[0],camera.eye[1],camera.eye[2]};
        std::array<infernal::Vec,3> selected{};
        for(const auto &p:microfirePool.items){
            auto delta=p.pos-eye;float d2=infernal::dot(delta,delta);
            if(p.arrived||d2<16.f||d2>480.f*480.f)continue;
            bool overlap=false;for(int i=0;i<used;++i){auto d=p.pos-selected[i];overlap|=infernal::dot(d,d)<32.f*32.f;}
            if(overlap)continue;
            float gain=.45f*infernalConfig().emission;if(gain<=.01f)break;
            appendLight(p.pos.x,p.pos.y,p.pos.z,80.f,gain,{1.f,.58f,.16f},nullptr,.65f,true);
            selected[used++]=p.pos;if(used==count)break;
        }
    }
    for(auto p:infernalHotCenters(camera,count-used)){auto v=infernal::sample(*p,p->age);
        const float gain=.6f*v.emission*infernalConfig().emission;
        if(gain>.01f)appendLight(p->pos.x,p->pos.y,p->pos.z,96.f,gain,v.color,nullptr,.65f,true);
    }
}
void buildInfernalFXHeat(const Uniforms &camera){
    if(!settings.infernalHeat||settings.infernalQuality==0||!infernalActive())return;
    const infernal::Vec right{camera.right[0],camera.right[1],camera.right[2]},up{camera.up[0],camera.up[1],camera.up[2]};
    for(auto p:infernalHotCenters(camera,4)){auto v=infernal::sample(*p,p->age);float radius=std::clamp(v.size*.8f,5.f,16.f);
        auto vertex=[](infernal::Vec a,float heat){return Vertex{a.x,a.y,a.z,0,0,heat,0};};
        auto center=vertex(p->pos,v.emission*.65f);
        for(int n=0;n<8;++n){float a=n*doomPi*.25f,b=(n+1)*doomPi*.25f;
            auto rim=[&](float t){return vertex(p->pos+right*(std::cos(t)*radius)+up*(std::sin(t)*radius),0.f);};
            heatVertices.insert(heatVertices.end(),{center,rim(a),rim(b)});
        }
    }
}
