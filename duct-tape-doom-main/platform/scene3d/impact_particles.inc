// Detailed, world-space impact particles. Physics runs once per game tic;
// drawing interpolates it without consuming the gameplay random stream.
struct ImpactParticle {
    float x,y,z,ox,oy,oz,vx,vy,vz,age,life,size,spin;
    int sector,kind; // 0 streak, 1 fragment, 2 dust, 3 flame, 4 rocket voxel chunk, 5/6 legacy elemental, 7/8/9 thermal
    std::array<float,3> color;
};
static std::vector<ImpactParticle> impactParticles;
constexpr int thermalFlameParticle=7,thermalEmberParticle=8,thermalSmokeParticle=9,abyssalFlameParticle=10,ghoulFlameParticle=11,ghoulAuraParticle=12,bloodyDropParticle=13,bloodyBurnParticle=14,hellSmolderParticle=15,rewardParticle=16,hellfireFlameParticle=17,hellfireSteamParticle=18;
constexpr int thermalParticleLimit=128; // Bound the extra mask geometry within the shared 512-particle limit.

struct GunPuff {float x,y,z;int tic;};
static std::vector<GunPuff> gunPuffs;
static unsigned impactSerial;
static void resetImpactLevel() {
    if(impactSerial!=r_levelserial){impactParticles.clear();gunPuffs.clear();impactSerial=r_levelserial;}
}
bool customGunPuff(const mobj_t *puff) {
    if(!settings.gunImpacts||puff->type!=MT_PUFF)return false;
    resetImpactLevel();
    for(const auto &p:gunPuffs){float dx=units(puff->x)-p.x,dy=units(puff->y)-p.y,dz=units(puff->z)-p.z;
        if(leveltime-p.tic<=TICRATE&&dx*dx+dy*dy<256&&std::abs(dz)<40)return true;}
    return false;
}
static void markGunImpact(float x,float y,float z){
    resetImpactLevel();if(gunPuffs.size()>=128)gunPuffs.erase(gunPuffs.begin());
    gunPuffs.push_back({x,y,z,leveltime});
}
static void impactParticle(float x,float y,float z,float vx,float vy,float vz,float life,float size,int kind,std::array<float,3> color) {
    resetImpactLevel();
    if(impactParticles.size()>=512)impactParticles.erase(impactParticles.begin());
    int sector=int(R_PointInSubsector((fixed_t)(x*FRACUNIT),(fixed_t)(y*FRACUNIT))->sector-sectors);
    impactParticles.push_back({x,y,z,x,y,z,vx,vy,vz,0,life,size,randomRange(0,6.28f),sector,kind,color});
}
// Cross open portals, but reflect at solid wall sections. Scan only the
// current sector's boundary, never every line of a large map per particle.
#include "infernal_fx.inc"
void hellfireDischarge(mobj_t *source){
    if(!source||!source->player||!p_hellfire_visuals)return;
    resetImpactLevel();
    if(infernalActive()){dischargeInfernalFX(source);return;}
    const float x=units(source->x),y=units(source->y),z=units(source->player->viewz)-9.f;
    const float yaw=source->angle*(2.f*doomPi/4294967296.f);
    for(int n=0;n<12&&impactParticles.size()<512;++n){
        const float a=yaw+randomRange(-.30f,.30f),speed=randomRange(100.f,180.f);
        impactParticle(x,y,z,std::cos(a)*speed,std::sin(a)*speed,randomRange(-8.f,18.f),.22f+randomRange(0.f,.18f),randomRange(8.f,15.f),hellfireFlameParticle,{1.f,.28f,.06f});
    }
}
static void moveImpactParticle(ImpactParticle &p,float dt) {
    if((p.kind==4||p.kind==hellfireFlameParticle||p.kind==hellfireSteamParticle)&&SV_Active()){
        float dx=p.vx*dt,dy=p.vy*dt,dz=p.vz*dt,len=std::sqrt(dx*dx+dy*dy+dz*dz),hit[6];int owner;
        if(len>.001f){float extra=p.size*.55f/len;
            float fraction=SV_Trace(p.x,p.y,p.z,dx*(1+extra),dy*(1+extra),dz*(1+extra),hit,&owner);
            if(fraction<1){
                p.x=hit[0]+hit[3]*(p.size*.55f+.1f);p.y=hit[1]+hit[4]*(p.size*.55f+.1f);p.z=hit[2]+hit[5]*(p.size*.55f+.1f);
                float dot=p.vx*hit[3]+p.vy*hit[4]+p.vz*hit[5];
                if(dot<0){p.vx-=1.3f*dot*hit[3];p.vy-=1.3f*dot*hit[4];p.vz-=1.3f*dot*hit[5];}
                p.vx*=.7f;p.vy*=.7f;p.vz*=.7f;
            }else {p.x+=dx;p.y+=dy;p.z+=dz;}
        }
        p.sector=int(R_PointInSubsector(fixed_t(p.x*FRACUNIT),fixed_t(p.y*FRACUNIT))->sector-sectors);return;
    }
    float tx=p.x+p.vx*dt,ty=p.y+p.vy*dt,tz=p.z+p.vz*dt;
    float start=0;
    for(int crossing=0;crossing<12;++crossing) {
        sector_t &sec=sectors[p.sector];float best=2;line_t *edge=nullptr;
        float dx=tx-p.x,dy=ty-p.y;
        for(int n=0;n<sec.linecount;++n) {
            line_t *l=sec.lines[n];float ax=units(l->v1->x),ay=units(l->v1->y);
            float ex=units(l->dx),ey=units(l->dy),det=dx*ey-dy*ex;
            if(std::abs(det)<1e-6f)continue;
            float ox=ax-p.x,oy=ay-p.y,t=(ox*ey-oy*ex)/det,u=(ox*dy-oy*dx)/det;
            if(t>start+1e-5f&&t<=1&&u>=0&&u<=1&&t<best){best=t;edge=l;}
        }
        if(!edge){p.x=tx;p.y=ty;p.z=tz;break;}
        sector_t *next=edge->frontsector==&sec?edge->backsector:edge->frontsector;
        float at=p.z+(tz-p.z)*best;
        if(next&&at>std::max(units(sec.floorheight),units(next->floorheight))+.3f&&
           at<std::min(units(sec.ceilingheight),units(next->ceilingheight))-.3f) {
            p.sector=int(next-sectors);start=best;continue;
        }
        float len=std::hypot(units(edge->dx),units(edge->dy));
        float nx=units(edge->dy)/len,ny=-units(edge->dx)/len;
        float dot=p.vx*nx+p.vy*ny;if(dot>0){nx=-nx;ny=-ny;dot=-dot;}
        p.x+=dx*best+nx*.35f;p.y+=dy*best+ny*.35f;p.z=at;
        float bounce=p.kind<2?.45f:.1f;
        p.vx=(p.vx-(1+bounce)*dot*nx)*.8f;p.vy=(p.vy-(1+bounce)*dot*ny)*.8f;
        break;
    }
    const sector_t &sec=sectors[p.sector];float low=units(sec.floorheight)+.3f,high=units(sec.ceilingheight)-.3f;
    if(high<low){p.age=p.life;return;}
    if(p.z<low){p.z=low;p.vz=std::abs(p.vz)*.25f;p.vx*=.7f;p.vy*=.7f;}
    if(p.z>high){p.z=high;p.vz=-std::abs(p.vz)*.25f;}
}
void tickImpactParticles() {
    resetImpactLevel();
    tickInfernalFX();
    constexpr float dt=1.f/TICRATE;
    for(auto &p:impactParticles) {
        p.ox=p.x;p.oy=p.y;p.oz=p.z;p.age+=dt;
        p.vz+=(p.kind==4?-420.f:p.kind==0||p.kind==bloodyDropParticle?-245.f:0.f)*dt;
        float drag=1.f;p.vx*=drag;p.vy*=drag;
        moveImpactParticle(p,dt);
    }
    const bool thermalVisible=p_fluid_plasma_pixels&&p_wp_elemental&&P_FluidPlasmaEnabled();
    impactParticles.erase(std::remove_if(impactParticles.begin(),impactParticles.end(),[thermalVisible](const auto &p){return p.age>=p.life||((p.kind==hellfireFlameParticle||p.kind==hellfireSteamParticle)&&(!p_hellfire_visuals||!P_HellfireEnabled()||infernalActive()))||(p.kind==4&&!settings.rocketChunks)||(p.kind>=thermalFlameParticle&&p.kind<=thermalSmokeParticle&&!thermalVisible)||(p.kind>=abyssalFlameParticle&&p.kind<rewardParticle&&!settings.abyssalVisuals)||(p.kind==rewardParticle&&!settings.dropItemsParticles)||(p.kind==ghoulFlameParticle&&!settings.ghoulLighting)||(p.kind==ghoulAuraParticle&&!settings.ghoulAura)||(p.kind==bloodyDropParticle&&!settings.bloodySoulLiquid)||(p.kind==bloodyBurnParticle&&!settings.bloodySoulLighting)||(p.kind==hellSmolderParticle&&!settings.hellRevenantLighting);}),impactParticles.end());

    if(settings.dropItemsParticles&&leveltime%4==0){
        int budget=6;
        P_DropItemsVisit(+[](const mobj_t *item,int rarity,int age,void *data){
            int &left=*static_cast<int*>(data);if(left<=0||age>=TICRATE||impactParticles.size()>=512)return;
            const auto *viewer=players[displayplayer].mo;if(!viewer||std::hypot(units(item->x)-units(viewer->x),units(item->y)-units(viewer->y))>640.f)return;
            const float a=randomRange(0.f,2.f*doomPi),r=randomRange(4.f,12.f);
            const auto color=doom_dropitems::color(rarity,age&4);
            impactParticle(units(item->x)+std::cos(a)*r,units(item->y)+std::sin(a)*r,units(item->z)+3.f,
                std::cos(a)*4.f,std::sin(a)*4.f,randomRange(15.f,24.f),.45f,1.8f,rewardParticle,color);--left;
        },&budget);
    }
    if(settings.abyssalVisuals&&P_AbyssalHasVisuals()&&leveltime%3==0) {
        struct AbyssalParticleBudget {int count,emitted;};
        AbyssalParticleBudget budget{int(std::count_if(impactParticles.begin(),impactParticles.end(),[](const auto &p){return p.kind>=abyssalFlameParticle&&p.kind<rewardParticle;})),0};
        P_AbyssalVisitVisuals(+[](const mobj_t *actor,int kind,int ticks,void *opaque){
            auto &b=*static_cast<AbyssalParticleBudget*>(opaque);
            if(kind==AB_VIS_EMERGENCE||actor->player||!actor->subsector||b.count>=64||b.emitted>=12||impactParticles.size()>=512)return;
            auto *viewer=players[displayplayer].mo;if(!viewer||std::hypot(units(actor->x)-units(viewer->x),units(actor->y)-units(viewer->y))>900.f)return;
            if(kind>=AB_VIS_HELL){
                if(!settings.hellRevenantLighting||kind==AB_VIS_MARINE||kind==AB_VIS_MARINE_SHOT)return;
                const int count=kind==AB_VIS_HELL?3:kind==AB_VIS_FURY?1:2;
                for(int j=0;j<count&&b.count<64&&b.emitted<12&&impactParticles.size()<512;++j){
                    const float angle=randomRange(0.f,2.f*doomPi),radius=units(actor->radius)*.85f;
                    impactParticle(units(actor->x)+std::cos(angle)*radius,units(actor->y)+std::sin(angle)*radius,
                        units(actor->z)+units(actor->height)*randomRange(.15f,.90f),std::cos(angle)*5.f,std::sin(angle)*5.f,
                        randomRange(10.f,27.f),.65f,kind==AB_VIS_HELL?10.f:6.f,hellSmolderParticle,{.70f,.06f,.36f});++b.count;++b.emitted;
                }return;
            }
            if(kind>=AB_VIS_BLOODY){
                const bool burning=kind==AB_VIS_CORRUPTED||kind==AB_VIS_BLOODY_WAKE;
                if(burning?!settings.bloodySoulLighting:!settings.bloodySoulLiquid)return;
                for(int j=0;j<2&&b.count<64&&b.emitted<12&&impactParticles.size()<512;++j){
                    const float angle=randomRange(0.f,2.f*doomPi),radius=units(actor->radius)*.7f;
                    impactParticle(units(actor->x)+std::cos(angle)*radius,units(actor->y)+std::sin(angle)*radius,
                        units(actor->z)+units(actor->height)*randomRange(.12f,.72f),std::cos(angle)*7.f,std::sin(angle)*7.f,
                        burning?randomRange(8.f,22.f):randomRange(-18.f,-5.f),.42f,burning?7.f:2.f,
                        burning?bloodyBurnParticle:bloodyDropParticle,{.60f,.035f,.07f});++b.count;++b.emitted;
                }return;
            }
            const bool crimson=kind==AB_VIS_GHOUL||kind==AB_VIS_GHOUL_WAKE||kind==AB_VIS_RITUAL||kind==AB_VIS_CRIMSON_FIRE;
            const bool ghoul=crimson||kind==AB_VIS_PORTAL;
            if(ghoul&&!settings.ghoulLighting&&!(kind==AB_VIS_GHOUL&&settings.ghoulAura))return;
            const int count=kind==AB_VIS_DEFLECT?3:kind==AB_VIS_SOUL?2:kind==AB_VIS_GHOUL?3:ghoul?2:1;
            for(int j=0;j<count&&b.count<64&&b.emitted<12&&impactParticles.size()<512;++j){
                const bool smoke=kind==AB_VIS_GHOUL&&settings.ghoulAura&&(j==0||!settings.ghoulLighting);
                if(ghoul&&!settings.ghoulLighting&&!smoke)continue;
                const float angle=randomRange(0.f,2.f*doomPi),radius=units(actor->radius)*.75f;
                const float x=units(actor->x)+std::cos(angle)*radius,y=units(actor->y)+std::sin(angle)*radius;
                const float z=units(actor->z)+units(actor->height)*randomRange(.12f,.75f);
                impactParticle(x,y,z,std::cos(angle)*3.f,std::sin(angle)*3.f,randomRange(10.f,24.f),smoke?.70f:.38f,
                    smoke?18.f:kind==AB_VIS_DEFLECT?5.f:ghoul?9.f:7.f,smoke?ghoulAuraParticle:crimson?ghoulFlameParticle:abyssalFlameParticle,{.67f,.25f,1.f});
                ++b.count;++b.emitted;
            }
        },&budget);
    }
}

