/* Eye adaptation to the light around the player, and the flashlight
   tint and bounce from what it lights. */
#include "internal.h"
#include "../atmospheric_exposure.h"
#include "../optical_exposure.h"
#ifdef DOOM_MONSTER_BENCHMARK
extern "C" int mp_bench_light_clock;
#endif

namespace doom3d {
static std::array<float,3> flashlightTint={},flashlightTargetTint={};
static uint64_t flashlightSampleTime;
static uint64_t flashlightTime;
static unsigned flashlightLevelSerial;
// The flashlight's bounce: a soft light where the beam lands, in the color of
// what it lights, so a bright spot on a wall spills onto the dark floor
// before it rather than standing beside it untouched.
struct Bounce {std::array<float,3> position,color;float normal[2],strength;};
static Bounce bounce={},targetBounce={};

// Eye adaptation: what the eye has settled to follows the light around and
// ahead of the player, quickly toward brighter light and slowly toward
// darker. Meter once per tic, but smooth presentation continuously in EV.
// The classic quantized response remains available. Each sector's light is
// held at its recent peak so flickering sectors do not pump exposure.
static float adaptedLight=-1,exposure=1;static int adaptTic=-1;static unsigned adaptLevelSerial;
static int adaptedLightingModel=-1,adaptedMode=-1,adaptedPlayer=-1;
static const mobj_t *adaptedActor=nullptr;
static SmoothExposure smoothExposure;
static float measuredLight=.05f;
static uint64_t exposureClock=0;
static void resetExposure() {
    adaptedLight=-1;exposure=1;adaptTic=-1;exposureClock=0;
    smoothExposure.reset();
}
static std::array<int,3> adaptedCelestial={-1,-1,-1};
static std::vector<std::pair<float,int>> steadyLights;
static float steadyLight(const sector_t *sector) {
    auto &held=steadyLights[sector-sectors];
    float now=lighting(sector),value=(held.second<0||held.second>leveltime)?now:std::max(now,held.first-(leveltime-held.second)*0.01f);
    held={value,leveltime};
    return value;
}
static float viewLight(const Uniforms &camera) {
    auto lightAt=[&](float x,float y,float z,const sector_t *sector) {
        const auto sky=atmosphericSkyAt(x,y,sector);
        return sunLightAt(x,y,z,sector,seamLightAt(x,y,sector,steadyLight(sector)))+
            .299f*sky[0]+.587f*sky[1]+.114f*sky[2];
    };
    const sector_t *origin=players[displayplayer].mo->subsector->sector;
    if(std::abs(camera.eye[0])<32768.f&&std::abs(camera.eye[1])<32768.f)
        origin=R_PointInSubsector((fixed_t)(camera.eye[0]*FRACUNIT),(fixed_t)(camera.eye[1]*FRACUNIT))->sector;
    float own=lightAt(camera.eye[0],camera.eye[1],camera.eye[2],origin);
    if(bakeMap.sectors.size()!=(size_t)numsectors)return own;
    float direction[3]={camera.forward[0],camera.forward[1],camera.forward[2]};
    float length=std::sqrt(direction[0]*direction[0]+direction[1]*direction[1]+direction[2]*direction[2]);
    if(length<.001f)return own;
    for(float &c:direction)c/=length;
    if(std::hypot(direction[0],direction[1])<.2f)return own;
    // Walk the same sector/mask geometry as the bake instead of scanning all
    // linedefs. Meter only positions along the actual pitched view ray.
    int originIndex=int(origin-sectors);const auto &bounds=bakeMap.sectors[originIndex];
    if(camera.eye[2]<=bounds.floor||camera.eye[2]>=bounds.ceiling)return own;
    BakeHit hit;
    float reach=512.f;
    if(!traceRay(bakeMap,originIndex,camera.eye[0],camera.eye[1],camera.eye[2],direction,reach,SkyCeiling::escape,&hit)) {
        if(hit.kind==BakeHit::none)return own;
        reach=std::sqrt((hit.x-camera.eye[0])*(hit.x-camera.eye[0])+(hit.y-camera.eye[1])*(hit.y-camera.eye[1])+
                        (hit.z-camera.eye[2])*(hit.z-camera.eye[2]));
    }
    float sum=0.f,total=0.f,last=0.f;
    const float distances[]={48.f,128.f,288.f},weights[]={.50f,.32f,.18f};
    for(int n=0;n<3;++n) {
        float t=std::min(distances[n],reach-8.f);if(t<8.f||t-last<8.f)break;
        float px=camera.eye[0]+direction[0]*t,py=camera.eye[1]+direction[1]*t,pz=camera.eye[2]+direction[2]*t;
        // Avoid fixed-point overflow near the edge of classic map coordinates.
        if(std::abs(px)>=32768.f||std::abs(py)>=32768.f)break;
        const sector_t *sector=R_PointInSubsector((fixed_t)(px*FRACUNIT),(fixed_t)(py*FRACUNIT))->sector;
        if(pz<=units(sector->floorheight)||pz>=units(sector->ceilingheight))break;
        sum+=weights[n]*lightAt(px,py,pz,sector);total+=weights[n];last=t;
    }
    // Retain local exposure as a strong anchor. Do not amplify the weight
    // of one near-wall sample just because the longer samples were blocked.
    return own*(1.f-.5f*total)+.5f*sum;
}
void updateExposure(Uniforms &camera) {
    const int model=effectiveLightingModel(settings);
    const std::array<int,3> celestial={settings.sun,int(activeCelestial),settings.doom2SkyVariant};
    const auto *actor=players[displayplayer].mo;
    if(adaptedLightingModel!=model||adaptedCelestial!=celestial||adaptLevelSerial!=r_levelserial||
       steadyLights.size()!=(size_t)numsectors||leveltime<adaptTic||
       adaptedMode!=settings.eyeAdaptation||adaptedPlayer!=displayplayer||adaptedActor!=actor) {
        adaptedCelestial=celestial;adaptedMode=settings.eyeAdaptation;
        adaptedPlayer=displayplayer;adaptedActor=actor;
        adaptedLightingModel=model;adaptLevelSerial=r_levelserial;
        resetExposure();steadyLights.assign(numsectors,{0.0f,-1});
    }
    if(!settings.eyeAdaptation||camera.effects[2]!=0||!actor) {
        resetExposure();camera.fx[0]=1;return;
    }
    const bool darkCelestial=!settings.sun||activeCelestial!=CelestialSource::Sun;
    const float cycleDay=cycleFrame.active?cycleFrame.day:1.f;
    if(settings.eyeAdaptation==2) {
        if(leveltime!=adaptTic) {
            const float target=viewLight(camera);
            const float dt=adaptTic<0?0.f:(leveltime-adaptTic)/(float)TICRATE;
            exposure=atmosphericExposureStep(target,dt,adaptedLight,model,darkCelestial,cycleDay);
            adaptTic=leveltime;
        }
    } else {
        uint64_t now=SDL_GetTicksNS();
#ifdef DOOM_MONSTER_BENCHMARK
        if(mp_bench_light_clock)now=(uint64_t)(leveltime+1)*1000000000ull/TICRATE;
#endif
        const float dt=exposureClock&&now>=exposureClock?float((now-exposureClock)*1e-9):0.f;
        exposureClock=now;
        // Freeze during paused/menu views; do not accumulate their elapsed time.
        if(paused||menuactive||I_Render3DSettingsOpen()) {camera.fx[0]=exposure;return;}
        if(leveltime!=adaptTic) {measuredLight=viewLight(camera);adaptTic=leveltime;}
        exposure=smoothExposure.step(measuredLight,dt,model,darkCelestial,cycleDay);
    }
    camera.fx[0]=exposure;
}
// One target-color ray at 30 Hz supplies a smooth, subtle ambient tint.
// It creates no virtual lights, portal blocker lists, or per-pixel bounce work.
void updateFlashlightTint(Uniforms &camera) {
    uint64_t now=SDL_GetTicksNS();
#ifdef DOOM_MONSTER_BENCHMARK
    // Explicit visual-fixture clock; ordinary replay and playable builds retain
    // the original wall-clock smoothing, with no simulation timing changes.
    if(mp_bench_light_clock)now=(uint64_t)(leveltime+1)*1000000000ull/TICRATE;
#endif
    if(flashlightLevelSerial!=r_levelserial) {
        flashlightTint={};flashlightTargetTint={};flashlightTime=0;flashlightSampleTime=0;
        bounce={};targetBounce={};flashlightLevelSerial=r_levelserial;
    }
    if(!flashlightOn||camera.effects[2]!=0) {flashlightTargetTint={};targetBounce.strength=0;}
    else if(!flashlightSampleTime||now-flashlightSampleTime>=33333333) {
        flashlightSampleTime=now;
        const byte *palette=(const byte*)W_CacheLumpName((char*)"PLAYPAL",PU_CACHE);
        using Vec=std::array<float,3>;
        auto dot=[](Vec a,Vec b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];};
        auto cross=[](Vec a,Vec b)->Vec{return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};};
        Vec direction;
        for(int c=0;c<3;++c) direction[c]=camera.forward[c];
        float length=std::sqrt(dot(direction,direction));for(float &c:direction)c/=length;
        float nearest=900,nearestSurface=900;Vec reflected={};Bounce hit={};
        for(const auto &batch:batches) {
            if(batch.second.empty())continue;
            const auto found=images.find(batch.first);
            if(found==images.end())continue;
            const auto &image=found->second;
            if(image.width<=0||image.height<=0||image.pixels.size()<size_t(image.width)*image.height*2)continue;
            const auto &vertices=batch.second;
            for(size_t i=0;i+2<vertices.size();i+=3) {
                const auto &a=vertices[i],&b=vertices[i+1],&c=vertices[i+2];
                Vec ab={b.x-a.x,b.y-a.y,b.z-a.z},ac={c.x-a.x,c.y-a.y,c.z-a.z};
                Vec h=cross(direction,ac);float det=dot(ab,h);if(std::abs(det)<0.0001f)continue;
                Vec origin={camera.eye[0]-a.x,camera.eye[1]-a.y,camera.eye[2]-a.z};
                float u=dot(origin,h)/det;if(u<0||u>1)continue;
                Vec q=cross(origin,ab);float v=dot(direction,q)/det;if(v<0||u+v>1)continue;
                // The tint takes whatever is nearest; the bounce only map
                // surfaces, so a monster in the beam isn't lit flat from a
                // light on its own face.
                bool sprite=(a.mode&MODE_SPRITE)!=0;
                float distance=dot(ac,q)/det;if(distance<1||(distance>=nearest&&(sprite||distance>=nearestSurface)))continue;
                int tx=(int)std::floor(a.u+u*(b.u-a.u)+v*(c.u-a.u));
                int ty=(int)std::floor(a.v+u*(b.v-a.v)+v*(c.v-a.v));
                if(sprite) {if(tx<0||ty<0||tx>=image.width||ty>=image.height)continue;}
                else {tx=(tx%image.width+image.width)%image.width;ty=(ty%image.height+image.height)%image.height;}
                size_t pixel=((size_t)ty*image.width+tx)*2;
                if(!image.pixels[pixel+1])continue;
                // Average a small patch of artwork so a single dark mortar
                // pixel doesn't abruptly change the tint while aiming.
                Vec albedo={};float samples=0;
                for(int py=-2;py<=2;++py)for(int px=-2;px<=2;++px) {
                    int x=(tx+px+image.width)%image.width,y=(ty+py+image.height)%image.height;
                    size_t index=((size_t)y*image.width+x)*2;
                    if(!image.pixels[index+1])continue;
                    const byte *rgb=palette+image.pixels[index]*3;
                    for(int c=0;c<3;++c)albedo[c]+=rgb[c]/255.0f;
                    ++samples;
                }
                for(float &c:albedo)c/=std::max(1.0f,samples);
                if(distance<nearest) {
                    nearest=distance;
                    float gain=0.30f*std::pow(std::max(0.0f,1-distance/900),2.0f)*settings.flashlightTintGain;
                    for(int c=0;c<3;++c)reflected[c]=albedo[c]*gain;
                }
                if(sprite||distance>=nearestSurface)continue;
                nearestSurface=distance;
                // The bounce: as bright as the beam there (its falloff in
                // collectFlashes) times how much the artwork reflects.
                Vec normal=cross(ab,ac);float n=std::sqrt(dot(normal,normal));
                if(n<0.0001f)continue;
                for(float &c:normal)c/=n;
                if(dot(normal,direction)>0)for(float &c:normal)c=-c;
                float peak=std::max({albedo[0],albedo[1],albedo[2]}),beam=std::max(0.0f,1-distance/900);
                hit.strength=peak>0?0.6f*1.9f*beam*beam*(3-2*beam)*(0.299f*albedo[0]+0.587f*albedo[1]+0.114f*albedo[2]):0;
                for(int c=0;c<3;++c) {hit.position[c]=camera.eye[c]+direction[c]*distance;hit.color[c]=peak>0?albedo[c]/peak:0;}
                // Walls: a panel 4 units out shining into the room (doom_panel_emission);
                // floors, ceilings and anything tilted: a point a little off it.
                float flat=std::sqrt(normal[0]*normal[0]+normal[1]*normal[1]);
                bool wall=std::abs(normal[2])<0.1f;
                hit.normal[0]=wall?normal[0]/flat:0;hit.normal[1]=wall?normal[1]/flat:0;
                for(int c=0;c<3;++c)hit.position[c]+=normal[c]*(wall?4.0f:16.0f);
            }
        }
        flashlightTargetTint=reflected;targetBounce=hit;
    }
    float seconds=flashlightTime?std::min(0.1f,(now-flashlightTime)/1e9f):1.0f/60;
    flashlightTime=now;float blend=1-std::exp(-seconds/0.16f);
    for(int c=0;c<3;++c) {
        flashlightTint[c]+=(flashlightTargetTint[c]-flashlightTint[c])*blend;
        camera.flashlightTint[c]=camera.effects[2]==0?flashlightTint[c]:0;
    }
    // Moving across one surface the bounce follows; jumping to another it
    // fades in there instead of sliding through the room.
    float dx=targetBounce.position[0]-bounce.position[0],dy=targetBounce.position[1]-bounce.position[1],dz=targetBounce.position[2]-bounce.position[2];
    bool jump=dx*dx+dy*dy+dz*dz>48*48||targetBounce.normal[0]!=bounce.normal[0]||targetBounce.normal[1]!=bounce.normal[1];
    if(targetBounce.strength>0&&(bounce.strength<=0.001f||jump)) {bounce=targetBounce;bounce.strength=0;}
    bounce.strength+=(targetBounce.strength-bounce.strength)*blend;
    for(int c=0;c<3;++c) {
        bounce.position[c]+=(targetBounce.position[c]-bounce.position[c])*blend;
        bounce.color[c]+=(targetBounce.color[c]-bounce.color[c])*blend;
    }
}
bool flashlightBounce(float position[3],float normal[2],std::array<float,3> &color,float &strength) {
    if(bounce.strength<0.01f) return false;
    for(int c=0;c<3;++c)position[c]=bounce.position[c];
    normal[0]=bounce.normal[0];normal[1]=bounce.normal[1];color=bounce.color;strength=bounce.strength;
    return true;
}
void exposureShutdown() {
    flashlightTint={};flashlightTargetTint={};flashlightTime=0;flashlightSampleTime=0;
    bounce={};targetBounce={};
    steadyLights.clear();resetExposure();adaptedActor=nullptr;adaptedPlayer=-1;
}
} // namespace doom3d