#include "uzi_impact_assets.inc"
// The source Uzi emits one animated voxel dust cloud, one flash/puff,
// and four animated sparks. All positions/timing remain render-only.
static void uziImpact(float x,float y,float z,float ax,float ay,float az) {
    markGunImpact(x,y,z);
    impactParticle(x,y,z,0,0,35,16.f/TICRATE,1,3,{1,1,1});
    impactParticle(x,y,z,ax*21,ay*21,15.75f,17.f/TICRATE,.65f,2,{1,1,1});
    for(int i=0;i<4;++i){float a=randomRange(0,2*doomPi),v=randomRange(1,i==0?3.f:2.f)*35;
        bool shortLife=randomRange(0,1)<.5f;
        impactParticle(x,y,z,std::cos(a)*v+ax*35,std::sin(a)*v+ay*35,randomRange(-1,3)*35,
                       (shortLife?3.f:6.f)*2/TICRATE,i==0?.6f:.4f,0,{shortLife?1.f:0.f,1,1});
    }
}
static void drawImpactParticles(const Uniforms &camera) {
    resetImpactLevel();
    auto *pal=(const byte*)W_CacheLumpName("PLAYPAL",PU_CACHE);
    std::vector<const ImpactParticle*> ordered;
    for(const auto &p:impactParticles)ordered.push_back(&p);
    auto depth=[&](const auto *p){return (p->x-camera.eye[0])*camera.forward[0]+(p->y-camera.eye[1])*camera.forward[1]+(p->z-camera.eye[2])*camera.forward[2];};
    std::sort(ordered.begin(),ordered.end(),[&](const auto *a,const auto *b){return depth(a)>depth(b);});
    for(const auto *ptr:ordered){const auto &p=*ptr;
        float t=std::max(0.f,p.age-(1-renderFraction)/TICRATE);
        float x=p.ox+(p.x-p.ox)*renderFraction,y=p.oy+(p.y-p.oy)*renderFraction,z=p.oz+(p.z-p.oz)*renderFraction;
        if(depth(ptr)<2)continue;
        if(p.kind==4){
            float a=p.spin+t*3,b=p.spin*.7f+t*2,ca=std::cos(a),sa=std::sin(a),cb=std::cos(b),sb=std::sin(b);
            auto rotate=[&](float u,float v,float w){float y=cb*v-sb*w,z=sb*v+cb*w;return std::array<float,3>{ca*u-sa*y,sa*u+ca*y,z};};
            float light=lighting(&sectors[p.sector]),fade=std::clamp((p.life-t)*3,0.f,1.f);
            // A connected, chipped 3x3x3 cluster rather than a featureless cube.
            // Seed is fixed for the particle's lifetime; only exposed faces are drawn.
            unsigned seed=unsigned(p.spin*100000.f)+1;
            auto occupied=[&](int u,int v,int w){
                if(u<0||v<0||w<0||u>2||v>2||w>2)return false;
                int d=std::abs(u-1)+std::abs(v-1)+std::abs(w-1);
                if(d<=1)return true;
                unsigned h=(unsigned(u+3*v+9*w)+seed)*2654435761u;h^=h>>13;
                return d==2&&(h%4!=0);
            };
            const int faces[6][4]={{0,2,3,1},{4,5,7,6},{0,1,5,4},{2,6,7,3},{0,4,6,2},{1,3,7,5}};
            const int adjacent[6][3]={{0,0,-1},{0,0,1},{0,-1,0},{0,1,0},{-1,0,0},{1,0,0}};
            for(int w=0;w<3;++w)for(int v=0;v<3;++v)for(int u=0;u<3;++u){
                if(!occupied(u,v,w))continue;
                std::array<float,3> corners[8];
                for(int j=0;j<8;++j)corners[j]=rotate((u+((j&1)?1.f:0.f)-1.5f)/3,(v+((j&2)?1.f:0.f)-1.5f)/3,(w+((j&4)?1.f:0.f)-1.5f)/3);
                unsigned cell=(unsigned(u+3*v+9*w)+seed)*2246822519u;
                float grain=.82f+float((cell>>16)%19)*.01f;
                for(int f=0;f<6;++f){const auto &face=faces[f];const auto &n=adjacent[f];
                    if(occupied(u+n[0],v+n[1],w+n[2]))continue;
                    auto normal=rotate(float(n[0]),float(n[1]),float(n[2]));
                    auto center=rotate((u-1)/3.f,(v-1)/3.f,(w-1)/3.f);
                    if(normal[0]*(camera.eye[0]-x-center[0]*p.size)+normal[1]*(camera.eye[1]-y-center[1]*p.size)+normal[2]*(camera.eye[2]-z-center[2]*p.size)<0)continue;
                    float shade=light*grain*(.6f+.4f*std::max(0.f,normal[2]));
                    auto vertex=[&](int j){auto c=corners[j];Vertex out={x+c[0]*p.size,y+c[1]*p.size,z+c[2]*p.size,0,0,fade,0};out.red=p.color[0]*shade;out.green=p.color[1]*shade;out.blue=p.color[2]*shade;return out;};
                    quad(particleVertices,vertex(face[0]),vertex(face[1]),vertex(face[2]),vertex(face[3]));
                }
            }
        }else if(p.kind==rewardParticle){
            if(!settings.dropItemsParticles)continue;
            const float fade=std::clamp(1.f-t/p.life,0.f,1.f),size=p.size;
            auto v=[&](float u,float h){Vertex o={x+camera.right[0]*u*size,y+camera.right[1]*u*size,z+h*size,0,0,fade,0};o.red=p.color[0];o.green=p.color[1];o.blue=p.color[2];return o;};
            quad(particleVertices,v(-.5f,0),v(.5f,0),v(.5f,1),v(-.5f,1));
        }else if(p.kind>=thermalFlameParticle){
            // Upright, camera-facing pixel masks; no texture filtering or new assets.
            const bool hellfire=p.kind==hellfireFlameParticle||p.kind==hellfireSteamParticle;
            const bool abyssal=p.kind>=abyssalFlameParticle&&p.kind<rewardParticle;
            const bool crimson=p.kind==ghoulFlameParticle||p.kind==bloodyBurnParticle,shroud=p.kind==ghoulAuraParticle;
            if(hellfire?(!p_hellfire_visuals||!P_HellfireEnabled()||infernalActive()):abyssal?(!settings.abyssalVisuals||(p.kind==ghoulFlameParticle&&!settings.ghoulLighting)||(shroud&&!settings.ghoulAura)||(p.kind==bloodyDropParticle&&!settings.bloodySoulLiquid)||(p.kind==bloodyBurnParticle&&!settings.bloodySoulLighting)||(p.kind==hellSmolderParticle&&!settings.hellRevenantLighting)):(!p_fluid_plasma_pixels||!p_wp_elemental))continue;
            const float life=std::clamp(t/p.life,0.f,1.f);
            const float fade=doom_pixel_fx::smooth((1.f-life)/.32f);
            const float size=p.size*((p.kind==thermalSmokeParticle||p.kind==hellfireSteamParticle||shroud)?(.75f+.55f*life):(.85f+.15f*doom_pixel_fx::smooth(life/.25f)));
            const auto run=[&](float left,float right,float bottom,float top,const std::array<float,3> &color,float alpha){
                auto v=[&](float u,float h){Vertex o={x+camera.right[0]*u*size,y+camera.right[1]*u*size,z+h*size,0,0,alpha,0};
                    o.red=color[0];o.green=color[1];o.blue=color[2];return o;};
                quad(particleVertices,v(left,bottom),v(right,bottom),v(right,top),v(left,top));
            };
            if(p.kind==bloodyDropParticle){
                run(-.28f,.28f,0.f,1.f,{.28f,.006f,.025f},fade);
                run(-.18f,.03f,.3f,.86f,{.76f,.055f,.075f},fade);
            }else if(p.kind==thermalFlameParticle||p.kind==hellfireFlameParticle||(abyssal&&!shroud)){
                static constexpr std::array<float,3> colors[]={{0,0,0},{.67f,.12f,.025f},{1.f,.29f,.035f},{1.f,.65f,.09f},{1.f,.94f,.50f}};
                static constexpr std::array<float,3> violet[]={{0,0,0},{.18f,.025f,.32f},{.38f,.07f,.68f},{.66f,.20f,.98f},{.88f,.63f,1.f}};
                static constexpr std::array<float,3> smolderColors[]={{0,0,0},{.13f,.018f,.18f},{.37f,.035f,.28f},{.70f,.09f,.35f},{.91f,.26f,.48f}};
                static constexpr std::array<float,3> crimsonColors[]={{0,0,0},{.20f,.008f,.032f},{.42f,.018f,.065f},{.76f,.045f,.11f},{1.f,.31f,.18f}};
                const unsigned phase=unsigned(p.spin*10000.f);
                const unsigned frame=(unsigned(t*12.f)+phase)%6u;
                doom_pixel_fx::thermalFlameRuns(frame,(phase&1u)!=0,[&](int a,int b,int row,unsigned color){
                    constexpr float h=1.f/doom_pixel_fx::thermalFlameHeight;
                    run((a-4.5f)*h,(b-4.5f)*h,1.f-(row+1)*h,1.f-row*h,p.kind==hellSmolderParticle?smolderColors[color]:crimson?crimsonColors[color]:abyssal?violet[color]:colors[color],.94f*fade);
                });
            }else if(p.kind==thermalEmberParticle){
                run(-.5f,.5f,0.f,1.f,p.color,fade);
            }else{
                // Two irregular smoke silhouettes, never the legacy trapezoid.
                static constexpr const char *masks[2][5]={{"01100","11210","12221","01221","00110"},{"00110","01211","12221","11210","01100"}};
                const auto &mask=masks[(unsigned(t*8.f)+unsigned(p.spin*10000.f))&1u];
                for(int row=0;row<5;++row)for(int a=0;a<5;){
                    const char c=mask[row][a];int b=a+1;while(b<5&&mask[row][b]==c)++b;
                    if(c!='0')run((a-2.5f)/5.f,(b-2.5f)/5.f,(4-row)/5.f,(5-row)/5.f,
                        shroud?(c=='1'?std::array<float,3>{.008f,.005f,.012f}:std::array<float,3>{.025f,.014f,.023f}):p.kind==hellfireSteamParticle?(c=='1'?std::array<float,3>{.42f,.45f,.46f}:std::array<float,3>{.65f,.68f,.69f}):(c=='1'?std::array<float,3>{.11f,.09f,.085f}:std::array<float,3>{.24f,.19f,.16f}), (shroud?.48f:.34f)*fade);
                    a=b;
                }
            }
        }else if(p.kind>=5){
            float fade=std::clamp(1-t/p.life,0.f,1.f),size=p.size*(p.kind==6?1+t:fade);
            auto v=[&](float u,float h){Vertex o={x+camera.right[0]*u*size,y+camera.right[1]*u*size,z+h*size,0,0,fade,0};
                o.red=p.color[0];o.green=p.color[1];o.blue=p.color[2];return o;};
            quad(particleVertices,v(-.5f,0),v(.5f,0),v(.25f,1),v(-.25f,1));
        }else if(p.kind==2){
            int tic=int(t*TICRATE),frame=tic<2?0:tic<5?1:tic<9?2:tic<13?3:4;
            float cs=std::cos(p.spin),sn=std::sin(p.spin),light=std::max(.25f,lighting(&sectors[p.sector]));
            for(int i=0;i<uziDustCounts[frame];++i){const auto &f=uziDustFrames[frame][i];
                auto v=[&](float a,float b,float c){a+=f.x;b+=f.y;c+=f.z;Vertex out={x+(cs*a-sn*b)*p.size,y+(sn*a+cs*b)*p.size,z+c*p.size,0,0,1,0};
                    float shade=light*(f.axis<2?.8f:f.axis<4?.65f:1.f);out.red=f.r/255.f*shade;out.green=f.g/255.f*shade;out.blue=f.b/255.f*shade;return out;};
                if(f.axis<2){float a=f.axis==0?1.f:0.f;quad(particleVertices,v(a,0,0),v(a,1,0),v(a,1,-1),v(a,0,-1));}
                else if(f.axis<4){float b=f.axis==2?1.f:0.f;quad(particleVertices,v(0,b,0),v(1,b,0),v(1,b,-1),v(0,b,-1));}
                else {float c=f.axis==4?-1.f:0.f;quad(particleVertices,v(0,0,c),v(1,0,c),v(1,1,c),v(0,1,c));}
            }
        }else{
            int frame=p.kind==3?std::min(15,int(t*TICRATE)):std::min(4,(p.color[0]>0?2+int(t*TICRATE/2):std::max(0,int(t*TICRATE/2)-1)));
            const auto *rects=p.kind==3?uziFFrames[frame]:uziSFrames[frame];
            int count=p.kind==3?uziFCounts[frame]:uziSCounts[frame];
            for(int i=0;i<count;++i){const auto &r=rects[i];
                auto v=[&](float u,float h){Vertex out={x+camera.right[0]*u*p.size+camera.up[0]*h*p.size,y+camera.right[1]*u*p.size+camera.up[1]*h*p.size,z+camera.right[2]*u*p.size+camera.up[2]*h*p.size,0,0,(p.kind==3?.7f:1.f)*r.a/255.f,0};
                    out.red=(p.kind==3?pal[r.r*3]:r.r)/255.f;out.green=(p.kind==3?pal[r.r*3+1]:r.g)/255.f;out.blue=(p.kind==3?pal[r.r*3+2]:r.b)/255.f;return out;};
                quad(particleVertices,v(r.x,r.y),v(r.x+r.w,r.y),v(r.x+r.w,r.y-1),v(r.x,r.y-1));
            }
        }
    }
}
// Cosmetic elemental effects reuse the shared 512-particle and flash budgets.
void combatElemental(mobj_t *actor,int kind) {
    if(!actor||!actor->subsector)return;
    if(kind==17){
        if(!p_hellfire_visuals||!P_HellfireRemaining(actor)||leveltime%3||actor->player)return;
        static int hfTic=-1,hfBudget=0; if(hfTic!=leveltime){hfTic=leveltime;hfBudget=0;}
        auto *viewer=players[displayplayer].mo;if(!viewer||std::hypot(units(actor->x)-units(viewer->x),units(actor->y)-units(viewer->y))>1000.f)return;
        const float x=units(actor->x),y=units(actor->y),z=units(actor->z),r=units(actor->radius),h=units(actor->height);
        const int sec=int(actor->subsector->sector-sectors);
        const bool steam=settings.hellfireSteam&&outdoorRainExposureAt(sec,x,y)>.15f;
        if(infernalActive()){
            if(hfBudget<24){actorInfernalFX(actor,P_HellfireBurning(actor),steam);++hfBudget;}
            return;
        }
        for(int n=0;n<2&&hfBudget<24&&impactParticles.size()<512;++n,++hfBudget){
            float a=randomRange(0.f,2.f*doomPi);const bool mist=!P_HellfireBurning(actor)||(steam&&n==1);
            impactParticle(x+std::cos(a)*r*.65f,y+std::sin(a)*r*.65f,z+h*randomRange(.2f,.8f),randomRange(-5.f,5.f),randomRange(-5.f,5.f),randomRange(12.f,25.f),.40f,randomRange(7.f,12.f),mist?hellfireSteamParticle:hellfireFlameParticle,mist?std::array<float,3>{.55f,.55f,.55f}:std::array<float,3>{1.f,.32f,.08f});
        }return;
    }
    if(!P_WeakpointActive())return;
    // First-person feedback uses the ordinary damage flash and fatal pain sound;
    // never attach persistent flames to the camera/player actor.
    if(actor->player)return;
    const bool ion=kind==COMBAT_ION, thermal=kind==COMBAT_THERMAL;
    const bool plasma=ion||thermal;
    if (plasma && !p_fluid_plasma_pixels) return;
    bool minimal=kind>=4&&!plasma;if(minimal)kind-=3;
    static int tic=-1,budget=0,lights=0;
    static unsigned serial=0;
    resetImpactLevel();
    if(tic!=leveltime||serial!=r_levelserial){tic=leveltime;serial=r_levelserial;budget=lights=0;}
    if((!ion&&leveltime%(minimal?6:3))||budget>=(minimal?8:32)||impactParticles.size()>=512)return;
    auto *viewer=players[displayplayer].mo;
    if(!viewer||std::hypot(units(actor->x-viewer->x),units(actor->y-viewer->y))>1200)return;
    if (thermal) {
        const int remaining=P_FluidThermalRemaining(actor);
        if(remaining<=0)return;
        const auto fire=doom_pixel_fx::thermalFireVisual(FP_THERMAL_TICS-std::min(remaining,int(FP_THERMAL_TICS)),FP_THERMAL_TICS,TICRATE);
        const auto seed=std::uint32_t(actor->spawnpoint.x)*0x9e3779b9u ^
            std::uint32_t(actor->spawnpoint.y)*0x85ebca6bu ^ std::uint32_t(actor->type);
        const bool metal=actor->type==MT_BABY||actor->type==MT_SPIDER||actor->type==MT_CYBORG;
        const bool floating=actor->type==MT_HEAD||actor->type==MT_PAIN||actor->type==MT_SKULL;
        int thermalCount=int(std::count_if(impactParticles.begin(),impactParticles.end(),[](const auto &p){return p.kind>=thermalFlameParticle&&p.kind<=thermalSmokeParticle;}));
        const auto emit=[&](int i,int particleKind,float intensity){
            if(intensity<=0||budget>=32||impactParticles.size()>=512||thermalCount>=thermalParticleLimit)return;
            const std::uint32_t hash=seed^(std::uint32_t(leveltime/3)*0x27d4eb2du)^(std::uint32_t(i+1)*0x85ebca6bu);
            const auto rnd=[&](std::uint32_t salt){return doom_pixel_fx::random01(hash^salt);};
            const float angle=rnd(0x12a3f5b1u)*2.f*doomPi;
            const float radius=units(actor->radius)*(.48f+.40f*rnd(0x65d200ceu));
            const float x=units(actor->x)+std::cos(angle)*radius,y=units(actor->y)+std::sin(angle)*radius;
            const float z=units(actor->z)+((floating?.08f:.12f)+(floating?.45f:.65f)*rnd(0x35fc4d77u))*units(actor->height);
            const float vx=(rnd(0x1e35a7bdu)-.5f)*12.f,vy=(rnd(0x91e10da5u)-.5f)*12.f;
            const bool flame=particleKind==thermalFlameParticle,smoke=particleKind==thermalSmokeParticle;
            const float base=metal?5.f:floating?6.f:8.f,span=metal?4.f:floating?5.f:6.f;
            const float size=flame?(base+span*rnd(0xa511e9b3u))*(.60f+.40f*intensity):smoke?4.f+3.f*rnd(0xa511e9b3u):.8f+1.f*rnd(0xa511e9b3u);
            const float life=flame?.35f+.30f*rnd(0x7f4a7c15u):smoke?.45f+.20f*rnd(0x7f4a7c15u):.25f+.20f*rnd(0x7f4a7c15u);
            impactParticle(x,y,z,vx,vy,flame?11.f+8.f*rnd(0x94d049bbu):smoke?14.f:26.f+16.f*rnd(0x94d049bbu),
                life,size,particleKind,{1.f,.69f,.16f});
            ++budget;++thermalCount;
        };
        // Lower emission at ignition/decay. A small independent ember and
        // occasional smoke cluster continue as the flame subsides.
        const int flames=fire.flame>=.75f?3:fire.flame>=.20f?2:fire.flame>.035f?1:0;
        for(int i=0;i<flames;++i)emit(i,thermalFlameParticle,fire.flame);
        if(doom_pixel_fx::random01(seed^std::uint32_t(leveltime)*0x9e3779b9u)<fire.ember)emit(4,thermalEmberParticle,fire.ember);
        if(!metal&&leveltime%6==0&&doom_pixel_fx::random01(seed^std::uint32_t(leveltime)*0x85ebca6bu)<fire.smoke)emit(5,thermalSmokeParticle,fire.smoke);
        return;
    }
    if (ion) {
        if (leveltime%4==0 && P_FluidIonRemaining(actor)>0) {
            fluidIonBody(*actor);
            budget+=3;
        }
        const auto color=plasmaEnergyColor(FP_ION);
        const auto seed=std::uint32_t(actor->spawnpoint.x)*0x9e3779b9u ^
            std::uint32_t(actor->spawnpoint.y)*0x85ebca6bu ^ std::uint32_t(actor->type);
        const int remaining=P_FluidIonRemaining(actor);
        const float fade=std::clamp(remaining/float(FP_ION_TICS),.35f,1.f);
        for(int i=0;i<2&&budget<32&&impactParticles.size()<512;++i) {
            const std::uint32_t hash=seed^(std::uint32_t(leveltime/3)*0x27d4eb2du)^(std::uint32_t(i)*0x85ebca6bu);
            const float x=units(actor->x)+(doom_pixel_fx::random01(hash)-.5f)*units(actor->radius);
            const float y=units(actor->y)+(doom_pixel_fx::random01(hash^0x65d200ceu)-.5f)*units(actor->radius);
            const float z=units(actor->z)+(.2f+.6f*doom_pixel_fx::random01(hash^0x35fc4d77u))*units(actor->height);
            impactParticle(x,y,z,0,0,18.f,.12f,1.6f*fade,5,color);
            ++budget;
        }
        return;
    }
    float x=units(actor->x)+randomRange(-8,8),y=units(actor->y)+randomRange(-8,8);
    float z=units(actor->z)+randomRange(2,std::max(4.f,units(actor->height)*.8f));
    std::array<float,3> color=kind==2?std::array<float,3>{.15f,.45f,1.f}:kind==3?std::array<float,3>{1.f,.08f,.04f}:std::array<float,3>{1.f,.45f,.08f};
    impactParticle(x,y,z,randomRange(-7,7),randomRange(-7,7),randomRange(14,32),.45f,kind==2?1.4f:3,5,color);++budget;
    if(!minimal&&kind!=2&&budget<32&&impactParticles.size()<512){impactParticle(x,y,z,0,0,18,.7f,5,6,{.18f,.16f,.15f});++budget;}
    if(!minimal&&lights<4){sparkFlash(x,y,z,kind==3?72:48,.35f,color);++lights;}
}
