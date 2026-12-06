#include "../performance_engine.h"
#include "../level_lifecycle.h"
#include "../night_stars.h"
#include "../sky_cycle_rules.h"
#include "../terror_immersion.h"
#include "../kinetic_feedback.h"
#include "../visor_effects.h"
extern "C" {
#include "i_lan.h"
}
extern "C" {
#include "p_arena.h"
#include "p_imp_avoidance.h"
}
extern "C" int Menu_BrandOpen(void);
/* The scene's public state, its lifecycle and the per-frame entry points
   (prepareFrame), plus the backend-independent I_Render3D calls. */
#include "internal.h"
#include "../abyssal_environment.h"
#include "../../linuxdoom-1.10/p_inventory.h"
#include "../../linuxdoom-1.10/p_special_items.h"
#include "../sky_polish_rules.h"
#include "../atmospheric_light.h"
#include "../performance_trace.h"
#include "sky_atmosphere.h"
#include "../audio/ambience_spots.h"
#include "../decoration_ambience_rules.h"
#include "../episode_atmosphere.h"
#include "../shaders/feature_flags.h"
#include "../shaders/living_surfaces.h"
#include "modern_hud.h"
#include "weapon_wheel.h"
#include "corner_peek.h"
#include "../wad_probe.h"
extern "C" {
#include "p_solid.h"
}
#include "key_notice.h"
#include "key_hand.h"
#include "toasty.h"
#include "director.h"
#include "photo.h"
#include "../../assets/arcade/podium_png.h"
extern "C" { int Arcade_PodiumRect(float*); extern int arcade_podium_hires; extern unsigned arcade_rank_pixels[SCREENWIDTH*SCREENHEIGHT]; }
#include "../mod_soundbank.h"
extern "C" int p_fluidfastpistol,p_boostchaingun;
#ifdef DOOM_MONSTER_BENCHMARK
extern "C" int mp_bench_fixed_render;
#endif
extern "C" int g_death_load_last_save,g_map_autosave;
extern "C" int sv_chain_collapses,sv_hanging_fragments,sv_collapse_size;
extern "C" int p_player_surface_damage,p_monster_surface_damage,p_breakablewalls,p_throughwalls,p_breachdoors,p_wall_damage,p_deeperdig;
extern "C" {
#include "p_fluid.h"
#include "p_ammunition.h"
void I_SetFluidSoundAddon(int enabled);
void I_SetNearMissSounds(int enabled);
void I_SetAtmosphereExtras(int hidden,int adjacent);
}
extern "C" {
extern int r_modernhud;
extern int st_helmet_style;
int I_Render3DPeekOrigin(mobj_t*,fixed_t*,fixed_t*,fixed_t*);
#include "../audio/sound_options.h"
#include "../../linuxdoom-1.10/p_local.h"
#include "../../linuxdoom-1.10/p_acid.h"
#include "../../linuxdoom-1.10/p_swarm.h"
}
#include "../settings_panel.h"
extern void SV_PrewarmRays();
namespace doom3d {
std::array<float,2> skyAtmosphereHeading{1.0f,0.0f};
std::array<SpeedrunAtlasPanel,2> speedrunAtlasPanels{};
int criticalThing(mobj_t*,critical_hit_t*);
}

namespace doom3d {
GpuTextureRef arcadePodiumTexture;
GpuTextureRef arcadeRankTexture;
Profile profile;
Settings settings;
SDL_Window *gameWindow;
FlashSet flashes;
FogLights fogLights;
std::vector<LightBlocker> lightBlockers;
std::unordered_map<int,Image> images;
std::map<const std::vector<Vertex>*,std::vector<VertexSection>> vertexSections;
std::map<int,std::vector<Vertex>> batches,shadowBatches,decalBatches,effectBatches,effectAddBatches,mirrorBatches;
std::vector<TranslucentWorldBatch> translucentWorld;
std::map<int,std::vector<Vertex>> transferredSkies;
std::vector<Vertex> mistVertices,particleVertices,crestVertices,heatVertices,skyVertices,shaftVertices;
GpuTextureRef seamTexture,contactTexture,cloudTexture,wallBakeTexture,flatLightTexture,causticTexture,causticPattern,shoreTexture;
GpuTextureRef marsArtwork;
GpuTextureRef wallDirectionTexture,flatDirectionTexture;
float reflectionPlane=0;
bool reflectionActive=false;
bool worldPending,screenshotPending,flashlightOn=false;
float pitch;
unsigned levelSerial;
static float oldEye[3], oldYaw;

std::vector<std::array<float,2>> oldHeights;
float renderFraction=1;
uint64_t tickTime;
static uint64_t titleTime;
static int frameCount;
static float fps,frameMs,peakFrameMs;
static uint64_t previousFrame;
static float framePeak;
static std::unordered_map<const mobj_t*, std::array<float,3>> oldThings;
void interpolatedPosition(const mobj_t &thing,float fraction,float &x,float &y,float &z) {
    x=units(thing.x);y=units(thing.y);z=units(thing.z);
    auto old=oldThings.find(&thing);
    if(old!=oldThings.end()&&std::hypot(x-old->second[0],y-old->second[1])<128) {
        x=old->second[0]+(x-old->second[0])*fraction;
        y=old->second[1]+(y-old->second[1])*fraction;
        z=old->second[2]+(z-old->second[2])*fraction;
    }
}
// -renderview x y angle [pitch] (map units, degrees; pitch up, needs free
// look) puts the player there once per level, to aim -rendercheck frames.
extern "C" boolean P_TeleportMove(mobj_t *thing,fixed_t x,fixed_t y);
static void renderViewPlace(player_t &player) {
    static unsigned placed=~0u;
    int view=M_CheckParm((char*)"-renderview");
    if(!view||view+3>=myargc||placed==r_levelserial)return;
    placed=r_levelserial;
    mobj_t *mo=player.mo;
    P_TeleportMove(mo,(fixed_t)(atof(myargv[view+1])*FRACUNIT),(fixed_t)(atof(myargv[view+2])*FRACUNIT));
    mo->z=mo->floorz;mo->angle=(angle_t)(int64_t)(atof(myargv[view+3])/360.0*4294967296.0);
    player.viewz=mo->z+player.viewheight;
    if(view+4<myargc&&myargv[view+4][0]!='-')pitch=std::clamp((float)atof(myargv[view+4])*(float)doomPi/180,-1.2f,1.2f);
}
// Advance visual interpolation in simulation time, while rendering every frame.
// Keep the previous/current snapshots for the entire slowed world tick.
static double worldInterpolation(uint64_t now){
    static uint64_t snapshot=0,last=0;static double progress=0;
    double rate=wheelState.active&&!netgame&&!demorecording&&!demoplayback&&!menuactive&&!paused?.05:1.0;
    if(snapshot!=tickTime){snapshot=tickTime;progress=(now-tickTime)/(1e9/TICRATE)*rate;}
    else if(last&&now>=last)progress+=(now-last)/(1e9/TICRATE)*rate;
    last=now;return std::clamp(progress,0.0,1.0);
}
static struct {
    doom_terror::Envelope lowHealth;
    doom_terror::DamageEnvelope damage;
    doom_terror::Envelope pulse;
    float pulsePhase = 0.f;
    const mobj_t *actor = nullptr;
    unsigned level = 0;
    float renderedFraction = 1.f;
} terrorState;

static const player_t *localTerrorView() {
    if(gamestate!=GS_LEVEL||consoleplayer<0||consoleplayer>=MAXPLAYERS||displayplayer!=consoleplayer)
        return nullptr;
    const auto &player=players[consoleplayer];
    return player.mo?&player:nullptr;
}

static const player_t *terrorPlayer() {
    const auto *player=localTerrorView();
    return player&&player->playerstate==PST_LIVE&&player->health>0?player:nullptr;
}

static void resetTerror() {terrorState={};}

static bool terrorDetachedView() {
    return r_photoactive||director_watch||director_edit||director_menu;
}

static void resetTerrorPulse() {
    terrorState.pulse={};
    terrorState.pulsePhase=0.f;
}

static void syncTerror(const player_t *player) {
    const auto *actor=player?player->mo:nullptr;
    if(terrorState.level!=r_levelserial||terrorState.actor!=actor) {
        resetTerror();
        terrorState.level=r_levelserial;
        terrorState.actor=actor;
    }
    if(terrorDetachedView())resetTerrorPulse();
}

static void playerTerrorDamage(player_t *player,int healthLost) {
    const auto *local=terrorPlayer();
    if(!local||local!=player||doom_terror::intensityGain(settings.chromaticAberrationIntensity)<=0.f)
        return;
    syncTerror(local);
    terrorState.damage.hit(healthLost);
}

static void updateTerror() {
    if(!doom_terror::dynamicMode(settings.chromaticAberration))return;
    const auto *player=terrorPlayer();
    syncTerror(player);
    if(!player||doom_terror::intensityGain(settings.chromaticAberrationIntensity)<=0.f)return;
    // P_Ticker invokes beforeTic only after its pause and slow-motion checks.
    constexpr float dt=1.f/TICRATE;
    if(settings.chromaticDamageResponse)terrorState.damage.advance(dt);
    if(settings.chromaticLowHealth)doom_terror::advanceLowHealth(terrorState.lowHealth,player->health,dt);
    if(settings.chromaticTerrorPulse&&!terrorDetachedView()) {
        constexpr float cycle=2.f*doomPi;
        terrorState.pulsePhase+=cycle*doom_terror::terrorPulseFrequency*dt;
        if(terrorState.pulsePhase>=cycle)terrorState.pulsePhase-=cycle;
        terrorState.pulse.previous=terrorState.pulse.current;
        terrorState.pulse.current=std::sin(terrorState.pulsePhase);
    }
}

static float chromaticDisplacement(float fraction) {
    const int mode=settings.chromaticAberration;
    const bool dynamic=doom_terror::dynamicMode(mode);
    if(!settings.accelerated||(!dynamic&&mode!=doom_terror::Cinematic)||!worldPending)
        return 0.f;
    const float gain=doom_terror::intensityGain(settings.chromaticAberrationIntensity);
    if(gain<=0.f||!localTerrorView()||automapactive||menuactive||I_Render3DSettingsOpen()||
       terrorDetachedView()||director_view_active||
       wheelState.active||Arcade_MenuOpen()||Menu_BrandOpen())
        return 0.f;

    float strength=mode==doom_terror::Cinematic||mode==doom_terror::Hybrid?0.30f:0.f;
    const auto *player=dynamic?terrorPlayer():nullptr;
    if(player&&terrorState.level==r_levelserial&&terrorState.actor==player->mo) {
        // Cache the presentation fraction so a pause holds the last displayed envelope.
        if(!paused)terrorState.renderedFraction=fraction;
        const float t=terrorState.renderedFraction;
        const float lowHealth=settings.chromaticLowHealth?terrorState.lowHealth.interpolate(t):0.f;
        const float damage=settings.chromaticDamageResponse?terrorState.damage.interpolate(t):0.f;
        float dynamicStrength=lowHealth+damage;
        if(settings.chromaticTerrorPulse) {
            const float envelope=std::clamp(std::max(lowHealth,damage),0.f,1.f);
            dynamicStrength*=1.f+doom_terror::terrorPulseAmplitude*envelope*terrorState.pulse.interpolate(t);
        }
        strength+=dynamicStrength;
    }
    return std::min(strength,1.f)*gain*doom_terror::maxDisplacement1080;
}

// Cosmetic clock: P_Ticker already calls this callback after its pause and
// slow-motion gates. No native state or save format is changed.
doom_cycle::Environment cycleEnvironment=doom_cycle::Environment::Unknown;
doom_cycle::State cycleFrame{};
bool cycleReference=false;
static doom_cycle::Clock gameplayClock;
static doom_cycle::LocalClock localClock;
static uint64_t localClockSample=0,localClockFrame=0;
static int previousClockMode=0;
static float fairCloudNow=0.f;
static unsigned fairCloudLevel=~0u;
static uint32_t fairCloudSeed=0;
bool atmosphericSessionAllowed() {
    return settings.accelerated&&Game_WadKind()==DOOM_WAD_DOOM&&!netgame&&!lan_session&&!deathmatch&&!demorecording&&!demoplayback&&!arcade_active;
}
bool dynamicWeatherAllowed() {
    return settings.weather==3&&atmosphericSessionAllowed()&&doom_cycle::livingWeather(cycleEnvironment);
}
bool atmosphericOpticsActive() {return cycleFrame.active||dynamicWeatherAllowed();}
bool atmosphericRainActive() {return settings.weather&&rainNow>.01f;}
float atmosphericCloudCoverage() {
    return std::max(dynamicWeatherAllowed()?dynamicCloudNow:0.f,fairCloudNow);
}
float atmosphericSkyStorm() {return liveStormCoverage();}
bool automaticCloudSky(const Image &sky) {
    return cycleReference&&doom_cycle::automaticClouds(cycleEnvironment)&&
        atmosphericEnvironment(sky)==cycleEnvironment&&settings.doom2DeepSky&&settings.immersiveSky;
}
float atmosphericTwilight(const Image &sky) {
    if(automaticCloudSky(sky))return doom_cycle::duskStyle(cycleFrame)*(1.f-liveStormCoverage());
    return brownSkyVariantFor(sky)==2?1.f:0.f;
}
std::array<float,3> marsSkyOptics(const Image &sky,bool deimosHD) {
    const auto e=atmosphericEnvironment(sky);
    if(!settings.marsSky||!settings.sun||!settings.sunDisc||(settings.moonlight&&!cycleReference)||
       activeCelestial!=CelestialSource::Sun||e!=atmosphericEnvironment(wallImage(skytexture)))return {};
    // Artistic Deimos HD hero disc (71 degree diameter); leave all other optics untouched.
    const float radius=deimosHD?.62f:doom_cycle::marsAngularRadius(e);
    if(radius<=0.f)return {};
    const float visible=1.f-doom_cycle::smooth((liveStormCoverage()-.35f)/.55f);
    return {radius,visible,cycleFrame.active?cycleFrame.day:.85f};
}
float atmosphericMoonShare() {
    if(!cycleFrame.active||activeCelestial!=CelestialSource::Sun)return 0.f;
    return doom_cycle::discMix(cycleFrame.day,sunGlow,doom_cycle::lunarWeight(cycleFrame,cycleEnvironment,settings.moonlight!=0)).moonShare;
}
float atmosphericNightStars(const Image &sky) {
    if(!cycleFrame.active||cycleFrame.day>=.12f||!doom_cycle::livingWeather(cycleEnvironment))return 0.f;
    const auto artwork=atmosphericEnvironment(sky);
    if(artwork!=cycleEnvironment)return 0.f;
    const bool openPreset=artwork==doom_cycle::Environment::City||brownSkyVariantFor(sky)>0;
    return doom_cycle::nightStarVisibility(cycleFrame,cycleEnvironment,artwork,
        openPreset,rainNow,liveStormCoverage());
}
static void refreshCycleReference() {
    cycleEnvironment=atmosphericEnvironment(wallImage(skytexture));
    // In cycle mode moonlight is a nighttime phase, not a bake override.
    // Hell keeps its existing eclipse source.
    const bool hell=doom_cycle::hell(cycleEnvironment);
    const int mode=resolvedSkyMode(settings.immersiveSky,gamemode==commercial,gameepisode,gamemap);
    const bool next=atmosphericSessionAllowed()&&settings.atmosphericClock!=0&&settings.sun&&
        cycleEnvironment!=doom_cycle::Environment::Unknown&&(!hell||mode==4);
    if(next!=cycleReference) {
        finishRelight();cycleReference=next;
        sunBaked=false;lightBakeKey=-1;bounceKey=-1;ambientKey=-1;
        invalidateSunActorVisibility();
    }
}
static void updateCycleFrame() {
    const int mode=cycleReference?settings.atmosphericClock:0;
    if(mode!=previousClockMode) {localClockSample=localClockFrame=0;localClock={};previousClockMode=mode;}
    double second=gameplayClock.phase;
    if(mode==1&&tickTime&&!paused&&!menuactive&&!r_photoactive)
        second=gameplayClock.sample(worldInterpolation(SDL_GetTicksNS()));
    if(mode==2) {
        const uint64_t now=SDL_GetTicksNS();
        localClock.advance(localClockFrame&&now>=localClockFrame?double(now-localClockFrame)/1e9:0.);
        localClockFrame=now;
        if(!localClockSample||now-localClockSample>=1000000000ull) {
            localClockSample=now;
            const std::time_t raw=std::time(nullptr);std::tm local{};
            if(raw!=std::time_t(-1)) {
#ifdef _WIN32
                const bool ok=localtime_s(&local,&raw)==0;
#else
                const bool ok=localtime_r(&raw,&local)!=nullptr;
#endif
                if(ok)localClock.read(local.tm_hour*3600+local.tm_min*60+local.tm_sec);
            }
        }
        second=localClock.phase;
    }
    cycleFrame=doom_cycle::evaluate(mode!=0,cycleEnvironment,second,effectiveLightingModel(settings));
    doom_cycle::applyMoon(cycleFrame,cycleEnvironment,settings.moonlight!=0);
    if(fairCloudLevel!=r_levelserial) {
        fairCloudLevel=r_levelserial;
        fairCloudSeed=doom_cycle::hash(uint32_t(SDL_GetTicksNS())^r_levelserial);
    }
    // The simulation tic owns progression; render interpolation avoids steps.
    const double cloudTic=std::max(0,leveltime)+(tickTime&&!paused&&!menuactive&&!r_photoactive?
        worldInterpolation(SDL_GetTicksNS()):0.f);
    fairCloudNow=cycleFrame.active&&doom_cycle::automaticClouds(cycleEnvironment)&&
        settings.doom2DeepSky&&settings.immersiveSky?doom_cycle::fairCloud(cloudTic/TICRATE,fairCloudSeed):0.f;
}
static doom_kinetic::Kick weaponKick;
static unsigned weaponKickLevel=~0u;
static const mobj_t *weaponKickOwner=nullptr;
static float kineticPitch=0;
float kineticAimY=0;
static void resetWeaponKick(){weaponKick.clear();weaponKickOwner=nullptr;kineticPitch=kineticAimY=0;}
static bool kineticViewAllowed() {
    return settings.accelerated&&settings.kineticFeedback&&gamestate==GS_LEVEL&&
        Game_WadKind()==DOOM_WAD_DOOM&&!paused&&!menuactive&&!I_Render3DSettingsOpen()&&
        !demoplayback&&!demorecording&&!terrorDetachedView()&&!wheelState.active&&
        displayplayer==consoleplayer&&terrorPlayer()!=nullptr;
}
void queueWeaponKick(const mobj_t *origin,int weapon,int flash) {
    if(flash!=-1||!origin||!kineticViewAllowed()||origin!=players[consoleplayer].mo||!settings.kineticCamera)return;
    using doom_kinetic::Weapon;
    Weapon kind=Weapon::None;
    if(weapon==wp_chaingun)kind=Weapon::Chaingun;
    else if(weapon==wp_shotgun&&settings.kineticShotgun)kind=Weapon::Shotgun;
    else if(weapon==wp_supershotgun&&settings.kineticSuperShotgun)kind=Weapon::SuperShotgun;
    else if(weapon==wp_missile&&settings.kineticRocket)kind=Weapon::Rocket;
    else if(weapon==wp_bfg&&settings.kineticBFG)kind=Weapon::BFG;
    if(kind==Weapon::None)return;
    if(weaponKickLevel!=r_levelserial||weaponKickOwner!=origin){resetWeaponKick();weaponKickLevel=r_levelserial;weaponKickOwner=origin;}
    weaponKick.fire(kind,double(leveltime)/TICRATE);
}
static void applyWeaponKick(Uniforms &camera,float fraction) {
    kineticAimY=kineticPitch=0;
    if(!kineticViewAllowed()||!settings.kineticCamera||weaponKickLevel!=r_levelserial||weaponKickOwner!=players[consoleplayer].mo) {
        resetWeaponKick();return;
    }
    const double now=(double(leveltime)-1.+std::clamp(fraction,0.f,1.f))/TICRATE;
    kineticPitch=weaponKick.degrees(now,settings.kineticCameraStrength)*doomPi/180.f;
    doom_kinetic::rotatePitch(camera.forward,camera.up,kineticPitch);
    kineticAimY=doom_kinetic::aimOffset(kineticPitch,camera.projection[1]);
}
void undoWeaponKick(Uniforms &camera){if(kineticPitch!=0)doom_kinetic::rotatePitch(camera.forward,camera.up,-kineticPitch);}
static void kineticContact(const mobj_t *target,const mobj_t *source,int lost,int region,int punch) {
    if(kineticViewAllowed()&&source==players[consoleplayer].mo)confirmedKineticImpact(target,source,lost,region,punch);
}
static doom_visor::Film visorFilm;
static float visorDeathAge=0.f;
static unsigned visorDeathLevel=~0u;
static const mobj_t *visorDeathActor=nullptr;
static unsigned lastCorruptionSerial=0;
static bool unifiedHudSelected() {
    return settings.accelerated&&(settings.hudStyle!=0||(settings.immersiveVisor&&Game_WadKind()==DOOM_WAD_DOOM));
}
static bool equipmentViewAllowed() {
    return settings.accelerated&&Game_WadKind()==DOOM_WAD_DOOM&&
        gamestate==GS_LEVEL&&terrorPlayer()&&!terrorDetachedView()&&!automapactive&&!menuactive&&
        !I_Render3DSettingsOpen()&&!demoplayback&&!demorecording&&!wheelState.active;
}
bool wcfScopeViewAllowed(){return worldPending&&equipmentViewAllowed()&&P_WcfScoped(&players[displayplayer]);}
static bool visorDeathView() {
    const auto *p=localTerrorView();
    return p&&p->playerstate==PST_DEAD&&p->health<=0;
}
static bool visorAllowed() {
    if(!settings.immersiveVisor)return false;
    if(equipmentViewAllowed())return true;
    return settings.visorDeathFX&&visorDeathView()&&settings.accelerated&&Game_WadKind()==DOOM_WAD_DOOM&&
        !terrorDetachedView()&&!automapactive&&!menuactive&&!I_Render3DSettingsOpen()&&
        !demoplayback&&!demorecording&&!wheelState.active&&!Arcade_MenuOpen();
}
static bool visorMessagesVisible() {
    return worldPending&&visorAllowed()&&!speedrunOnlyHud(settings)&&!Arcade_MenuOpen();
}
static void visorImpact(const mobj_t *source,const mobj_t *target,uint64_t discharge,
                        float x,float y,float distance,int hasContact) {
    if(!visorAllowed()||!settings.visorBlood||!target||source!=players[consoleplayer].mo)return;
    if(!hasContact||!std::isfinite(x)||!std::isfinite(y)||!std::isfinite(distance)||distance<0.f) {
        x=units(target->x);y=units(target->y);
        distance=std::hypot(x-units(source->x),y-units(source->y));
    }
    const float yaw=float(double(source->angle)*(2.0*doomPi/4294967296.0));
    const float dx=x-units(source->x),dy=y-units(source->y);
    const float lateral=(dx*std::sin(yaw)-dy*std::cos(yaw))/std::max(1.f,std::hypot(dx,dy));
    visorFilm.impact(discharge,leveltime,distance,lateral,monsterBloodTint(target));
}
static void tickVisor() {
    const auto *playerActor=players[consoleplayer].mo;
    const unsigned corruption=P_AbyssalCorruptionSerial(playerActor);
    const bool newCorruption=corruption&&corruption!=lastCorruptionSerial;
    lastCorruptionSerial=corruption;
    if(!settings.immersiveVisor||(!terrorPlayer()&&!visorDeathView())){
        visorFilm={};visorDeathAge=0.f;visorDeathActor=nullptr;return;
    }
    if(visorDeathLevel!=r_levelserial||visorDeathActor!=playerActor){
        visorDeathLevel=r_levelserial;visorDeathActor=playerActor;visorDeathAge=0.f;
    }
    if(visorDeathView()){
        if(!paused&&visorAllowed())visorDeathAge=std::min(3.f,visorDeathAge+1.f/TICRATE);
        return; // Freeze ordinary contamination; death runoff has its own age.
    }
    visorDeathAge=0.f;
    if(!visorAllowed()||paused)return;
    if(newCorruption&&settings.abyssalVisuals&&settings.bloodySoulVisor&&settings.visorBlood)
        visorFilm.impact((uint64_t(1)<<63)|uint64_t(corruption),leveltime,0.f,0.f,5);
    const auto *mo=players[consoleplayer].mo;
    float rain=0,redRain=0;
    if(mo&&mo->subsector&&mo->subsector->sector&&settings.visorRain) {
        int sector=int(mo->subsector->sector-sectors);
        rain=outdoorRainExposureAt(sector,units(mo->x),units(mo->y));
        if(episodeAtmosphereNow==5)redRain=doom_visor::unit(bloodHellMistNow)*outdoorWetFactor(sector,units(mo->x),units(mo->y));
    }
    visorFilm.tick(rain,settings.visorDrySeconds,1.f/TICRATE,redRain,settings.visorBloodLifetime);
    if(!settings.visorBlood)visorFilm.clearBlood();
    if(!settings.visorRain)visorFilm.water=visorFilm.crimson=visorFilm.liquidTime=visorFilm.lastSupply=0;
}
static bool equipmentAdaptive() {
    return settings.equipmentMode==1||(settings.equipmentMode==0&&settings.bakedLights&&settings.emissive&&
        effectiveLightingModel(settings)==doom_lighting_model::Enhanced);
}
static void beforeTic() {
    tickVisor();
    flushKineticImpacts(kineticViewAllowed());
    if(!kineticViewAllowed())resetWeaponKick();
    updateTerror();
    if(!paused)tickBloodFootsteps();
    if(gamestate==GS_LEVEL&&!paused)tickHellfire();
    if(gamestate!=GS_LEVEL||!players[displayplayer].mo||paused) {tickTime=0;return;}
    unsigned restoredMillis=0;
    if(P_AbyssalRestoredClock(&restoredMillis)&&settings.atmosphericClock==1)
        gameplayClock.phase=gameplayClock.previous=restoredMillis/1000.0;
    if(settings.atmosphericClock==1&&atmosphericSessionAllowed()&&!menuactive&&!r_photoactive)
        gameplayClock.tick(settings.atmosphericCycleMinutes,TICRATE);
    if(P_AbyssalNightRequired()) {
        static unsigned nightLevel=~0u;static int nightTexture=-1;
        static doom_cycle::Environment env=doom_cycle::Environment::Unknown;
        if(nightLevel!=r_levelserial||nightTexture!=skytexture){
            nightLevel=r_levelserial;nightTexture=skytexture;env=atmosphericEnvironmentForTexture(skytexture);
        }
        const int mode=resolvedSkyMode(settings.immersiveSky,gamemode==commercial,gameepisode,gamemap);
        double phase=gameplayClock.phase;bool valid=true;
        if(settings.atmosphericClock==2){
            // Real-time mode is sampled on simulation ticks, not render frames.
            const std::time_t raw=std::time(nullptr);std::tm local{};
            if(raw==std::time_t(-1))valid=false;
            else {
#ifdef _WIN32
                valid=localtime_s(&local,&raw)==0;
#else
                valid=localtime_r(&raw,&local)!=nullptr;
#endif
                if(valid)phase=local.tm_hour*3600+local.tm_min*60+local.tm_sec;
            }
        }
        const bool night=M_CheckParm((char*)"-abyssalnight")||doom_abyssal::night(atmosphericSessionAllowed(),settings.sun!=0,
            settings.atmosphericClock,settings.moonlight!=0,settings.hellBloodEclipse!=0,mode,env,phase,valid);
        P_AbyssalEnvironment(night,unsigned(doom_cycle::wrap(phase)*1000.0),settings.atmosphericClock);
    }
    renderViewPlace(players[displayplayer]);
    mobj_t *mo=players[displayplayer].mo;
    snapshotWeaponPositions();
    oldEye[0]=units(mo->x);oldEye[1]=units(mo->y);oldEye[2]=units(players[displayplayer].viewz);
    oldYaw=(float)(mo->angle*(2.0*doomPi/4294967296.0));tickTime=SDL_GetTicksNS();
    { HFPerfScope actors(HFPerf_EnvActors,true);
    oldThings.clear();
    oldHeights.resize(numsectors);
    for(int i=0;i<numsectors;++i) oldHeights[i]={units(sectors[i].floorheight),units(sectors[i].ceilingheight)};
    unsigned dripBudget=doom_decor::maxDripsPerTic;
    const bool decorBlood=levelSerial==r_levelserial&&horrorDecorEnabled()&&bloodOn();
    const float rx=std::sin(oldYaw),ry=-std::cos(oldYaw);
    if(settings.accelerated)beginReactiveDecorationTic();
    for(int i=0;i<numsectors;++i) for(mobj_t *thing=sectors[i].thinglist,*next=nullptr;thing;thing=next) {
        next=thing->snext;
        if(tickReactiveDecoration(*thing,rx,ry,dripBudget))continue;
        oldThings.emplace(thing,std::array<float,3>{units(thing->x),units(thing->y),units(thing->z)});
        fluidProjectileFlight(*thing);
        if(decorBlood&&dripBudget)decorationBloodTick(*thing,oldEye[0],oldEye[1],rx,ry,dripBudget);
    }
    }
    tickImpactParticles();
    tickEnvironment();
    { HFPerfScope scope(HFPerf_EnvFluid,true); tickFluidEffects(); }
    { HFPerfScope scope(HFPerf_EnvBodies,true); watchBodies(); }
    { HFPerfScope scope(HFPerf_EnvFluid,true); watchSplashes(); }
    { HFPerfScope scope(HFPerf_EnvBodies,true); ragdollTestTic(); }
    { HFPerfScope scope(HFPerf_EnvBodies,true); watchBodies(); }
    { HFPerfScope scope(HFPerf_EnvFluid,true); watchSpray(); }
    if(const mobj_t *local=players[consoleplayer].mo)tickWallAmbience(*local);
    { HFPerfScope scope(HFPerf_EnvWear,true); watchGlass(); }
    { HFPerfScope scope(HFPerf_EnvWeather,true); watchWeather(); }
    if(P_AbyssalRainRequired())P_AbyssalRain(M_CheckParm((char*)"-abyssalrain")?100:abyssalRainPercent());
    { HFPerfScope scope(HFPerf_EnvWear,true); watchWear(); }
    { HFPerfScope scope(HFPerf_EnvBlood,true); tickCorpseBloodPools(); }
    { HFPerfScope scope(HFPerf_EnvBlood,true); tickRainBloodWashout(); }
    watchShotLights();
    { HFPerfScope scope(HFPerf_EnvBodies,true); corpseDecayTick(); } // Map-wide corpse aging; never dependent on camera visibility.
}
static void acceleratedView(player_t *player) {
    (void)player; worldPending=true; v_overlayactive=true;
    memset(v_overlaymask,255,sizeof(v_overlaymask));
    for(int y=viewwindowy;y<viewwindowy+viewheight;++y) {
        memset(screens[0]+y*SCREENWIDTH+viewwindowx,0,scaledviewwidth);
        memset(v_overlaymask+y*SCREENWIDTH+viewwindowx,0,scaledviewwidth);
    }
}
// Simulation-only snapshot: renderer interpolation, peeking and detached cameras
// never change the player's gameplay awareness beam.
static FlashlightBeam awarenessBeam;
static unsigned awarenessLevel;
static int awarenessTic=-1;
static fixed_t awarenessX,awarenessY,awarenessZ,awarenessViewZ,awarenessBob;
static angle_t awarenessAngle;
static float awarenessLook;
static bool flashlightAwarenessAllowed() {
    return settings.flashlightMonsterAwareness&&settings.accelerated&&flashlightOn&&
        Game_WadKind()==DOOM_WAD_DOOM&&Game_HasEffect(GAME_EFFECT_FLASHLIGHT)&&gamestate==GS_LEVEL&&
        !netgame&&!lan_session&&!deathmatch&&!demoplayback&&!demorecording&&!arcade_active&&
        !r_photoactive&&!director_watch&&!director_edit&&!paused&&!menuactive&&
        consoleplayer>=0&&consoleplayer<MAXPLAYERS&&displayplayer==consoleplayer&&playeringame[consoleplayer]&&
        players[consoleplayer].mo&&players[consoleplayer].playerstate==PST_LIVE&&players[consoleplayer].health>0&&
        players[consoleplayer].mo->health>0;
}
static void updateFlashlightAwareness() {
    awarenessBeam={};awarenessTic=leveltime;awarenessLevel=r_levelserial;
    if(!flashlightAwarenessAllowed())return;
    const player_t &player=players[consoleplayer];const mobj_t &mo=*player.mo;
    awarenessX=mo.x;awarenessY=mo.y;awarenessZ=mo.z;awarenessAngle=mo.angle;
    awarenessViewZ=player.viewz;awarenessBob=player.bob;
    Uniforms camera{};
    camera.eye[0]=units(mo.x);camera.eye[1]=units(mo.y);camera.eye[2]=units(player.viewz);
    const float yaw=float(mo.angle*(2.0*doomPi/4294967296.0));
    float gameLook=0;const float look=Game_LookPitch(&gameLook)?gameLook:pitch;awarenessLook=look;
    camera.right[0]=std::sin(yaw);camera.right[1]=-std::cos(yaw);
    camera.forward[0]=std::cos(yaw)*std::cos(look);camera.forward[1]=std::sin(yaw)*std::cos(look);camera.forward[2]=std::sin(look);
    camera.up[0]=-std::cos(yaw)*std::sin(look);camera.up[1]=-std::sin(yaw)*std::sin(look);camera.up[2]=std::cos(look);
    awarenessBeam=computeFlashlightBeam(camera,player.bob/16.f/FRACUNIT,float(leveltime),settings.classicFlashlight!=0,true);
    if(!awarenessBeam.valid)return;
    // Solid-map geometry can lie between the eye and the shoulder light.
    if(SV_Active()) {
        float dx=awarenessBeam.origin[0]-camera.eye[0],dy=awarenessBeam.origin[1]-camera.eye[1],dz=awarenessBeam.origin[2]-camera.eye[2];
        float fraction=SV_TraceTagged(SVRay_Flashlight,camera.eye[0],camera.eye[1],camera.eye[2],dx,dy,dz,nullptr,nullptr);
        if(fraction<1.f) {
            awarenessBeam={};return; // Conservative when the rendered shoulder is obstructed.
        }
    }
}
static int flashlightIlluminates(const mobj_t *monster) {
    if(!flashlightAwarenessAllowed()||!awarenessBeam.valid||awarenessLevel!=r_levelserial||awarenessTic!=leveltime||
       !monster||!monster->subsector||monster->health<=0||monster->player||!(monster->flags&MF_SHOOTABLE))return 0;
    const player_t &player=players[consoleplayer];const mobj_t &body=*player.mo;
    float gameLook=0;const float look=Game_LookPitch(&gameLook)?gameLook:pitch;
    if(body.x!=awarenessX||body.y!=awarenessY||body.z!=awarenessZ||body.angle!=awarenessAngle||
       player.viewz!=awarenessViewZ||player.bob!=awarenessBob||look!=awarenessLook) {
        updateFlashlightAwareness();
        if(!awarenessBeam.valid)return 0;
    }
    const float x=units(monster->x),y=units(monster->y),z=units(monster->z),height=units(monster->height);
    const float dx=x-awarenessBeam.origin[0],dy=y-awarenessBeam.origin[1];
    if(dx*dx+dy*dy>awarenessBeam.radius*awarenessBeam.radius)return 0;
    // The shader uses smoothstep(cone,.985,cosine) and linear range falloff.
    // Require at least 10% of the beam's peak attenuation.
    for(float part:{.25f,.55f,.85f}) {
        float dz=z+height*part-awarenessBeam.origin[2];
        float distance=std::sqrt(dx*dx+dy*dy+dz*dz);
        if(!(distance>.001f&&distance<awarenessBeam.radius))continue;
        float cosine=(dx*awarenessBeam.direction[0]+dy*awarenessBeam.direction[1]+dz*awarenessBeam.direction[2])/distance;
        float t=std::clamp((cosine-awarenessBeam.cone)/(.985f-awarenessBeam.cone),0.f,1.f);
        if((1.f-distance/awarenessBeam.radius)*t*t*(3.f-2.f*t)<.10f)continue;
        if(SV_Active()&&SV_TraceTagged(SVRay_Flashlight,awarenessBeam.origin[0],awarenessBeam.origin[1],awarenessBeam.origin[2],dx,dy,dz,nullptr,nullptr)<.999f)continue;
        // Reuse the engine BSP sight traversal for a one-unit target slice.
        mobj_t from{},to{};
        from.x=fixed_t(awarenessBeam.origin[0]*FRACUNIT);from.y=fixed_t(awarenessBeam.origin[1]*FRACUNIT);
        from.z=fixed_t(awarenessBeam.origin[2]*FRACUNIT);from.subsector=R_PointInSubsector(from.x,from.y);
        to.x=monster->x;to.y=monster->y;to.z=fixed_t((z+height*part-.5f)*FRACUNIT);to.height=FRACUNIT;to.subsector=monster->subsector;
        if(from.subsector&&from.subsector->sector&&P_CheckSight(&from,&to))return 1;
    }
    return 0;
}

// Fail closed while lighting is unavailable, being rebuilt, or disabled.
// This uses the last complete renderer light snapshot, not camera exposure.
static int abyssalDarkSite(int32_t x,int32_t y,int32_t z,int night) {
    if(!settings.accelerated||!settings.sun||!settings.bakedLights||!bakedLightsActive||
       levelSerial!=r_levelserial||!sunBaked||mapWidth<=0||mapHeight<=0||
       bakeMap.sectors.size()!=(size_t)numsectors||bakesPending())return -1;
    const auto *sub=R_PointInSubsector(x,y);if(!sub||!sub->sector)return -1;
    const auto *sector=sub->sector;
    if(sector->lightlevel>80)return 0;
    const float xx=units(x),yy=units(y),zz=units(z)+16.f;
    if(!night){if(activeCelestial!=CelestialSource::Sun||sunLevel<=0.f)return -1;
        if(sunVisibilityAt(xx,yy,zz,sector)>.01f)return 0;}
    const auto light=bakedLightAt(xx,yy,zz,sector);
    if(*std::max_element(light.begin(),light.end())>.08f)return 0;
    for(unsigned i=0;i<std::min(flashes.count,maxLights);++i)
        if(flashAt(xx,yy,zz,flashes.lights[i])>.025f)return 0;
    return 1;
}
void applySettings() {
    resetWeaponKick();resetKineticImpacts();
    const bool wcfOn=settings.accelerated&&settings.wcfEnabled&&Game_WadKind()==DOOM_WAD_DOOM;
    uint32_t wcfConfigured=0;
    if(wcfOn)for(unsigned id=1;id<32;++id)if(settings.wcfModules[id]&&P_WcfDefinition(id))wcfConfigured|=UINT32_C(1)<<id;
    P_WcfPickupChance(int(std::lround(settings.wcfPickupChance)));
    P_WcfBackpackChance(int(std::lround(settings.wcfBackpackChance)));
    P_WcfConfigure(wcfOn,wcfConfigured?wcfAssetMask()&wcfConfigured:0);
    P_ArcWireFlightConfigure(settings.arcWireFlightDisruption);
    R_WcfWeaponSound=[](const char*logical)->int{
        return settings.fluidSounds&&ModSounds_Has(logical)&&I_StartNamedSound(logical,snd_SfxVolume,128,128,64)>0;
    };
    P_DropItemsScanner(settings.dropItemsScanner);
    P_DropItemsConfigure(settings.abyssalCreatures&&settings.dropItems&&Game_WadKind()==DOOM_WAD_DOOM,
        int(std::lround(settings.dropCommon)),int(std::lround(settings.dropRare)),int(std::lround(settings.dropUnique)),int(std::lround(settings.dropLegendary)),
        int(std::lround(settings.dropBullets)),int(std::lround(settings.dropShells)),int(std::lround(settings.dropRockets)),int(std::lround(settings.dropCells)),
        int(std::lround(settings.dropBerserk)),int(std::lround(settings.dropMega)),settings.dropItemsInfighting);
    P_AbyssalConfigure(settings.abyssalCreatures&&Game_WadKind()==DOOM_WAD_DOOM,
        settings.abyssalDarkSoul?int(std::lround(settings.abyssalSpawnChance)):0,settings.abyssalActiveLimit,
        (settings.abyssalPredation?ABYSSAL_PREDATION:0)|(settings.abyssalFire?ABYSSAL_CONTACT_FIRE:0)|
        (settings.abyssalImmunity?ABYSSAL_EXPLOSIVE_IMMUNITY:0));
    P_AbyssalGhoulConfigure(settings.ghoulEnabled,M_CheckParm((char*)"-forceghoul")?1000:int(std::lround(settings.ghoulChance*10.f)),
        int(std::lround(settings.ghoulHealthMultiplier*100.f)),(settings.ghoulRaise?ABYSSAL_MASS_RESURRECTION:0)|
        (settings.ghoulSummon?ABYSSAL_PORTAL_SUMMONING:0)|ABYSSAL_PITCH_TRAIL,
        int(std::lround(settings.ghoulRaiseSeconds)),int(std::lround(settings.ghoulSummonSeconds)));
    P_AbyssalBloodyConfigure(settings.bloodySoulEnabled&&settings.accelerated,
        M_CheckParm((char*)"-forcebloodysoul")?100:int(std::lround(settings.bloodySoulChance)),settings.bloodySoulLimit,
        int(std::lround(settings.bloodySoulSpeed*100.f)),(settings.bloodySoulShot?ABYSSAL_CORRUPTED_SHOT:0)|
        (settings.bloodySoulBurn?ABYSSAL_CORRUPTED_BURN:0));
    P_AbyssalHellConfigure(settings.hellRevenantEnabled&&settings.accelerated,
        M_CheckParm((char*)"-forcehellrevenant")?1000:int(std::lround(settings.hellRevenantChance*10.f)),int(std::lround(settings.hellRevenantHealth*100.f)),
        settings.hellRevenantFury,int(std::lround(settings.hellRevenantRadius)),int(std::lround(settings.hellRevenantFurySpeed*100.f)));
    P_AbyssalMarineConfigure(settings.demonMarineEnabled&&settings.accelerated,
        M_CheckParm((char*)"-forcedemonmarine")?100:int(std::lround(settings.demonMarineChance)),settings.demonMarineLimit,
        int(std::lround(settings.demonMarineHealth)),int(std::lround(settings.demonMarineRain)));
    const bool moduleRenderer=settings.accelerated&&Game_WadKind()==DOOM_WAD_DOOM;
    P_AbyssalDarkSite=moduleRenderer?abyssalDarkSite:nullptr;
    P_AbyssalAzazelConfigure(settings.azazelNightOnly,settings.azazelExplosiveResistance);
    P_AbyssalModulesConfigure(moduleRenderer?monsterModuleAssetMask():0,
        settings.abaddonEnabled?(M_CheckParm((char*)"-forceabaddon")?100:int(std::lround(settings.abaddonChance))):0,
        settings.azazelEnabled?(M_CheckParm((char*)"-forceazazel")?100:int(std::lround(settings.azazelChance))):0);
    P_AbyssalModuleChance(ABYSSAL_BLOOD_GHOST,settings.bloodGhostEnabled?(M_CheckParm((char*)"-forcebloodghost")?100:int(std::lround(settings.bloodGhostChance))):0);
    P_AbyssalModuleChance(ABYSSAL_CARRIONNETTE,settings.carrionnetteEnabled?(M_CheckParm((char*)"-forcecarrionnette")?100:int(std::lround(settings.carrionnetteChance))):0);
    P_AbyssalModuleChance(ABYSSAL_IMPTRITE,settings.impTriteEnabled?(M_CheckParm((char*)"-forceimptrite")?100:int(std::lround(settings.impTriteChance))):0);
    P_AbyssalModuleChance(ABYSSAL_BLOT,settings.blotEnabled?(M_CheckParm((char*)"-forceblot")?100:int(std::lround(settings.blotChance))):0);
    P_AbyssalModuleChance(ABYSSAL_FLESHWIZARD,settings.fleshWizardEnabled?(M_CheckParm((char*)"-forcefleshwizard")?100:int(std::lround(settings.fleshWizardChance))):0);
    P_AbyssalModuleChance(ABYSSAL_SLIMEWORM,settings.slimeWormEnabled?(M_CheckParm((char*)"-forceslimeworm")?100:int(std::lround(settings.slimeWormChance))):0);
    P_AbyssalModuleChance(ABYSSAL_SMALLRAT,settings.smallRatEnabled?(M_CheckParm((char*)"-forcesmallrat")?100:int(std::lround(settings.smallRatChance))):0);
    if(!settings.accelerated){P_AbyssalNight(0);P_AbyssalRain(0);}
    refreshBloodArtwork();
    R_ConfirmedImpact=settings.accelerated&&settings.kineticFeedback?kineticContact:nullptr;
    R_VisorImpact=settings.accelerated&&settings.immersiveVisor&&settings.visorBlood?visorImpact:nullptr;
    HU_CenterMessages=+[]()->int{return visorMessagesVisible();};
    P_InventoryConfigure(settings.accelerated&&settings.equipmentInventory&&Game_WadKind()==DOOM_WAD_DOOM,
        equipmentAdaptive(),settings.equipmentSpectral);
    if(!settings.immersiveVisor)visorFilm={};
    if(!settings.accelerated||!settings.blood||!advancedGoreMode(settings)||!settings.goreFragments)clearGiblets();
    if(!settings.accelerated||!settings.greenImpactFire)resetGreenImpactFire();
    if(!settings.accelerated||!settings.fireballWallMelt||settings.fireballWallMeltIntensity<=0.f)clearThermalWallMelts();
    R_BeforeLevelReset=+[]{
        visorFilm={};lastCorruptionSerial=0;P_InventoryClearInput();
        clearMistTopology();resetTerror();stopRelight();resetReactiveDecorations();resetHellfire();clearHellfireBodyMelts();resetRainWeather();wearShutdown();glassShutdown();
        resetVileEffects();resetRevenantSouls();resetWallAmbience();clearPendingFatalHeadshots();
        sprayShutdown();resetFootprints();
    };
    if(!settings.windowGlass)suspendWindowGlass();
    if(!settings.accelerated||!settings.episodeAtmosphere)resetHellfire();
    if(!settings.accelerated) {
        if(reactiveLampBakeModified())lightBakeKey=-1;
        stopRelight();
    }
    fitGame(settings);
    R_ReactiveDecorationShot=settings.accelerated&&settings.reactiveDecorations?reactiveDecorationShot:nullptr;
    R_ReactiveDecorationBlast=settings.accelerated&&settings.reactiveDecorations?reactiveDecorationBlast:nullptr;
    R_ReactiveDecorationProjectile=settings.accelerated&&settings.reactiveDecorations&&
        settings.destructibleOrganicDecorations?reactiveDecorationProjectile:nullptr;
    applyFootprintSettings();
#ifdef DOOM_BOOM_SECTORS
    R_PlayerTeleported=settings.accelerated&&settings.environmentalFootprints?cancelEnvironmentalFootstep:nullptr;
#endif
    if(!ragdollDeathsEnabled(settings))ragdollsShutdown();
    if(!settings.fatalHeadshotEffects||!ragdollDeathsEnabled(settings))clearPendingFatalHeadshots();
    if(!settings.fatalHeadshotEffects||!ragdollDeathsEnabled(settings)||!settings.blood||!settings.bloodSpray)clearFatalHeadSpray();
    ED_ValidateConfig(&settings.encounter);ED_Configure(&settings.encounter);
    P_AcidConfigure(settings.corrosiveBarrels);
    P_HazardConfigure(settings.monsterEnvironmentDamage,settings.monsterHazardAvoidance,settings.acidCorpseDissolution);
    if(!settings.accelerated||!settings.corrosiveBarrels||!settings.acidSplatters)clearAcidVisuals();
    P_AcidVisualBurst=settings.accelerated?emitAcidBurst:nullptr;
    P_AcidVisualCoat=settings.accelerated?coatAcidActor:nullptr;
    P_AcidVisualForget=forgetAcidActor;P_AcidVisualClear=clearAcidVisuals;
    P_IncendiaryConfigure(settings.incendiaryBarrels);
    p_breakablewalls=settings.breakableWalls&&!netgame;
    p_throughwalls=settings.throughWalls;
    p_breachdoors=settings.breakableWalls&&settings.breachDoors;
    p_deeperdig=settings.deeperDig;
    p_monster_surface_damage=settings.monsterSurfaceDamage;
    p_player_surface_damage=settings.playerSurfaceDamage;
    p_wall_damage=std::clamp(settings.wallDamage,100,500);
    sv_chain_collapses=settings.chainCollapses;sv_hanging_fragments=settings.hangingFragments;sv_collapse_size=settings.collapseSize;
    if(p_fluidweapons!=settings.fluidWeapons||p_fluidmonsters!=settings.fluidMonsters) {
        P_FluidReset();resetWeaponPositions();
    }
    p_fluidweapons=settings.fluidWeapons;p_fluidmonsters=settings.fluidMonsters;
    p_persistentpursuit=settings.persistentPursuit;
    p_monsterpatrols=settings.monsterPatrols;
    P_SetImpFireballAvoidance(settings.impFireballAvoidance);
    P_SetAggressiveAI(settings.aggressiveAI);
    P_SetAdvancedTactics(settings.advancedTactics);
    I_SetFluidSoundAddon(settings.fluidSounds);
    I_SetNearMissSounds(settings.nearMissSounds);
    p_fluidfastpistol=settings.fluidFastPistol;
    p_boostchaingun=settings.boostChaingun;
    P_SetMonsterWeaponDrops(settings.monsterWeaponDrops);
    P_SetHealthRecovery(settings.healthRecovery);
    g_death_load_last_save=settings.deathLoadLastSave;
    g_map_autosave=settings.mapAutosave;
    p_noticecombat=settings.combatNotices;
    if(gameWindow&&bool(SDL_GetWindowFlags(gameWindow)&SDL_WINDOW_FULLSCREEN)!=bool(settings.fullscreen))
        SDL_SetWindowFullscreen(gameWindow,settings.fullscreen!=0);
    R_AcceleratedView=settings.accelerated?acceleratedView:nullptr;
    // Both old modern IDs migrate to the single approved presentation.
    if(settings.hudStyle==2)settings.hudStyle=1;
    if(settings.hudFace==2)settings.hudFace=1;
    r_modernhud=unifiedHudSelected()||speedrunOnlyHud(settings);
    st_helmet_style=settings.helmetFace;
    P_PeekOriginHook=I_Render3DPeekOrigin;
    R_BeforeTic=settings.accelerated?beforeTic:nullptr;
    const bool dynamicTerror=settings.accelerated&&doom_terror::dynamicMode(settings.chromaticAberration)&&
        doom_terror::intensityGain(settings.chromaticAberrationIntensity)>0.f;
    if(!dynamicTerror)resetTerror();
    if(!settings.chromaticDamageResponse)terrorState.damage={};
    if(!settings.chromaticLowHealth)terrorState.lowHealth={};
    if(!settings.chromaticTerrorPulse)resetTerrorPulse();
    R_PlayerTerrorDamage=dynamicTerror&&settings.chromaticDamageResponse?playerTerrorDamage:nullptr;
    awarenessBeam={};R_UpdateFlashlightAwareness=settings.accelerated&&settings.flashlightMonsterAwareness?updateFlashlightAwareness:nullptr;
    R_FlashlightIlluminates=settings.accelerated&&settings.flashlightMonsterAwareness?flashlightIlluminates:nullptr;
    R_WheelSlowMotion=+[]()->int{return wheelState.active;};
    R_MuzzleFlash=settings.accelerated?fluidWeaponShot:nullptr;
    R_WeaponAttack=settings.accelerated?fluidWeaponAttack:nullptr;
    R_SawHit=settings.accelerated?fluidSawHit:nullptr;
    R_WeaponAux=settings.accelerated&&P_FluidWeaponsEnabled()?fluidWeaponAux:nullptr;
    settings.fluidPlasmaAssets=fluidPlasmaAssetsAvailable();
    const bool plasmaWasEnabled=p_fluid_plasma&&p_fluid_plasma_assets;
    p_fluid_plasma_assets=settings.accelerated&&settings.fluidPlasmaAssets;
    p_fluid_plasma=settings.fluidPlasma;
    p_fluid_plasma_profile=settings.fluidPlasmaProfile;
    p_fluid_plasma_hud=settings.fluidPlasmaHud;
    p_fluid_plasma_fx=settings.fluidPlasmaFx;
    p_fluid_plasma_sound=settings.fluidPlasmaSound&&settings.fluidSounds;
    p_fluid_plasma_pixels=settings.fluidPlasmaPixels;
    key_plasma_profile=settings.plasmaProfileKey==SDL_SCANCODE_R ? 0 : settings.plasmaProfileKey;
    if (!P_FluidPlasmaEnabled()) {
        P_FluidPlasmaCancel(&players[consoleplayer]);
        if (plasmaWasEnabled) P_FluidPlasmaClearStatuses();
    }
    R_FluidPlasmaPresentation=p_fluid_plasma_assets&&p_fluid_plasma?updateFluidPlasmaPresentation:nullptr;
    if (!R_FluidPlasmaPresentation) updateFluidPlasmaPresentation(nullptr);

    settings.fluidAmmoAssets=fluidAmmoAssetsAvailable();
    p_fluid_ammo_assets=settings.accelerated&&settings.fluidAmmoAssets;
    p_fluid_ammunition=settings.fluidAmmunition;
    p_fluid_ammo_hud=settings.fluidAmmoHud;
    p_fluid_ammo_notices=settings.fluidAmmoNotices;
    p_fluid_ammo_artwork=settings.fluidAmmoArtwork;
    p_fluid_ammo_sound=settings.fluidAmmoSound && settings.fluidSounds;
    p_fluid_slug_chance=std::clamp(int(std::lround(settings.fluidSlugChance)),0,25);
    p_bolo_enabled=settings.boloEnabled;
    p_bolo_capacity=std::clamp(int(std::lround(settings.boloCapacity)),4,24);
    p_bolo_chance=std::clamp(int(std::lround(settings.boloChance)),0,25);
    p_bolo_artwork=settings.boloArtwork;p_bolo_bleeding=settings.boloBleeding;
    p_hellfire_enabled=settings.hellfireEnabled&&fluidHellfireAssetsAvailable();
    p_hellfire_drop=settings.hellfireDrop;
    p_hellfire_capacity=std::clamp(int(std::lround(settings.hellfireCapacity)),4,24);
    p_hellfire_chance=std::clamp(int(std::lround(settings.hellfireChance)),0,25);
    p_hellfire_burn=std::clamp(int(std::lround(settings.hellfireBurn)),1,8);
    p_hellfire_blind=settings.hellfireBlind;
    p_hellfire_blind_tics=std::clamp(int(std::lround(settings.hellfireBlindDuration*TICRATE)),18,4*TICRATE);
    p_hellfire_visuals=settings.hellfireVisuals;p_hellfire_char=settings.hellfireChar;
    if(!P_FluidAmmoEnabled()){
        P_FluidAmmoLevelChanged();
        updateFluidAmmoPresentation(&players[consoleplayer]);
    }
    R_FluidAmmoPresentation=p_fluid_ammo_assets&&p_fluid_ammunition?updateFluidAmmoPresentation:nullptr;
    p_destructibledoors=settings.breakableWalls&&settings.doorBlowout;
    p_keyarena=settings.keyArena;p_arenaradius=settings.arenaRadius;p_monsterrecovery=settings.monsterRecovery;
      P_SwarmConfigure(settings.monsterHibernation,settings.swarmDebug);
    P_SetAmbushSightReuse(settings.ambushSightReuse);
    P_SetEnhancedInvisibility(settings.enhancedInvisibility);
    P_SmartAIConfigure(settings.monsterSightRange,settings.adaptiveSightProcessing,settings.largeMapAttackGroups);
    R_ArenaAnnouncement=[](int safe){I_StartNamedSound(safe?"DuctTape/ArenaSafe":"DuctTape/ArenaUnsafe",snd_SfxVolume,128,128,100);};
    p_keydoorshield=settings.breakableWalls&&settings.keyDoorShield;p_switchdoorshield=settings.breakableWalls&&settings.switchDoorShield;
    R_DoorRocketImpact=settings.accelerated?rocketDoorImpact:nullptr;
    R_RocketImpact=settings.accelerated?fluidProjectileImpact:nullptr;
    R_BFGHit=settings.accelerated?fluidBFGHit:nullptr;
    R_DoorMotion=settings.accelerated?doorMotion:nullptr;
    R_CraterCrumble=settings.accelerated?craterCrumble:nullptr;
    R_SurfaceChip=settings.accelerated?surfaceChip:nullptr;
    R_RubbleImpact=settings.accelerated?rubbleImpact:nullptr;
    R_SolidBulletImpact=settings.accelerated?solidBulletImpact:nullptr;
    R_DoorDamage=settings.accelerated?doorDamage:nullptr;
    R_WallImpact=settings.accelerated?wallImpact:nullptr;
    R_HellfireWallImpact=settings.accelerated?hellfireWallImpact:nullptr;
    R_HellfireBodyImpact=settings.accelerated?hellfireBodyImpact:nullptr;
    R_DamageHit=settings.accelerated?bodyDamaged:nullptr;
    R_BloodHit=settings.accelerated?bloodHit:nullptr;
    R_GoreHit=settings.accelerated?goreAfterHit:nullptr;
    R_GoreShotEnd=settings.accelerated?goreFinishShot:nullptr;
    R_ArcWireGib=settings.accelerated?arcWireGibBurst:nullptr;
    R_GoreForget=+[](const mobj_t *thing,int event) {
        if(event==GORE_ACTOR_REMOVED||event==GORE_ACTOR_RENEWED){reactiveDecorationForget(thing);forgetHellfireBodyMelt(thing);}
        corpseLifecycleEvent(thing,event);
    };
    P_GoreBlast=settings.accelerated?goreBlast:nullptr;
    R_VileHurt=vileEffectsEnabled()?vileHurt:nullptr;
    R_RevenantDeath=settings.accelerated&&settings.revenantSoulRelease?revenantDeath:nullptr;
    if(!R_RevenantDeath)resetRevenantSouls();
    R_VileImpact=vileEffectsEnabled()?vileImpact:nullptr;
    if(!vileEffectsEnabled())resetVileEffects();
    P_WeakpointConfigure(settings.accelerated&&settings.enhancedWeakPoints,settings.weaponVulnerabilities,settings.accelerated&&settings.localizedInjuries);
    P_WeakpointConfigureExtras(settings.monsterBleeding&&(settings.accelerated||settings.weaponVulnerabilities),settings.accelerated&&settings.headshotFrenzy);
    P_WeakpointConfigureEyes(settings.accelerated&&settings.eyeInjuries);
    P_CombatConfigureDot(settings.accelerated&&settings.elementalDot);
    P_HudConfigure(settings.accelerated&&settings.combatMessages&&!speedrunOnlyHud(settings));
    P_HudConfigureAmmo(((R_FluidAmmoPresentation&&p_fluid_ammo_notices)||
        (R_FluidPlasmaPresentation&&p_fluid_plasma_hud))&&!speedrunOnlyHud(settings));
    P_SevereBloodTint=settings.accelerated?monsterBloodTint:nullptr;
    P_FatalHeadshotVisual=settings.fatalHeadshotEffects&&ragdollDeathsEnabled(settings)?captureFatalHeadshot:nullptr;
    P_SevereBloodBurst=settings.accelerated?severeBloodBurst:nullptr;
    P_SevereBloodOwner=settings.accelerated&&settings.severeBloodspill?ensureBloodLifetime:nullptr;
    P_CombatConfigure(settings.accelerated&&settings.elementalCombatFX,settings.accelerated&&settings.advancedMonsterReactions);
    P_CombatVisual=settings.accelerated?combatElemental:nullptr;
    R_FluidIonArc=settings.accelerated?fluidIonArc:nullptr;
    P_WeakpointConfigureFeeding(settings.accelerated&&settings.monsterFeeding);
    P_WeakpointDecorationFood=settings.accelerated&&settings.monsterFeeding&&settings.organicDecorationFeeding?
        +[](const mobj_t *food)->int{return food&&reactiveDecorationFood(*food);}:nullptr;
    P_WeakpointImpact=settings.accelerated?combatImpact:nullptr;
    P_WeakpointBleedVisual=settings.accelerated?combatBleed:nullptr;
    P_WeakpointBulletLocate=settings.accelerated?cosmeticBulletLocate:nullptr;
    P_CriticalBegin=settings.accelerated?criticalBegin:nullptr;
    P_CriticalThing=settings.accelerated?criticalThing:nullptr;
    prepareCriticalSurface=criticalSurface;criticalVoxelModel=voxelMonster;
    P_WeakpointLocate=settings.accelerated?weakpointLocate:nullptr;
    P_WeakpointTargetAllowed=+[](const mobj_t *target)->int{return settings.accelerated&&!voxelMonster(*target);};
    R_DamageHit=settings.accelerated?bodyDamaged:nullptr;
    R_PlaneImpact=settings.accelerated?planeImpact:nullptr;
    R_ShotPassed=settings.accelerated?glassShot:nullptr;
    R_GlassProjectile=settings.accelerated?glassProjectile:nullptr;
    R_GlassArc=settings.accelerated?glassArc:nullptr;
    R_GlassSave=glassSave;R_GlassLoad=glassLoad;
    freeaim=settings.accelerated&&settings.look;
    classicaim=settings.classicAim!=0;
    quickconfirm=settings.quickConfirm!=0;
    if(!settings.accelerated) clearFlashPulses();
    r_uncapped=settings.accelerated;
    if(!settings.look) pitch=0;
    R_SetViewSize(10,0);
    I_SetSoundOptions(settings.roomAcoustics,settings.reverbAmount,settings.muffleWalls,settings.muffleDistance,settings.naturalFalloff);
    I_SetSfxPlayback(settings.sfxResampling,settings.sfxTreble);
    I_SetMadeSounds(settings.madeImpacts,settings.glassSound,settings.ambience,settings.ambienceAmount,settings.footsteps);
    I_AmbienceDynamicWind(settings.dynamicWindAmbience);
    I_LivingAcoustics(settings.livingAcoustics?((settings.livingCavern!=0)|((settings.livingOrganic!=0)<<1)|((settings.livingInfernal!=0)<<2)|((settings.livingRadioactive!=0)<<3)|((settings.livingElectrical!=0)<<4)):0,settings.livingAcousticsVolume);
    I_SetAlternativeComputerSounds(settings.alternativeComputerSounds);
    I_SetAtmosphereExtras(settings.hiddenMachinery,settings.adjacentReverb);
    I_AmbienceShowGlass(settings.accelerated&&settings.windowGlass);
    I_SetMusicDevice(settings.musicDevice);
    // The authored episode's mood is baked into the sun, lamps, bounce and
    // sky light (levelMood): switching it re-bakes them all.
    static int bakedAuthored=-1;
    if(bakedAuthored>=0&&bakedAuthored!=settings.authored) {sunBaked=false;lightBakeKey=-1;bounceKey=-1;ambientKey=-1;flowKey=-1;}
    bakedAuthored=settings.authored;
    // These options change the direction or radiance of the single baked
    // celestial source. Invalidate dependents even if daylight is OFF.
    static std::array<int,7> previousCelestial={-1,-1,-1,-1,-1,-1,-1};
    static float previousEclipseGain=1.f;
    const bool eclipseSettings=settings.hellBloodEclipse||settings.atmosphericClock;
    const int eclipsePresentation=eclipseSettings?std::clamp(settings.eclipsePresentation,0,2):0;
    const float eclipseGain=eclipsePresentation?std::clamp(settings.eclipseWorldIntensity,.5f,1.5f):1.f;
    const std::array<int,7> requestedCelestial={settings.moonlight,settings.hellBloodEclipse,
        (settings.hellBloodEclipse||settings.doom2SkyVariant||settings.atmosphericClock)?settings.immersiveSky:0,
        settings.doom2SkyVariant,(settings.doom2SkyVariant||settings.atmosphericClock)?settings.doom2DeepSky:0,
        settings.atmosphericClock!=0,eclipsePresentation};
    if(previousCelestial[0]>=0&&(previousCelestial!=requestedCelestial||previousEclipseGain!=eclipseGain)) {
        sunBaked=false;lightBakeKey=-1;bounceKey=-1;
        invalidateSunActorVisibility();
    }
    previousCelestial=requestedCelestial;
    previousEclipseGain=eclipseGain;
}
// Map THINGS are loaded before I_InitGraphics. Read only persisted settings;
// GPU/renderer initialization remains in sceneInit.
static void earlyDirectorSettings(){
 static bool loaded=false;if(loaded)return;loaded=true;
 int arg=M_CheckParm((char*)"-graphics");if(arg&&arg+1<myargc)graphicsConfig=myargv[arg+1];
 loadSettings();P_AcidConfigure(settings.corrosiveBarrels);ED_ValidateConfig(&settings.encounter);ED_Configure(&settings.encounter);
 // Honor saved performance preferences before the initial map thinkers.
 P_SwarmConfigure(settings.monsterHibernation,settings.swarmDebug);
 P_SmartAIConfigure(settings.monsterSightRange,settings.adaptiveSightProcessing,settings.largeMapAttackGroups);
 P_SetAmbushSightReuse(settings.ambushSightReuse||M_CheckParm((char*)"-ambushsightreuse"));
 P_IncendiaryConfigure(settings.incendiaryBarrels);
 P_HazardConfigure(settings.monsterEnvironmentDamage,settings.monsterHazardAvoidance,settings.acidCorpseDissolution);
}
struct DirectorStartupSettings {DirectorStartupSettings(){ED_StartupSettings=earlyDirectorSettings;}};
static DirectorStartupSettings directorStartupSettings;
void sceneInit(SDL_Window *window) {
    gameWindow=window;
    int config=M_CheckParm((char*)"-graphics");
    if(config&&config+1<myargc)graphicsConfig=myargv[config+1];
    loadSettings();if(M_CheckParm((char*)"-classic"))settings.accelerated=0;
    ED_ValidateConfig(&settings.encounter);ED_Configure(&settings.encounter);
    P_AcidConfigure(settings.corrosiveBarrels);
    P_HazardConfigure(settings.monsterEnvironmentDamage,settings.monsterHazardAvoidance,settings.acidCorpseDissolution);
    P_IncendiaryConfigure(settings.incendiaryBarrels);
    if(M_CheckParm((char*)"-ambushsightreuse"))settings.ambushSightReuse=1;
    P_SetAmbushSightReuse(settings.ambushSightReuse);
    P_SetEnhancedInvisibility(settings.enhancedInvisibility);
    P_SmartAIConfigure(settings.monsterSightRange,settings.adaptiveSightProcessing,settings.largeMapAttackGroups);
    if(M_CheckParm((char*)"-rendercheck"))settings.accelerated=1;
    int fov=M_CheckParm((char*)"-fov");if(fov&&fov+1<myargc)settings.fov=std::clamp((float)atof(myargv[fov+1]),60.0f,120.0f);
    flashlightOn=M_CheckParm((char*)"-flashlight")!=0&&Game_HasEffect(GAME_EFFECT_FLASHLIGHT);
    int tintOption=M_CheckParm((char*)"-flashlighttint");
    if(tintOption&&tintOption+1<myargc)
        settings.flashlightTintGain=std::clamp((float)atof(myargv[tintOption+1]),0.0f,2.0f);
    int fogOption=M_CheckParm((char*)"-fog");
    if(fogOption&&fogOption+1<myargc)settings.fog=atoi(myargv[fogOption+1])!=0;
    int paletteOption=M_CheckParm((char*)"-palette");
    if(paletteOption&&paletteOption+1<myargc)settings.palette=atoi(myargv[paletteOption+1])!=0;
}
static void clearLevelGeometry() {
    spriteFilteringShutdown();
    worldVisibilityShutdown();
    vertexSections.clear();batches.clear();shadowBatches.clear();mirrorBatches.clear();
    decalBatches.clear();effectBatches.clear();effectAddBatches.clear();particleVertices.clear();
    mistVertices.clear();skyVertices.clear();shaftVertices.clear();heatVertices.clear();
    translucentWorld.clear();transferredSkies.clear();rubbleEmissionVertices.clear();infernalEmissionVertices.clear();
}
void sceneShutdown() {
    HU_CenterMessages=nullptr;
    p_fluid_ammo_assets=0;
    R_FluidPlasmaPresentation=nullptr;
    P_FluidPlasmaLevelChanged();
    updateFluidPlasmaPresentation(nullptr);
    R_FluidAmmoPresentation=nullptr;
    P_FluidAmmoLevelChanged();
    R_PlayerTerrorDamage=nullptr;resetTerror();
    R_RevenantDeath=nullptr;resetRevenantSouls();
    R_VileHurt=nullptr;R_VileImpact=nullptr;resetVileEffects();
    P_WeakpointImpact=nullptr;P_WeakpointBleedVisual=nullptr;P_WeakpointBulletLocate=nullptr;P_WeakpointConfigureExtras(0,0);
    P_WeakpointConfigureFeeding(0);
    P_WeakpointConfigureEyes(0);
    P_CombatConfigureDot(0);P_HudConfigure(0);P_HudConfigureAmmo(0);P_CombatConfigure(0,0);P_CombatVisual=nullptr;R_FluidIonArc=nullptr;
    P_SevereBloodTint=nullptr;P_SevereBloodBurst=nullptr;P_SevereBloodOwner=nullptr;P_FatalHeadshotVisual=nullptr;
    P_WeakpointLocate=nullptr;P_WeakpointTargetAllowed=nullptr;P_WeakpointConfigure(0,0,0);
    P_CriticalBegin=nullptr;P_CriticalThing=nullptr;p_critical_trace=0;
    prepareCriticalSurface=nullptr;criticalVoxelModel=nullptr;
    arcadePodiumTexture.reset();arcade_podium_hires=0;
    arcadeRankTexture.reset();
    for(auto &texture:keyHandTextures)texture.reset();keyHandVisible=keyWeaponDrop=0;
    toastyTexture.reset();toastyVisible=0;romeroTexture.reset();romeroAge=-1;
    cancelRelight();
    R_ReactiveDecorationShot=nullptr;
    R_ReactiveDecorationBlast=nullptr;
    R_ReactiveDecorationProjectile=nullptr;
    P_WeakpointDecorationFood=nullptr;
    resetReactiveDecorations();
    P_AcidVisualBurst=nullptr;P_AcidVisualCoat=nullptr;P_AcidVisualForget=nullptr;P_AcidVisualClear=nullptr;
    awarenessBeam={};R_UpdateFlashlightAwareness=nullptr;R_FlashlightIlluminates=nullptr;
#ifdef DOOM_BOOM_SECTORS
    R_PlayerTeleported=nullptr;
#endif
    R_VisorImpact=nullptr;visorFilm={};P_InventoryConfigure(0,0,0);
    P_ArcWireFlightConfigure(0);P_WcfConfigure(0,0);R_WcfWeaponSound=nullptr;
    R_ConfirmedImpact=nullptr;resetWeaponKick();resetKineticImpacts();
    R_BeforeLevelReset=nullptr;R_AcceleratedView=nullptr;R_BeforeTic=nullptr;P_AbyssalDarkSite=nullptr;R_MuzzleFlash=nullptr;R_WallImpact=nullptr;R_HellfireWallImpact=nullptr;R_HellfireBodyImpact=nullptr;R_RocketImpact=nullptr;R_DoorRocketImpact=nullptr;R_BFGHit=nullptr;R_DoorMotion=nullptr;R_DoorDamage=nullptr;R_CraterCrumble=nullptr;R_SurfaceChip=nullptr;R_SolidBulletImpact=nullptr;R_RubbleImpact=nullptr;R_DamageHit=nullptr;R_BloodHit=nullptr;R_GoreHit=nullptr;R_GoreShotEnd=nullptr;R_ArcWireGib=nullptr;R_GoreForget=nullptr;R_PlaneImpact=nullptr;R_ShotPassed=nullptr;R_GlassProjectile=nullptr;R_GlassArc=nullptr;R_GlassSave=nullptr;R_GlassLoad=nullptr;r_uncapped=0;v_overlayactive=0;
    lightBlockers.clear();flashes={};oldThings.clear();oldHeights.clear();
    clearLevelGeometry();
    P_GoreBlast=nullptr;
    bodyMotionShutdown();
    imagesShutdown();mapShutdown();causticsShutdown();clearSurfaceLights();lightsShutdown();glassLightShutdown();exposureShutdown();
    bakeAtlasShutdown();sunShutdown();lightBakeShutdown();clearStaticGrid();indirectShutdown();
    rubbleEmissionVertices.clear();impactsShutdown();bloodShutdown();splashesShutdown();glassShutdown();shotLightsShutdown();
    resetCorpseLifetimes();
    weatherShutdown();wearShutdown();decorationAmbienceReset();resetWallAmbience();corpseDecayReset();
}
// A new level, or the first after shutdown: each part forgets the last
// level, then the map and what is built from it at level load.
static void startLevel() {
    fprintf(stderr,"3D reload: begin level %u\n",r_levelserial);fflush(stderr);
    loadingStage(LoadStage::Map);
    stopRelight();
    clearLevelGeometry();clearSurfaceLights();shotLightsShutdown();
    bakeAtlasNewLevel();sunNewLevel();lightBakeNewLevel();clearStaticGrid();indirectNewLevel();
    // No image from a previous level owns a permanent GPU allocation.
    // Active textures are uploaded lazily by the new map's preparation.
    glassLightShutdown(); // Drops Image pointers before their owners are reclaimed.
    bodyMotionShutdown(); // Includes wound/classification caches keyed by Image*.
    bloodShutdown();
    resetCorpseLifetimes();
    decorationAmbienceReset(); // Drop local flies/worms and their emitter state.
    resetWallAmbience();
    corpseDecayReset(); // Reset ages on level transition or save reload.
    monsterSkinReset(); // Variant counts and rejected-art identities are map-local.
    corpseDecayImageReset(); // Release/reset the bounded dry-sprite variant cache.
    monsterEyeInjuryReset();
    bakeMap={};
    images.clear();
    resetOpticalMasks();
    latchAdaptiveEmissive();
    oldThings.clear();oldHeights.clear();tickTime=0;
    resetWeaponPositions();resetWeaponKick();resetKineticImpacts();
    causticsShutdown(); // Release the previous level's map and reset lazy-build state.
    buildMap();
    // Anchor to the authored start in XY and the map datum in Z. These
    // stay fixed across camera movement, reflections and save reloads.
    const mapthing_t &skyStart=playerstarts[0];
    skyDepthOrigin={0.0f,0.0f,41.0f};
    if(!deathmatch&&skyStart.type==1)
        skyDepthOrigin={float(skyStart.x),float(skyStart.y),41.0f};
    if(gamemode==commercial)rainHeading(skyAtmosphereHeading[0],skyAtmosphereHeading[1]);
    prepareFalls();
    buildCaustics();
    buildShore();
    layoutBake();
    measureEmissionDensity();
    findDoors();
    prepareFalls();
    prepareRagdolls();
    levelSerial=r_levelserial;
    prepareGiblets();
    ::SV_PrewarmRays();
}
static bool levelPending() {return levelSerial!=r_levelserial||floors.empty();}
bool bakesPending() {
    return (settings.bakedLights&&lightBakeKey!=lightBakeInputs())||bounceBakePending()||
        ((settings.skyLight||settings.windowLight||settings.bakedAO)&&ambientKey!=bakeThingsKey)||(settings.lightFlow&&flowKey!=flowInputs())||(settings.sun&&!sunBaked);
}
bool loadPending() {return worldPending&&(levelPending()||settings.thingShadows!=bakeThingsKey||bakesPending());}
// What this frame builds and bakes, for the loading bar. A new level resets
// every bake, so each one switched on runs.
static void planStages(bool level) {
    const bool celestialPending=settings.sun&&(level||!sunBaked);
    bool lights=settings.bakedLights&&(level||celestialPending||lightBakeKey!=lightBakeInputs());
    planLoading(LoadStage::Map,level);planLoading(LoadStage::Textures,level);
    planLoading(LoadStage::Sun,celestialPending);
    planLoading(LoadStage::Lights,lights);
    planLoading(LoadStage::Grid,settings.bakedLights&&settings.gridSpriteLight&&(lights||staticSerial!=lightBakeSerial));
    planLoading(LoadStage::Bounce,settings.bounce&&(level||celestialPending||lights||bounceBakePending()));
    planLoading(LoadStage::Ambient,(settings.skyLight||settings.windowLight||settings.bakedAO)&&(level||ambientKey!=bakeThingsKey));
    planLoading(LoadStage::Flow,settings.lightFlow&&(level||flowKey!=flowInputs()));
}
// What frameMean's alpha tells surfaceLight about a texture's material:
// 0 DOOM's palette ramps (3, stone, for Game_MatteTexture), 1 ice
// (iceFlat); with Game_SurfaceGloss, 2 a sprite (judged by colour alone),
// else 3 + its game_surface; fabric (9) takes materialGloss's matte
// default. Worn plates (wornPlate) add 16.
static_assert(GAME_SURFACE_STONE==0&&GAME_SURFACE_METAL==1&&GAME_SURFACE_WOOD==2&&GAME_SURFACE_FLESH==3&&GAME_SURFACE_SOIL==4&&GAME_SURFACE_LIQUID==5&&GAME_SURFACE_FABRIC==6,
              "materialGloss in world/surface.glsl numbers the surfaces");
static float surfaceMaterial(int key,int pic,bool flat) {
    if(flat&&iceFlat(pic))return 1;
    static std::unordered_map<int,float> known;
    auto found=known.find(key);
    if(found!=known.end())return found->second;
    char name[9]={};
    if(key>=0)R_TextureName(key,name);
    else if(flat)memcpy(name,lumpinfo[firstflat+pic].name,8);
    float material=2;
    if(!Game_SurfaceGloss())material=name[0]&&Game_MatteTexture(name,flat)?3+(float)GAME_SURFACE_STONE:0;
    else if(key>=0)material=3+(float)Game_WallSurface(name);
    else if(flat)material=3+(float)Game_FlatSurface(name);
    return known[key]=material;
}
// Plain metal plates that use has worn (Game_WornPlate; world/wear.glsl plateGrime).
static bool wornPlate(int key,int pic,bool flat) {
    static std::unordered_map<int,bool> known;
    auto found=known.find(key);
    if(found!=known.end())return found->second;
    char name[9]={};
    if(key>=0)R_TextureName(key,name);
    else if(flat)memcpy(name,lumpinfo[firstflat+pic].name,8);
    return known[key]=name[0]&&Game_WornPlate(name,flat);
}
// The authored strips and falls share the pool's bloom range.
static bool poolWallGlow(int texture) {
    static std::unordered_map<int,bool> known;
    auto found=known.find(texture);
    if(found!=known.end())return found->second;
    char name[9];R_TextureName(texture,name);
    return known[texture]=doom_emissive_kind(name,false)==DOOM_EMISSIVE_SLIME||
           Game_AmbientWall(name)==AMBIENT_SLIMEFALL||strncmp(name,"LAVA",4)==0||
           strncmp(name,"BLAVA",5)==0||strncmp(name,"BFALL",5)==0;
}

// Visual-only classification: use the engine's existing animated-liquid policy.
// A fall must be an opaque animated wall from a known family, never a masked
// grate, ordinary rock, dripping gore decoration or translucent window.
static unsigned immersiveLiquidKind(int sourceKey,int pic,bool flat,int speed,
                                    bool opaque,bool translucent) {
    if(!opaque||translucent)return 0u;
    if(flat&&pic>=0&&pic<numflats) {
        char name[9]={};memcpy(name,lumpinfo[firstflat+pic].name,8);
        // Exact mud family only. Static terrain is allowed; never classify
        // SLIME13-16 or arbitrary soil as mud. No sector/gameplay changes.
        if(!strcmp(name,"MUD")||(!strncmp(name,"MUD",3)&&
            ((name[3]>='1'&&name[3]<='8'&&!name[4])||
             (name[3]=='0'&&name[4]>='1'&&name[4]<='8'&&!name[5]))))return LM_MUD;
    }
    if(speed<=0)return 0u;
    if(flat) {
        switch(liquidLook(pic)) {
        case LIQUID_LOOK_WATER:return LM_WATER;
        case LIQUID_LOOK_HOT:return LM_LAVA;
        case LIQUID_LOOK_BLOOD:return LM_BLOOD;
        case LIQUID_LOOK_THICK:return liquidBubbleMaterial(pic)==BubbleMaterial::Acid?LM_ACID:LM_SLIME;
        default:return 0u;
        }
    }
    if(sourceKey<0||sourceKey>=numtextures)return 0u;
    char name[9];R_TextureName(sourceKey,name);
    if(!strncmp(name,"WFALL",5))return LM_FALL|LM_WATER;
    if(!strncmp(name,"SFALL",5)||!strncmp(name,"SLADFAL",7))return LM_FALL|LM_SLIME;
    if(!strncmp(name,"BFALL",5)||!strncmp(name,"BLODGR",6))return LM_FALL|LM_BLOOD;
    if(!strncmp(name,"LAVAFL",6))return LM_FALL|LM_LAVA;
    return 0u;
}
// Binds a batch texture with its next animation frame and crossfade amount.
// The engine switches frames before leveltime++, so the phase uses leveltime-1.
SurfaceBinding surfaceBinding(int key) {
    Image &image=images.at(key);
    Image *next=&image;float blend=0;
    bool translucent=key>=0x20000000&&key<0x20000000+numtextures;
    int sourceKey=translucent?key-0x20000000:key;
    int pic=sourceKey>=0?sourceKey:-1-sourceKey-firstflat,nextPic=0;
    bool flat=key<0&&pic>=0&&pic<numflats;
    int speed=key>=0||flat?P_PicAnimationNext(key>=0,pic,&nextPic):0;
    if((key>=0||flat)&&leveltime>0) {
        if(speed>0) {
            Image &candidate=key>=0?wallImage(translucent?translucentWallImage(nextPic):nextPic):lumpImage(firstflat+nextPic,true);
            if(candidate.width==image.width&&candidate.height==image.height) {
                next=&candidate;blend=((leveltime-1)%speed+renderFraction)/speed;
            }
        }
    }
    SurfaceBinding binding={&image,next,blend};
    // frameMean.a is an exact small integer: base material in bits 0-3,
    // worn plates in bit 4, Living Surface profile in bits 5-8, wall eyes in bit 9,
    // procedural bubble material in bits 10-11, immersive liquid kind in 12-15.
    unsigned metadata=(unsigned)std::lround(surfaceMaterial(sourceKey,pic,flat));
    if(settings.wornPlates&&wornPlate(sourceKey,pic,flat)) metadata|=16u;
    float floor=flat?liquidDetailFloor(pic):0;
    binding.poolBloom=floor==1.f||(sourceKey>=0&&sourceKey<numtextures&&poolWallGlow(sourceKey));
    // Liquid averages own RGB when present. A crossfade between different
    // artwork regions keeps its original shading.
    if(settings.livingSurfaces&&floor==0&&image.livingProfile!=LS_NONE&&image.livingProfile!=LS_SKY&&
       image.livingProfile==next->livingProfile&&image.livingVariant==next->livingVariant&&
       image.livingBounds==next->livingBounds) {
        metadata|=image.livingProfile<<5u;
        for(int axis=0;axis<3;++axis)binding.frameMean[axis]=(float)image.livingBounds[axis];
        binding.cycleMean[0]=(float)image.livingBounds[3];
        binding.cycleMean[1]=(float)image.livingVariant;
    }
    if(image.wallEyes)metadata|=LS_WALL_EYE_MAP;
    const bool fixedSkull=image.livingProfile==LS_SKULL_SWITCH&&image.livingVariant!=4;
    const bool chainedBaron=settings.textureChainedBaron&&image.livingProfile==LS_PINNED_BODY&&
                            image.livingVariant==LS_BARON_VARIANT;
    if(next==&image&&settings.livingSurfaces&&
       (chainedBaron||fixedSkull||(image.wallEyes&&(settings.textureSkullEyes||settings.textureReactiveEyes)))) {
        const player_t &viewer=players[consoleplayer];
        if(const mobj_t *player=viewer.mo)
            binding.wallEyeViewer={units(player->x),units(player->y),units(viewer.viewz),1};
    }
    if(settings.liquidMaterialQuality>0)
        metadata|=immersiveLiquidKind(sourceKey,pic,flat,speed,image.opaque&&next->opaque,translucent)<<LM_KIND_SHIFT;
    binding.frameMean[3]=(float)metadata;
    static unsigned meanLevel=~0u;
    static std::unordered_map<int,std::array<float,3>> means;
    if(meanLevel!=r_levelserial){means.clear();meanLevel=r_levelserial;}
    binding.cycleMean[3]=floor;
    if(floor>0&&floor<1) {
        // The frames' average at the crossfade, and the average over the
        // whole cycle, which stays put as the frames change.
        const auto &a=averageColor(image),&b=averageColor(*next);
        auto found=means.find(pic);
        if(found==means.end()) {
            std::array<float,3> cycle={};std::vector<int> frames;
            for(int at=pic,n=0;n<64;++n) {
                if(std::find(frames.begin(),frames.end(),at)!=frames.end())break;
                frames.push_back(at);
                const auto &mean=averageColor(lumpImage(firstflat+at,true));
                for(int c=0;c<3;++c)cycle[c]+=mean[c];
                int following;
                if(P_PicAnimationNext(false,at,&following)<=0)break;
                at=following;
            }
            for(float &c:cycle)c/=frames.size();
            for(int frame:frames)means[frame]=cycle;
            found=means.find(pic);
        }
        for(int c=0;c<3;++c) {
            binding.frameMean[c]=a[c]+(b[c]-a[c])*blend;
            binding.cycleMean[c]=found->second[c];
        }
    }
    return binding;
}
void screenQuad(std::vector<Vertex> &out,float x,float y,float w,float h,float u0,float v0,float u1,float v1,float light,unsigned mode) {
    quad(out,{x,y,0,u0,v0,light,mode},{x+w,y,0,u1,v0,light,mode},
        {x+w,y-h,0,u1,v1,light,mode},{x,y-h,0,u0,v1,light,mode});
}
// Profiling: this frame's lights, blockers and how many triangles they reach.
static void recordProfile() {
    I_Render3DFrameProfile &frame=profile.frame;
    frame.world=worldPending;frame.reflection=reflectionActive;frame.lights=(int)flashes.count;
    for(unsigned i=0;i<flashes.count;++i) {
        const Flash &f=flashes.lights[i];
        const mobj_t *source=lightSources[i];
        frame.light[i]={f.position[0],f.position[1],f.position[2],f.position[3],lightKinds[i],source?(int)source->type:-1,(int)f.count,0,lightSliceCost[i]};
        frame.blockers+=(int)f.count;
    }
    for(const auto &batch:batches) for(size_t n=0;n+2<batch.second.size();n+=3) {
        const unsigned *mask=batch.second[n].lightMask;
        ++frame.triangles;
        if(mask[0]|mask[1])++frame.litTriangles;
        for(unsigned i=0;i<flashes.count;++i) if(mask[i/32]&(1u<<(i%32))) {++frame.light[i].triangles;++frame.lightTriangles;}
    }
}
FrameView prepareFrame(int w,int h,performance::Frame *trace) {
    const bool spikes=M_CheckParm((char*)"-profilespikes")!=0;
    uint64_t diag=spikes||trace?SDL_GetTicksNS():0;double stages[6]={};
    auto stamp=[&](int n){
        if(!diag)return;
        const auto now=SDL_GetTicksNS();
        stages[n]=(now-diag)/1e6;
        if(trace)trace->preparation[n]=float(stages[n]);
        diag=now;
    };
    FrameView view={};Uniforms &camera=view.camera;
    kineticAimY=kineticPitch=0;
    if(!kineticViewAllowed()){resetWeaponKick();resetKineticImpacts();}
    // If caustics were disabled at map load, build them only when enabled.
    // The edge-strip-only pattern remains available for glowing liquid edges.
    if(worldPending)ensureCaustics();
    uint64_t prepareStart=profileStart();
    static unsigned profileSerial;
    if(profile.enabled) {profile.frame=I_Render3DFrameProfile{};profile.frame.serial=++profileSerial;pitch=0;}
    camera.projection[2]=1;camera.projection[3]=32768;
    camera.style[0]=settings.ps2Style&&worldPending;
    // Unused style components carry world-anchored bolt parameters without
    // changing the shared Camera layout or shader resource bindings.
    camera.style[1]=0;camera.style[2]=0;camera.style[3]=0;
    camera.effects[0]=settings.filter;camera.effects[1]=settings.retro;
    camera.texFilter[0]=settings.sharpSoftness;camera.texFilter[1]=settings.paletteMips&&settings.filter;
    // A carried torch's colormap (Game_Torch) becomes real light (lights.cpp).
    float torchFlame;
    camera.effects[2]=Game_Torch(&torchFlame)?0:players[displayplayer].fixedcolormap;
    if(worldPending&&equipmentViewAllowed()&&P_InventoryEnabled()) {
        int vision=P_InventoryVision(&players[displayplayer]);
        camera.equipmentVision[0]=float(vision);
        camera.equipmentVision[1]=equipmentAdaptive()?1.f:0.f;
        const auto &p=players[displayplayer];
        if(vision>0&&!p.powers[pw_invulnerability]) {
            if(!equipmentAdaptive())camera.effects[2]=1.f;
            else if(!p.powers[pw_infrared]&&camera.effects[2]==1.f)camera.effects[2]=0.f;
        }
    }
    camera.effects[3]=settings.spriteFilter;camera.materials[0]=settings.emissive;
    unsigned features=(settings.detail?FEATURE_SURFACE_DETAIL:0)|(settings.retroReflections?FEATURE_RETRO_REFLECTIONS:0)|
        (settings.caustics&&causticTexture?FEATURE_CAUSTICS:0)|(settings.texelLight?FEATURE_TEXEL_BAKE:0)|
        (settings.caustics&&settings.ceilingCaustics&&causticTexture?FEATURE_CEILING_CAUSTICS:0)|
        (settings.lightFlow&&flowKey>=0&&flowKey==flowInputs()?FEATURE_LIGHT_FLOW:0)|
        (settings.bakedAO&&ambientKey>=0&&ambientKey==bakeThingsKey?FEATURE_BAKED_OCCLUSION:0)|
        (settings.glossyScreens?FEATURE_GLOSSY_SCREENS:0)|(settings.causticsComputed?FEATURE_CAUSTICS_COMPUTED:0)|
        (settings.causticsGrow?FEATURE_CAUSTICS_GROW:0)|(settings.causticsAngle?FEATURE_CAUSTICS_ANGLE:0)|
        (settings.causticsSway?FEATURE_CAUSTICS_SWAY:0)|(settings.causticsSprites?FEATURE_CAUSTICS_SPRITES:0)|
        (settings.causticsShots?FEATURE_CAUSTICS_SHOTS:0)|(settings.dampShores&&shoreTexture?FEATURE_DAMP_SHORES:0)|
        (settings.detail&&settings.variedHighlights?FEATURE_VARIED_HIGHLIGHTS:0)|
        (settings.windowLight?FEATURE_WINDOW_LIGHT:0)|
        (settings.detail&&settings.unevenTiles?FEATURE_UNEVEN_TILES:0)|(settings.detail&&settings.unevenWalls?FEATURE_UNEVEN_WALLS:0)|
        (settings.classicFlashlight?FEATURE_CLASSIC_FLASHLIGHT:0)|(settings.stippledShadows?FEATURE_STIPPLED_SHADOWS:0)|
        (settings.glowEdges&&shoreTexture&&causticPattern?FEATURE_GLOW_EDGES:0)|
        (settings.windowStreaks?FEATURE_WINDOW_STREAKS:0)|(settings.liveReadouts?FEATURE_LIVE_READOUTS:0);
    camera.flashlightTint[3]=(float)features; // see shaders/feature_flags.h
    camera.map[0]=mapOrigin[0];camera.map[1]=mapOrigin[1];camera.map[2]=1/mapCell;
    unsigned mapFlags=settings.softLight&&seamTexture&&worldPending?WORLD_SOFT_LIGHT:0u;
    if(settings.livingSurfaces&&worldPending) {
        mapFlags|=LS_ENABLED|(settings.textureSkullEyes?LS_SKULL_DOTS:0u)|
            (settings.textureReactiveEyes?LS_REACTIVE_EYES:0u)|(settings.livingMorph?LS_MORPH:0u)|
            (settings.livingPulse?LS_PULSE:0u)|(settings.livingWetness?LS_WETNESS:0u)|
            (settings.textureChainedBaron?LS_CHAINED_BARON:0u)|
            ((unsigned)std::clamp(settings.livingIntensity,1,3)<<LS_INTENSITY_SHIFT);
    }
    if(worldPending&&settings.accelerated&&settings.liquidMaterialQuality>0) {
        mapFlags|=(unsigned)std::clamp(settings.liquidMaterialQuality,0,3)<<LM_QUALITY_SHIFT;
        mapFlags|=(unsigned)std::lround(std::clamp(settings.liquidMaterialMotion,0.f,1.f)*10.f)<<LM_MOTION_SHIFT;
        mapFlags|=(unsigned)std::lround(std::clamp(settings.liquidMaterialDepth,0.f,1.f)*10.f)<<LM_DEPTH_SHIFT;
    }
    camera.map[3]=(float)mapFlags;
    camera.materials[2]=settings.fog&&worldPending;
    camera.materials[3]=settings.palette&&worldPending;
    const bool opticalAllowed=settings.accelerated&&settings.emissive&&worldPending&&
        camera.effects[2]==0&&!I_Render3DSettingsOpen()&&
        !(profile.enabled&&(profile.skip&I_RENDER3D_SKIP_BLOOM));
    view.optical=makeOpticalPassPolicy(opticalAllowed,settings.opticalBloom,settings.opticalBloomIntensity,
        settings.opticalGlow&&!menuactive&&!automapactive,settings.opticalGlowIntensity);
    camera.materials[1]=float(view.optical.bloomMode);
    camera.fx[0]=1;
    camera.eye[3]=Game_WaterClarity();
    // The episode's mood: a dark outdoors dims its sky, a little less than the ground.
    camera.mood[0]=worldPending?1+(levelMood().outdoor-1)*0.85f:1;
    for(int c=0;c<3;++c)camera.mood[1+c]=worldPending?levelMood().skyTint[c]:1; // Its sky's tint.
    float uiWidth=std::min((float)w,h*4.0f/3),uiHeight=uiWidth*0.75f,uiX=(w-uiWidth)/2;
    float uiY=worldPending&&settings.widescreen?h-uiHeight:(h-uiHeight)/2;
    float worldX=uiX+uiWidth*viewwindowx/320,worldY=uiY+uiHeight*viewwindowy/200.0f;
    float worldW=uiWidth*scaledviewwidth/320,worldH=uiHeight*viewheight/200.0f;
    if(settings.widescreen&&scaledviewwidth==320)
    { worldX=0;worldY=0;worldW=w;worldH=h-uiHeight*(1-viewheight/200.0f); }
    float referenceAspect=(4.0f/3)*(scaledviewwidth/320.0f)/(viewheight/200.0f);
    camera.projection[1]=referenceAspect/tan(settings.fov*doomPi/360);
    if(wcfScopeViewAllowed())camera.projection[1]*=settings.wcfSniperZoom==6?6.f:4.f;
    camera.projection[0]=camera.projection[1]/(worldW/std::max(1.0f,worldH));
    camera.fx2[0]=worldH/200;
    float fraction=1;
    if(worldPending) {
        bool level=levelPending();
        const bool loading=loadingOnThisThread();
        if(loading)beginBakeCacheSession(level);
        if(level) {planStages(true);startLevel();}
        if(settings.atmosphericClock||settings.weather==3||cycleReference)refreshCycleReference();
        else cycleEnvironment=doom_cycle::Environment::Unknown;
        updateCycleFrame();
        // Seed dynamic map-entry weather before the first rendered frame.
        if(level&&settings.weather==3)watchWeather();
        syncBakeThings();
        if(!level)planStages(false);
        const int model=effectiveLightingModel(settings);
        static int previousLightingModel=doom_lighting_model::Enhanced;
        // Sector moves and fixture changes while static lights are off cannot
        // keep the old source-driven bake current for when it is re-enabled.
        if(!settings.bakedLights&&doom_lighting_model::sourceDriven(previousLightingModel))lightBakeKey=-1;
        previousLightingModel=model;
        if(loading)loadingLabel("Applying world lighting state");
        const uint64_t reconcileStart=loading?SDL_GetTicksNS():0;
        const uint64_t traceRelightStart=trace?SDL_GetTicksNS():0;
        relightMovingSectors();
        if(loading)recordBakeReconcile(reconcileStart);
        stamp(0);
        if(settings.sun&&!sunBaked) {
            bakeSun();
            lightBakeKey=-1;bounceKey=-1;
        }
        if(trace) {
            diag=SDL_GetTicksNS();
            trace->preparation[performance::Relight]=float((diag-traceRelightStart)/1e6);
        }
        bool sun=settings.sun&&sunLevel>0;
        // Keep authored sky art visible, but remove its daylight brightness
        // when the master solar source is disabled. Sky lightning is composited
        // after this mood multiplier and remains visible.
        const auto celestial=celestialProfile(activeCelestial,settings.eclipsePresentation,settings.eclipseWorldIntensity);
        if(!settings.sun)camera.mood[0]*=0.18f;
        else camera.mood[0]*=celestial.sky;
        if(cycleFrame.active) {
            // Remove authored permanent dawn darkness only for this stable
            // cycle reference; preserve the episode's palette and weather.
            camera.mood[0]=celestial.sky*cycleFrame.sky*
                (isEclipse(activeCelestial)?doom_cycle::hellPeakBoost:1.f);
            for(int c=0;c<3;++c)camera.mood[c+1]*=cycleFrame.tint[c];
        }
        if(dynamicWeatherAllowed()||cycleFrame.active)camera.mood[0]*=doom_cycle::weatherAmbient(atmosphericCloudCoverage());
        const float weatherSun=std::clamp(sunWeatherFactor,0.35f,1.0f);
        const float beamWeather=liveCelestialTransmission();
        // Cold Deimos air scatters the surviving direct light toward ice blue.
        // Keep eclipse chromaticity intact and leave local lightning independent.
        const auto celestialTint=liveCelestialTint();
        for(int c=0;c<3;++c)camera.sun[c]=sun?celestialTint[c]:0;
        // One runtime transmission drives world, sprite, material and sky
        // direct-sun terms. The underlying bake remains clear-weather data.
        camera.sun[3]=sun?sunLevel*beamWeather:0;
        camera.eclipseLight[0]=sun&&isEclipse(activeCelestial)?float(std::clamp(settings.eclipsePresentation,0,2)):0.f;
        camera.eclipseLight[1]=std::clamp(settings.eclipseScatterIntensity,0.f,2.f);
        camera.eclipseLight[2]=std::clamp(settings.eclipseCoronaIntensity,.25f,2.f);
        camera.eclipseLight[3]=settings.eclipseLivingCorona?1.f:0.f;
        camera.fx2[2]=sunYaw;camera.fx2[3]=sun&&settings.sunDisc?sunGlow*beamWeather:0;
        if(sun&&settings.sunDisc&&cycleFrame.active&&activeCelestial==CelestialSource::Sun&&settings.moonlight) {
            const auto disc=doom_cycle::discMix(cycleFrame.day,sunGlow,doom_cycle::lunarWeight(cycleFrame,cycleEnvironment,true));
            camera.fx2[3]=cycleFrame.energy>0.f?disc.gain*beamWeather/cycleFrame.energy:0.f;
        }
        // The two reserved equipmentVision components carry optical-only solar
        // strengths. Moon/eclipses and enhanced vision retain their old response.
        if(sun&&activeCelestial==CelestialSource::Sun&&camera.effects[2]==0.f&&camera.equipmentVision[0]==0.f) {
            const float solarShare=1.f-std::clamp(atmosphericMoonShare(),0.f,1.f);
            camera.equipmentVision[2]=settings.celestialGlare&&camera.fx2[3]>0.f&&solarShare>0.f?
                std::clamp(settings.solarDazzleIntensity*.01f,0.f,1.f):0.f;
            camera.equipmentVision[3]=settings.solarReflectedGlare?
                std::clamp(settings.solarReflectionIntensity*.01f,0.f,1.f)*solarShare:0.f;
        }
        // outdoor: weather-scaled shade/gain, sky color share, and canonical elevation.
        // A negative sky-share marks the master daylight switch OFF without
        // changing the shared Camera uniform or adding a descriptor.
        game_sun game;Game_Sun(&game);
        camera.outdoor[0]=sunShade*beamWeather;camera.outdoor[1]=sunGain*beamWeather;
        camera.outdoor[3]=sunDiscElevation;
        // Prepare the immutable frame's diffuse profile before CPU geometry
        // workers sample it. The visibility bake remains purely geometric.
        static int tintedSky=-1;static unsigned tintedLevel=~0u;
        static std::array<float,3> horizon{};
        if(skytexture!=tintedSky||tintedLevel!=r_levelserial) {
            skyTint=skyColor();horizon=skyHorizon();tintedSky=skytexture;tintedLevel=r_levelserial;
        }
        const Image &primarySky=wallImage(skytexture);
        const bool cloudyE1=gamemode!=commercial&&primarySky.skyArtwork==SkyArtwork::ColdMountains;
        const bool cloudyE4=gamemode!=commercial&&primarySky.skyArtwork==SkyArtwork::OrangeClouds;
        const bool brown=gamemode==commercial&&primarySky.skyArtwork==SkyArtwork::BrownClouds;
        const int brownVariant=brownSkyVariantFor(primarySky);
        const float skyStorm=liveStormCoverage();
        celestialCloudProjectionScale=brownCloudProjectionScale(brownVariant,skyStorm);
        camera.outdoor[2]=packAtmosphericControls(settings.sun!=0,settings.skyLight!=0,settings.windowLight!=0,
            settings.windowStrength,game.skyCast,celestialCloudProjectionScale);
        if(brownVariant==2)camera.mood[0]*=.82f;
        liveSkylight=atmosphericSkylight(skyFillKind(episodeAtmosphereNow,cloudyE1,brown,cloudyE4),activeCelestial,
            skyTint,brownVariant,weatherSun,deimosBlizzardNow,liveStormCoverage(),
            levelMood().sun!=0||brownVariant!=0||cycleReference,settings.sun!=0,settings.eclipsePresentation,settings.eclipseWorldIntensity);
        if(cycleFrame.active) {
            const float twilight=brownVariant==1?atmosphericTwilight(primarySky):0.f;
            if(twilight>0.f) {
                const auto dusk=atmosphericSkylight(skyFillKind(episodeAtmosphereNow,cloudyE1,brown,cloudyE4),activeCelestial,
                    skyTint,2,weatherSun,deimosBlizzardNow,skyStorm,true,settings.sun!=0);
                liveSkylight.strength=mixSky(liveSkylight.strength,dusk.strength,twilight);
                liveSkylight.tint=mixSkyTint(liveSkylight.tint,dusk.tint,twilight);
            }
            liveSkylight.strength*=cycleFrame.diffuse;
            for(int c=0;c<3;++c)liveSkylight.tint[c]*=cycleFrame.tint[c];
        }
        for(int c=0;c<3;++c)camera.fx[1+c]=settings.sun?liveSkylight.tint[c]:skyTint[c];
        camera.fx2[1]=atmosphericSkyLevel();
        bakedLightsActive=settings.bakedLights&&lightBakeKey==lightBakeInputs();
        bakeOnlyActive=bakedLightsActive&&(lightBakeKey&2);
        // bake.z: 1 bake-only lights (directions and flicker groups), -1
        // flicker groups only, for lamps that switch with their sector.
        bool directions=wallDirectionTexture&&flatDirectionTexture;
        // bake.x: 0 disabled, 1 static only, 2 also has direct solar glass.
        camera.bake[0]=bakedLightsActive?(solarGlassLayerActive?2.f:1.f):0.f;camera.bake[2]=directions?(bakeOnlyActive?1.0f:lampGroupCount>0?-1.0f:0.0f):0.0f;
        if(const mobj_t *viewer=players[displayplayer].mo) {
            float at[3]={units(viewer->x),units(viewer->y),0};
            updateLampGroups(at);
        }
        for(int g=0;g<flickerGroups;++g)camera.flicker[g/4][g%4]=groupFlicker(g);
        player_t *player=&players[displayplayer];mobj_t *mo=player->mo;
        // Generated material galleries identify each room without replacing any art.
        if(int lump=W_CheckNumForName((char*)"DTDGALRY");lump>=0){
            static int lastRoom=-1;static unsigned lastLevel=~0u;static char caption[80];
            if(lastLevel!=r_levelserial){lastRoom=-1;lastLevel=r_levelserial;}
            int sector=int(mo->subsector->sector-sectors),room=0;
            const byte* data=(const byte*)W_CacheLumpNum(lump,PU_CACHE);int length=W_LumpLength(lump);
            for(int at=0;at+36<=length;at+=36)if((data[at]|data[at+1]<<8)==sector){
                room=data[at+2]|data[at+3]<<8;
                if(room!=lastRoom){snprintf(caption,sizeof(caption),"%03d %.8s / %.8s / %.8s",room,data+at+4,data+at+12,data+at+20);player->message=caption;}
                break;
            }
            lastRoom=room;
        }
        camera.eye[0]=units(mo->x);camera.eye[1]=units(mo->y);camera.eye[2]=units(player->viewz);
        float yaw=(float)(mo->angle*(2.0*doomPi/4294967296.0));
#ifdef DOOM_MONSTER_BENCHMARK
        if(!mp_bench_fixed_render)
#endif
        if(tickTime&&!paused&&!menuactive&&!r_photoactive&&(!demoplayback||director_demo)) {
            fraction=worldInterpolation(SDL_GetTicksNS());
            if(std::hypot(camera.eye[0]-oldEye[0],camera.eye[1]-oldEye[1])<128) {
                for(int i=0;i<3;++i)camera.eye[i]=oldEye[i]+(camera.eye[i]-oldEye[i])*fraction;
                yaw=oldYaw+std::remainder(yaw-oldYaw,2*doomPi)*fraction;
            }
        }
        // A game with its own look (Heretic) sets the pitch, demos included;
        // mouselook turns that look (I_Render3DLook) so its aiming agrees.
        float gameLook;
        float look=netgame&&!lan_session?0:Game_LookPitch(&gameLook)?gameLook:demoplayback&&!director_demo?0:pitch;
        // Diagnostic camera override; no gameplay pitch or aiming changes.
        if(profile.enabled) {
            int p=M_CheckParm((char*)"-profilepitch");
            if(p&&p+1<myargc)look=std::clamp((float)atof(myargv[p+1]),-89.f,89.f)*(float)doomPi/180;
        }
        tourpitch=look;freeaim=(!netgame||lan_session)&&settings.look&&(!demoplayback||director_demo);
        camera.right[0]=sin(yaw);camera.right[1]=-cos(yaw);
        camera.forward[0]=cos(yaw)*cos(look);camera.forward[1]=sin(yaw)*cos(look);camera.forward[2]=sin(look);
        camera.up[0]=-cos(yaw)*sin(look);camera.up[1]=-sin(yaw)*sin(look);camera.up[2]=cos(look);
        applyPeek(camera);directorView(camera,float(fraction));photoView(camera);
        applyWeaponKick(camera,float(fraction));
        camera.fog[0]=0.00045f*(player->mo->subsector->sector->ceilingpic==skyflatnum?0.35f:1.0f);
        camera.fog[1]=0.012f;camera.fog[2]=fogReferenceHeight;
        camera.fog[3]=(leveltime+fraction)/TICRATE;
        // Weather and wear (weather.cpp, wear.cpp): where wear.glsl finds its
        // records, how wet the windows and the ground under the sky are.
        camera.right[3]=wearBase();
        camera.forward[3]=settings.weather?glassWetNow:0;
        camera.up[3]=settings.weather?wetNow:0;
        // The far rain sky.frag draws over the sky (weather.cpp's rain stops at the map's sky).
        camera.weather[0]=settings.weather&&camera.effects[2]==0?rainNow:0;
        camera.weather[1]=rainWind[0];camera.weather[2]=rainWind[1];
        // Themed electrical profiles can flash independently of rain and of
        // the atmosphere-effects selector; their identity is resolved separately.
        const bool atmosphereInferno=episodeAtmosphereNow==1;
        const bool atmosphereDeimos=episodeAtmosphereNow==2;
        const bool atmosphereStarport=episodeAtmosphereNow==3;
        const bool atmosphereCity=episodeAtmosphereNow==4;
        const bool atmosphereBloodHell=episodeAtmosphereNow==5;
        const bool lightningInferno=episodeLightningProfileNow==1;
        const bool lightningDeimos=episodeLightningProfileNow==2;
        const bool lightningBloodHell=episodeLightningProfileNow==5;
        // Preserve existing weather/profile and fixed-colormap restrictions
        // while allowing recognized episode lightning with atmosphere effects Off.
        const bool stormVisualsAllowed =
            settings.stormMode && (settings.weather || (settings.episodeLightning &&
                (lightningInferno || lightningDeimos || lightningBloodHell))) &&
            camera.effects[2] == 0;
        // The sign opts world materials into environmental illumination;
        // sky materials use the magnitude for either setting.
        camera.weather[3] = stormVisualsAllowed
            ? stormFlashNow*(settings.stormEnvironmentalLight?1.f:-1.f) : 0.f;
        // The distant bolt may remain visible after the diffuse
        // environmental flash has ended.
        if (stormVisualsAllowed &&
            (camera.weather[3] != 0.f || stormBoltNow > 0.f)) {
            camera.style[1]=stormBoltAzimuthNow;
            camera.style[2]=settings.stormBolts?stormBoltNow:0.f;
            const int layer=settings.stormLayeredLightning?stormBoltLayerNow:0;
            camera.style[3]=(layer+std::min(stormBoltSeedNow,.999f))/3.f;
        }
        // Keep the shared Camera block: a negative style.z marks cloud
        // projection, while -1-boltStrength preserves the optional sky bolt.
        if(settings.sun&&settings.sunCloudShadows&&sunLevel>0)
            camera.style[2]=-1.0f-camera.style[2];
        // style.w normally holds the [0,1] branch seed. Active atmosphere
        // profiles retain their original ranges: Inferno [-3,-1], Deimos
        // [-5,-3], Starport [-7,-5], City [-9,-7], Blood Hell [-11,-9].
        // When atmosphere effects are Off, reserve separate lightning-only
        // ranges so shaders can theme bolts without enabling profile haze,
        // precipitation, snow or material effects. Keep the 400-byte block.
        if(atmosphereInferno)camera.style[3]=
            (settings.episodeLightning?-1.f:-2.f)-camera.style[3];
        else if(atmosphereDeimos)camera.style[3]=
            (settings.episodeLightning?-3.f:-4.f)-camera.style[3];
        else if(atmosphereStarport)camera.style[3]=-5.f-camera.style[3];
        else if(atmosphereCity)camera.style[3]=-7.f-camera.style[3];
        else if(atmosphereBloodHell)camera.style[3]=
            (settings.episodeLightning?-9.f:-10.f)-camera.style[3];
        else if(settings.episodeLightning&&lightningInferno)
            camera.style[3]=-13.f-camera.style[3];
        else if(settings.episodeLightning&&lightningDeimos)
            camera.style[3]=-15.f-camera.style[3];
        else if(settings.episodeLightning&&lightningBloodHell)
            camera.style[3]=-17.f-camera.style[3];
        renderFraction=fraction;
        // Caustics follow the liquid's frame and crossfade like its floor (surfaceBinding).
        if(!causticFrames.empty()&&causticSpeed>0&&leveltime>0) {
            auto at=std::find(causticFrames.begin(),causticFrames.end(),flattranslation[causticFrames[0]]);
            camera.texFilter[2]=at!=causticFrames.end()?float(at-causticFrames.begin()):0;
            camera.texFilter[3]=((leveltime-1)%causticSpeed+fraction)/causticSpeed;
        }
        uint64_t geometryStart=profileStart();
        stamp(1);
        if(level) {
            loadingStage(LoadStage::Textures);
            // Prepare the default sky even when sky color bakes are off.
            if(gamemode==commercial)wallImage(skytexture);
        }
        const uint64_t bakeGeometryStart=loading?SDL_GetTicksNS():0;
        geometry(camera,fraction,trace);
        if(loading)recordBakeGeometry(bakeGeometryStart);
        stamp(2);
        profileAdd(profile.frame.geometryMs,geometryStart);
        if(profile.enabled)skipProfiledLights();
        // Surface lights come from this frame's geometry; the bake applies from the next frame.
        const uint64_t traceBakeStart=trace?SDL_GetTicksNS():0;
        bool rebuiltLights=settings.bakedLights&&lightBakeKey!=lightBakeInputs();
        if(rebuiltLights)bakeLights();
        if(settings.bakedLights&&settings.gridSpriteLight&&lightBakeKey==lightBakeInputs()&&staticSerial!=lightBakeSerial)bakeStaticGrid();
        static int skyLightingModel=doom_lighting_model::Enhanced;
        const bool currentFrameLights=bakedLightsActive;
        // Dependent source-driven bakes sample the new outdoor lamp classification.
        // The loading pass still leaves the frame's geometry and direct-light flags paired.
        if(rebuiltLights&&doom_lighting_model::sourceDriven(model))bakedLightsActive=true;
        if(bounceBakePending())bakeBounce();
        if(settings.skyLight||settings.windowLight||settings.bakedAO) {
            if(ambientKey!=bakeThingsKey)bakeAmbient();
            else if(skyLightingModel!=model||(rebuiltLights&&doom_lighting_model::sourceDriven(model)))refreshSkyLevel();
            skyLightingModel=model;
        }
        bakedLightsActive=currentFrameLights;
        if(settings.lightFlow&&flowKey!=flowInputs())bakeFlow();
        if(trace) {
            diag=SDL_GetTicksNS();
            trace->preparation[performance::Relight]+=float((diag-traceBakeStart)/1e6);
        }
        camera.bake[1]=settings.bounce&&bounceKey>=0?bounceStrength:0;
        camera.bake[3]=camera.bake[1]>0?packSolarBounceControls(settings.bounceTint,settings.solarBounceIntensity,
            activeCelestial==CelestialSource::Sun,atmosphericMoonShare()):0.f;
        // The first ambient bake may have completed after geometry. Publish
        // the current sky level for world shading and reflection probes.
        camera.fx2[1]=atmosphericSkyLevel();
        // Outdoor haze in the sky's horizon color (Game_Sun), with the fog.
        auto airHorizon=brownVariant==1?mixSkyTint({.56f,.60f,.65f},horizon,
            float(brownSkyWeatherBin(liveStormCoverage()))/16.f):
            brownVariant==2?std::array<float,3>{.54f,.31f,.19f}:horizon;
        if(brownVariant==1)airHorizon=mixSkyTint(airHorizon,{.54f,.31f,.19f},atmosphericTwilight(primarySky));
        for(int c=0;c<3;++c)camera.haze[c]=airHorizon[c]*camera.mood[0]*camera.mood[1+c];
        // Match the sky shader's exposure for the authored aerosol colors.
        // Density remains independent: night fog still obscures distant objects,
        // but no longer emits the same bright veil as daylight.
        const float hazeRadiance=std::clamp(camera.mood[0],0.0f,settings.sun?1.0f:0.18f);
        // The outdoor-only sector-haze path also handles Inferno's dry,
        // red-brown atmosphere. It never re-bakes lighting or fogs indoors.
        if(episodeAtmosphereNow==1) {
            const std::array<float,3> infernoHaze={.37f,.12f,.085f};
            for(int c=0;c<3;++c)camera.haze[c]=
                camera.haze[c]*.30f+infernoHaze[c]*.70f*hazeRadiance;
        }
        if(episodeAtmosphereNow==2) {
            // D2.1: opaque-looking, cold airborne powder at distance.
            // Existing world.frag shades exposed outdoor surfaces only;
            // keep indoor rooms and baked lighting untouched.
            const std::array<float,3> deimosHaze={.43f,.46f,.56f};
            for(int c=0;c<3;++c)camera.haze[c]=
                camera.haze[c]*.12f+deimosHaze[c]*.88f*hazeRadiance;
        }
        if(episodeAtmosphereNow==3) {
            // E1: warm brown dusk dust in open-sky geometry, without
            // touching baked light, indoor rooms or the rain wetness path.
            const std::array<float,3> sandHaze={.52f,.345f,.22f};
            for(int c=0;c<3;++c)camera.haze[c]=
                camera.haze[c]*.18f+sandHaze[c]*.82f*hazeRadiance;
        }
        if(episodeAtmosphereNow==4) {
            // E2: charcoal pollution haze, only where the outdoor mask permits.
            const std::array<float,3> smokeHaze={.255f,.245f,.235f};
            for(int c=0;c<3;++c)camera.haze[c]=
                camera.haze[c]*.10f+smokeHaze[c]*.90f*hazeRadiance;
        }
        if(episodeAtmosphereNow==5) {
            // E3: chilling crimson-grey fog, independent of water rain.
            const std::array<float,3> bloodHaze={.33f,.205f,.245f};
            for(int c=0;c<3;++c)camera.haze[c]=
                camera.haze[c]*.12f+bloodHaze[c]*.88f*hazeRadiance;
        }
        // D2.2: outdoor Deimos fog begins within the same depth range as
        // windblown ice. Its strength is a separate F4 choice, not particle count.
        // Keep normal height fog untouched; the world shader applies this
        // additional frost veil only to sky-exposed mapped surfaces.
        const float extraHaze=episodeAtmosphereNow==1?.18f:0.f;
        camera.haze[3]=settings.fog?
            (episodeAtmosphereNow==2?
                doom_episode::deimosFogStrength(settings.deimosFog,deimosBlizzardNow):
             episodeAtmosphereNow==3?
                doom_episode::starportHaze(starportDustNow):
             episodeAtmosphereNow==4?
                doom_episode::cityHaze(citySmokeNow):
             episodeAtmosphereNow==5?
                doom_episode::bloodHellHaze(bloodHellMistNow):
                std::clamp(game.haze+stormHazeNow+extraHaze,0.f,1.f)):0.f;
        if(settings.fog&&dynamicWeatherAllowed()&&(atmosphereStarport||atmosphereCity))
            camera.haze[3]=std::clamp(camera.haze[3]+stormHazeNow*(1.f-camera.haze[3]),0.f,1.f);
        // Use the actual cycle/manual moon, not the sun toggle or screen luma.
        // Use the camera sky sector as a conservative shelter gate.
        const auto *airSector=player->mo->subsector->sector;
        const float exposure=airSector->ceilingpic==skyflatnum?1.f:0.f;
        const float night=cycleFrame.active?1.f-cycleFrame.day:
            (activeCelestial==CelestialSource::Moon?1.f:0.f);
        const bool airEnabled=settings.atmosphericLight&&camera.effects[2]==0;
        const auto air=doom_atmospheric_light::evaluate(airEnabled,
            settings.fog&&settings.atmosphericScattering,settings.atmosphericDiffusion,
            camera.weather[0],camera.haze[3],night,exposure,
            settings.atmosphericScatterStrength,settings.atmosphericDiffusionStrength);
        camera.atmosphericLight[0]=air.scatter;
        camera.atmosphericLight[1]=air.diffusion;
        camera.atmosphericLight[2]=airEnabled&&settings.weather&&settings.wetSurfaceLighting?1.f:0.f;
        camera.atmosphericLight[3]=float(doom_atmospheric_light::quality(settings.atmosphericLightQuality));
        camera.fog[0]*=air.densityScale;
        const unsigned skip=profile.enabled?profile.skip:0;
        if(skip&I_RENDER3D_SKIP_MIST)mistVertices.clear();
        else buildMist(camera);
        buildAcid(camera); // Append to the depth-tested effect pass after its batches are cleared.
        buildIncendiary(camera);
        if(skip&I_RENDER3D_SKIP_MIST)shaftVertices.clear();
        else buildShafts(camera);
        buildRings(camera);
        updateExposure(camera);
        updateFlashlightTint(camera);
        // The Torch item's faint lift over the whole view, flickering with
        // the flame; most of its light is the carried flame (lights.cpp).
        if(torchFlame>0)for(int c=0;c<3;++c)camera.flashlightTint[c]+=0.1f*torchFlame*torchColor()[c];
        selectFogLights(camera);
        if(profile.enabled) {
            profile.frame.shaftVertices=(int)shaftVertices.size();
            profile.frame.fogLightsSelected=(int)fogLights.count;
            profile.frame.fogEnabled=settings.fog;
            profile.frame.episodeHaze=camera.haze[3];
        }
        if(skip&I_RENDER3D_SKIP_FOG)camera.materials[2]=0;
        if(skip&(I_RENDER3D_SKIP_FOG|I_RENDER3D_SKIP_FOG_LIGHTS))fogLights={};
        if(skip&(I_RENDER3D_SKIP_FOG|I_RENDER3D_SKIP_EPISODE_HAZE))camera.haze[3]=0;
    }
    if(!worldPending) {translucentWorld.clear();transferredSkies.clear();mistVertices.clear();shaftVertices.clear();heatVertices.clear();skyVertices.clear();}
    uint64_t masksStart=profileStart();
    stamp(3);
    assignLightMasks(trace);
    stamp(4);
    profileAdd(profile.frame.masksMs,masksStart);
    uint64_t wordsStart=profileStart();
    buildLightWords();
    stamp(5);
    if(spikes) {
        double sum=0;for(double t:stages)sum+=t;
        if(sum>14)fprintf(stderr,"Prepare spike tic %d: relight %.3f camera %.3f geometry %.3f effects %.3f masks %.3f packing %.3f ms\n",gametic,stages[0],stages[1],stages[2],stages[3],stages[4],stages[5]);
    }
    profileAdd(profile.frame.lightsMs,wordsStart);
    if(profile.enabled) {recordProfile();profileAdd(profile.frame.prepareMs,prepareStart);}
    view.uiX=uiX;view.uiY=uiY;view.uiWidth=uiWidth;view.uiHeight=uiHeight;
    view.worldX=worldX;view.worldY=worldY;view.worldW=worldW;view.worldH=worldH;
    if(worldPending&&settings.accelerated&&settings.lensFlare&&!menuactive&&!automapactive&&
       !I_Render3DSettingsOpen()&&!wcfScopeViewAllowed()&&camera.effects[2]==0.f&&camera.equipmentVision[0]==0.f)
        collectLensFlares(view);
    view.chromaticDisplacement=chromaticDisplacement(fraction);
    view.visorWetState[2]=view.visorWetState[3]=0.f;
    view.visorActive=worldPending&&visorAllowed()&&!wcfScopeViewAllowed();
    if(view.visorActive){
        view.visor[0]=settings.visorCurve?doom_visor::curvature(settings.visorCurvature):0.f;
        view.visor[1]=settings.visorGlass?doom_visor::unit(settings.visorGlassStrength):0.f;
        view.visor[2]=settings.visorRain?visorFilm.water*doom_visor::unit(settings.visorRainStrength):0.f;
        view.visor[3]=settings.visorBlood?visorFilm.blood*doom_visor::unit(settings.visorBloodStrength):0.f;
        view.visorFilm[0]=(leveltime+fraction)/TICRATE;
        view.visorFilm[1]=visorFilm.bloodAge;view.visorFilm[2]=visorFilm.seed;
        view.visorFilm[3]=1.f+(visorFilm.water>0.f?doom_visor::unit(visorFilm.crimson/visorFilm.water):0.f);
        view.visorLiquid[0]=settings.visorLiquidGlass?float(1+std::clamp(settings.visorLiquidQuality,0,2)):0.f;
        view.visorLiquid[1]=doom_visor::unit(settings.visorRefraction);
        view.visorLiquid[2]=settings.visorBcont?1.f:0.f;
        view.visorLiquid[3]=settings.visorBloodRunoff?1.f:0.f;
        view.visorWetState[0]=visorFilm.liquidTime;view.visorWetState[1]=visorFilm.lastSupply;
        if(settings.visorDeathFX&&visorDeathView()){
            const float age=visorDeathLevel==r_levelserial&&visorDeathActor==players[consoleplayer].mo?visorDeathAge:0.f;
            // Existing reserved uniform lanes; no buffer ABI or binding change.
            view.visorWetState[2]=1.f; // broken glass, independent death toggle
            view.visorWetState[3]=.25f+std::min(age/2.f,1.f)*.75f;
        }
        // Stable positions on the visor; aspect-corrected by the shader.
        std::array<doom_visor::Stain,doom_visor::maxStains> layers=visorFilm.stains;
        // In Performance keep the two most visible layers. Composite old first.
        if(settings.visorLiquidQuality==0){
            std::stable_sort(layers.begin(),layers.end(),[](const auto&a,const auto&b){return a.amount>b.amount;});
            layers[2]={};layers[3]={};
        }
        std::stable_sort(layers.begin(),layers.end(),[](const auto&a,const auto&b){return a.age>b.age;});
        for(int i=0;i<doom_visor::maxStains;++i){
            const auto &st=layers[i];
            view.visorStainPos[i][0]=st.x;view.visorStainPos[i][1]=st.y;
            view.visorStainPos[i][2]=st.flip?-st.halfHeight:st.halfHeight;
            view.visorStainPos[i][3]=st.halfHeight;
            view.visorStainData[i][0]=settings.visorBlood?st.amount*doom_visor::unit(settings.visorBloodStrength):0.f;
            view.visorStainData[i][1]=st.age+fraction/TICRATE;
            view.visorStainData[i][2]=float(st.variant);view.visorStainData[i][3]=float(st.tint);
        }
    }
    return view;
}
void capturePerformanceView(performance::Frame &frame,const Uniforms &camera) {
    if(!worldPending||gamestate!=GS_LEVEL||!players[displayplayer].mo)return;
    frame.hasView=true;
    frame.level=r_levelserial;frame.gameTic=gametic;frame.levelTic=leveltime;
    if(gamemode==commercial)std::snprintf(frame.map,sizeof(frame.map),"MAP%02d",gamemap);
    else std::snprintf(frame.map,sizeof(frame.map),"E%dM%d",gameepisode,gamemap);
    const auto *player=players[displayplayer].mo;
    frame.player[0]=units(player->x);frame.player[1]=units(player->y);frame.player[2]=units(player->z);
    if(player->subsector)frame.playerSector=int(player->subsector->sector-sectors);
    std::copy_n(camera.eye,3,frame.eye);
    const float degrees=float(180/doomPi);
    frame.yaw=std::atan2(camera.forward[1],camera.forward[0])*degrees;
    if(frame.yaw<0)frame.yaw+=360;
    frame.pitch=std::atan2(camera.forward[2],std::hypot(camera.forward[0],camera.forward[1]))*degrees;
    frame.fovX=2*std::atan(1/camera.projection[0])*degrees;
    frame.fovY=2*std::atan(1/camera.projection[1])*degrees;
    auto fixed=[](float value){
        return fixed_t(std::clamp(double(value)*FRACUNIT,double(INT32_MIN),double(INT32_MAX)));
    };
    const auto *leaf=std::isfinite(camera.eye[0])&&std::isfinite(camera.eye[1])?
        R_PointInSubsector(fixed(camera.eye[0]),fixed(camera.eye[1])):nullptr;
    if(leaf&&leaf->sector) {
        const auto *sector=leaf->sector;
        frame.subsector=int(leaf-subsectors);
        frame.cameraSector=int(sector-sectors);
        std::memcpy(frame.floor,lumpinfo[firstflat+sector->floorpic].name,8);
        std::memcpy(frame.ceiling,lumpinfo[firstflat+sector->ceilingpic].name,8);
        frame.floorHeight=units(sector->floorheight);frame.ceilingHeight=units(sector->ceilingheight);
    }
    frame.featureFlags=unsigned(camera.flashlightTint[3]);
    static_assert(I_RENDER3D_LIGHT_KINDS==performance::lightKinds&&maxLights==performance::maxTraceLights);
    for(unsigned i=0;i<gpuFlashes.count;++i) {
        ++frame.lights[lightKinds[i]];
        frame.blockers+=gpuFlashes.lights[i].count;
        frame.slicedBlockers+=lightSliceCost[i];
    }
    if(gpuFlashes.count)frame.slicedBlockers/=gpuFlashes.count;
    frame.mistVertices=unsigned(mistVertices.size());
    frame.particleVertices=unsigned(particleVertices.size());
    frame.fogLights=fogLights.count;
}
static void traceMaterialName(int key,char name[9]) {
    if(key==SurfaceOrigin::unknown)return;
    if(key>=0)R_TextureName(key,name);
    else {
        const int lump=-1-key;
        if(lump>=firstflat&&lump-firstflat<numflats)std::memcpy(name,lumpinfo[lump].name,8);
    }
}
static performance::MaterialBinding traceMaterialBinding(int key) {
    performance::MaterialBinding binding;
    traceMaterialName(key,binding.material);
    const auto found=images.find(key);
    if(found==images.end()||!binding.material[0])return binding;
    const auto &image=found->second;
    binding.loaded=true;
    binding.emissive=settings.emissive&&image.emissionWeight>0;
    binding.relief=bool(image.relief);
    binding.livingProfile=settings.livingSurfaces?image.livingProfile:0;
    binding.liquid=image.liquidEmitter;
    binding.blend=0;
    const int pic=key>=0?key:-1-key-firstflat;
    int nextPic=0;
    const int speed=P_PicAnimationNext(key>=0,pic,&nextPic);
    if(speed<=0||leveltime<=0)return binding;
    const int nextKey=key>=0?nextPic:-1-firstflat-nextPic;
    const auto next=images.find(nextKey);
    if(next==images.end()){binding.blend=-1;return binding;}
    if(next->second.width==image.width&&next->second.height==image.height) {
        traceMaterialName(nextKey,binding.next);
        binding.blend=((leveltime-1)%speed+renderFraction)/speed;
    }
    return binding;
}
// Stock BSP planes and opaque wall spans. Bounded to keep diagnostic sampling
// predictable on large/modified maps. The ray describes geometry, not pixels.
static performance::FocusedSurface traceCenterSurface(const Uniforms &camera,const performance::Frame &frame) {
    performance::FocusedSurface hit;
    using namespace performance;
    constexpr unsigned unsupported=CullDigging|CullDigMesh|CullCuts;
    if(frame.visibility.solid||!frame.visibility.valid||(frame.visibility.reasons&unsupported)||
       numlines>8192||numsectors>2048)return hit;
    const float *eye=camera.eye,*ray=camera.forward;
    const float horizontal=std::hypot(ray[0],ray[1]);
    float best=std::min(2048.f,camera.projection[3]);
    auto position=[&](float distance) {
        for(int axis=0;axis<3;++axis)hit.position[axis]=eye[axis]+ray[axis]*distance;
        hit.distance=distance;
    };
    if(horizontal>1e-5f) {
        WallHit wall;
        if(firstSolidWall(eye[0],eye[1],eye[2],ray[0]/horizontal,ray[1]/horizontal,ray[2]/horizontal,best*horizontal,wall)) {
            best=wall.t/horizontal;
            WallSpan span;
            if(best>=camera.projection[2]&&wallAmbienceSpan(wall,span)) {
                position(best);
                hit.kind=3+wall.section;hit.line=wall.line;hit.side=wall.side;
                const auto &side=sides[lines[wall.line].sidenum[wall.side]];
                hit.sector=int(side.sector-sectors);
                const int source=wall.section==1?side.toptexture:wall.section==2?side.bottomtexture:side.midtexture;
                traceMaterialName(source,hit.source);hit.binding=traceMaterialBinding(span.texture);
                const float x=span.b.x-span.a.x,y=span.b.y-span.a.y,length=std::hypot(x,y);
                if(length>0){hit.normal[0]=y/length;hit.normal[1]=-x/length;}
            }
        }
    }
    if(std::abs(ray[2])<=1e-5f)return hit;
    const bool ceiling=ray[2]>0;
    for(int i=0;i<numsectors;++i) {
        const auto *sector=&sectors[i];
        const sector_t *visual=sector;
#ifdef DOOM_BOOM_SECTORS
        sector_t copy;
        visual=P_BoomRenderSector(const_cast<sector_t *>(sector),&copy,0);
#endif
        const int pic=ceiling?visual->ceilingpic:visual->floorpic;
        if(pic<0||pic>=numflats||pic==skyflatnum)continue;
        const float z=visual==sector?sectorHeight(sector,ceiling):units(ceiling?visual->ceilingheight:visual->floorheight);
        const float distance=(z-eye[2])/ray[2];
        if(distance<camera.projection[2]||distance>=best)continue;
        const double x=(eye[0]+distance*ray[0])*FRACUNIT,y=(eye[1]+distance*ray[1])*FRACUNIT;
        if(x<INT32_MIN||x>INT32_MAX||y<INT32_MIN||y>INT32_MAX)continue;
        const auto *leaf=R_PointInSubsector(fixed_t(x),fixed_t(y));
        if(leaf->sector!=sector)continue;
        best=distance;hit={};position(best);
        hit.kind=ceiling?2:1;hit.normal[2]=ceiling?-1.f:1.f;
        hit.subsector=int(leaf-subsectors);hit.sector=i;
        traceMaterialName(-1-firstflat-pic,hit.source);
        hit.binding=traceMaterialBinding(-1-firstflat-flattranslation[pic]);
    }
    return hit;
}
void capturePerformanceEvidence(const performance::Frame &frame,const Uniforms &camera,performance::Evidence &evidence) {
    evidence.count=gpuFlashes.count;
    unsigned surface[2]{},decoration[2]{};
    for(unsigned i=0;i<evidence.count;++i) {
        const auto &light=gpuFlashes.lights[i];
        auto &entry=evidence.lights[i];
        entry={unsigned(lightKinds[i]),light.position[0],light.position[1],light.position[2],light.position[3],
            light.strength,light.baked,lightSliceCost[i],light.count,lightSources[i]?int(lightSources[i]->type):-1};
        const auto &origin=traceLightOrigins[i];
        traceMaterialName(origin.material,entry.material);
        entry.originSector=origin.sector;entry.originLine=origin.line;entry.originSide=origin.side;
        entry.contributors=origin.contributors;
        if(lightKinds[i]==I_RENDER3D_LIGHT_SURFACE)surface[i/32]|=1u<<(i%32);
        if(lightKinds[i]==I_RENDER3D_LIGHT_DECORATION)decoration[i/32]|=1u<<(i%32);
    }
    if(!performance::wantsAttribution(frame))return;
    evidence.attributionAttempted=true;
    evidence.focus=traceCenterSurface(camera,frame);
    // Use masks already written for the main batches. Skip the optional
    // scan entirely when the population exceeds the sampling budget.
    if(!frame.maskAvailable||frame.masks[0].processed>16384)return;
    evidence.maskSampleAvailable=true;
    for(unsigned i=0;i<evidence.count;++i)evidence.lights[i].assignedTriangles=0;
    for(const auto &[key,vertices]:batches) {
        performance::MaterialWork work;
        work.binding=traceMaterialBinding(key);
        work.flat=key<0;
        for(size_t n=0;n+2<vertices.size();n+=3) {
            const auto *mask=vertices[n].lightMask;
            unsigned population=0;
            for(unsigned word=0;word<2;++word) {
                unsigned bits=mask[word];
                while(bits) {
                    const unsigned low=bits&(~bits+1u);
                    unsigned bit=0,tmp=low;
                    if(tmp>=1u<<16){bit+=16;tmp>>=16;}
                    if(tmp>=1u<<8){bit+=8;tmp>>=8;}
                    if(tmp>=1u<<4){bit+=4;tmp>>=4;}
                    if(tmp>=1u<<2){bit+=2;tmp>>=2;}
                    if(tmp>=2)++bit;
                    ++population;
                    const unsigned index=word*32+bit;
                    if(index<evidence.count)++evidence.lights[index].assignedTriangles;
                    bits^=low;
                }
            }
            if(population<evidence.maskHistogram.size())++evidence.maskHistogram[population];
            if(work.binding.material[0]&&!(vertices[n].mode&MODE_SPRITE))work.masks.account(mask,surface,decoration);
        }
        if(!work.masks.processed)continue;
        auto &top=evidence.materials;
        auto at=std::find_if(top.begin(),top.end(),[&](const auto &m){return m.masks.processed<work.masks.processed;});
        if(at==top.end())continue;
        std::move_backward(at,top.end()-1,top.end());
        *at=work;
        evidence.materialCount=std::min(unsigned(top.size()),evidence.materialCount+1);
    }
    unsigned processed=0,pairs=0;
    for(unsigned n=0;n<evidence.maskHistogram.size();++n) {
        processed+=evidence.maskHistogram[n];
        pairs+=n*evidence.maskHistogram[n];
    }
    if(processed!=frame.masks[0].processed||pairs!=frame.masks[0].pairs) {
        evidence.maskSampleAvailable=false;
        evidence.materialCount=0;
        for(unsigned n=0;n<evidence.count;++n)evidence.lights[n].assignedTriangles=-1;
    }
}
// Final-overlay equipment readout. Never retains an actor pointer between queries.
static const char *equipmentMonsterName(int type) {
    switch(type) {
    case MT_POSSESSED:return "ZOMBIE";case MT_SHOTGUY:return "SHOTGUN GUY";
    case MT_CHAINGUY:return "CHAINGUNNER";case MT_TROOP:return "IMP";
    case MT_SERGEANT:return "DEMON";case MT_SHADOWS:return "SPECTRE";
    case MT_HEAD:return "CACODEMON";case MT_BRUISER:return "BARON OF HELL";
    case MT_KNIGHT:return "HELL KNIGHT";case MT_UNDEAD:return "REVENANT";
    case MT_FATSO:return "MANCUBUS";case MT_PAIN:return "PAIN ELEMENTAL";
    case MT_BABY:return "ARACHNOTRON";case MT_SPIDER:return "SPIDER MASTERMIND";
    case MT_CYBORG:return "CYBERDEMON";case MT_SKULL:return "LOST SOUL";
    case MT_VILE:return "ARCH-VILE";default:return "MONSTER";
    }
}
static void equipmentHud(unsigned *out,int renderW,int renderH) {
    if(!worldPending||!equipmentViewAllowed()||speedrunOnlyHud(settings)||Arcade_MenuOpen()||!P_InventoryEnabled()||displayplayer!=consoleplayer)return;
    const auto &p=players[consoleplayer];auto item=P_InventoryState(&p,EQUIPMENT_NIGHT_AMPLIFIER);
    if(!item.level||!p.mo)return;
    const HudCanvas hud{out};
    auto panel=[&](const char *label,int center,int y,float fraction,unsigned color){
        const int columns=std::max(1,std::min(76,(SCREENWIDTH-8)/4));
        const std::string_view value(label);
        const auto clipped=value.substr(0,columns);
        int width=modernAmmoTextWidth(clipped),left=std::clamp(center-width/2,3,std::max(3,SCREENWIDTH-width-3));
        if(y<viewwindowy||y+9>std::min(SCREENHEIGHT,viewwindowy+viewheight))return;
        hud.rect(left-3,y-1,width+6,10,0xd0141010u);
        hud.text(clipped,left,y,color);
        hud.rect(left,y+7,width,1,0xff41444au);
        hud.rect(left,y+7,int(width*std::clamp(fraction,0.f,1.f)),1,color);
    };
    char text[80];int seconds=(item.energy+TICRATE-1)/TICRATE;
    std::snprintf(text,sizeof(text),"MK-%s %s %02d:%02d",item.level==2?"II":"I",P_InventoryMode(&p)==2?"SCAN":P_InventoryMode(&p)==1?"ON":item.active?"SUSPENDED":"OFF",seconds/60,seconds%60);
    const int bottom=std::min(SCREENHEIGHT,viewwindowy+viewheight);
    const unsigned color=item.level==2?0xffe3b2c9u:0xffb3dec4u;
    const int width=modernAmmoTextWidth(text),left=(SCREENWIDTH-width)/2;
    const char *message=HU_CurrentMessage();
    const int statusY=message&&std::strlen(message)>visorPickupColumns?15:10;
    hud.text(text,left,statusY,color);
    hud.rect(left,statusY+5,width,1,0xff41444au);
    hud.rect(left,statusY+5,int(width*std::clamp(item.energy/(240.f*TICRATE),0.f,1.f)),1,color);
    const auto lowerScannerY=[&](int rows){return doom_equipment::scannerY(viewwindowx,viewwindowy,scaledviewwidth,viewheight,
        renderW,renderH,settings.widescreen,visorAllowed(),rows);};
    float gameLook=0;float look=Game_LookPitch(&gameLook)?gameLook:pitch;
    if(!settings.look)look=0;
    float yaw=float(double(p.mo->angle)*(2.0*doomPi/4294967296.0));
    static int lastTic=-1;static unsigned lastLevel=0;static float lastYaw=0,lastPitch=0;
    static fixed_t lastX=0,lastY=0,lastZ=0;static equipment_target_t target{};
    if(!settings.equipmentScanner||P_InventoryMode(&p)!=2){lastTic=-1;target={};return;}
    if(lastTic!=gametic||lastLevel!=r_levelserial||lastYaw!=yaw||lastPitch!=look||lastX!=p.mo->x||lastY!=p.mo->y||lastZ!=p.viewz){
        lastTic=gametic;lastLevel=r_levelserial;lastYaw=yaw;lastPitch=look;lastX=p.mo->x;lastY=p.mo->y;lastZ=p.viewz;
        P_InventoryScan(&p,yaw,look,&target);
    }
    if(target.rewardOrigin){
        const auto *origin=P_AbyssalDefinition(target.rewardOrigin);
        if(settings.dropItemsScanner&&origin){
            const char *rarities[]={"COMMON","RARE","UNIQUE","LEGENDARY"};
            const unsigned colors[]={0xffc2c9c7u,0xffc8a5edu,0xffe2b37du,0xffe68089u};
            const int tier=std::clamp(origin->rarity,0,3);
            std::snprintf(text,sizeof(text),"%s %s",rarities[tier],target.rewardHellfire&&P_HellfireEnabled()?"HELLFIRE SHELLS":P_DropItemsName(target.type));
            const bool right=settings.equipmentScannerPosition==1;
            int y=right?std::max(viewwindowy+10,bottom-43):lowerScannerY(2);
            const bool showOrigin=!right&&y>=0;
            if(y<0&&!right)y=lowerScannerY(1);
            if(y<0)return;
            panel(text,right?SCREENWIDTH-68:SCREENWIDTH/2,y,1.f,colors[tier]);
            if(showOrigin){std::snprintf(text,sizeof(text),"FROM %s",origin->name);panel(text,SCREENWIDTH/2,y+11,1.f,colors[tier]);}
        }return;
    }
    if(target.health<=0)return;
    const auto *abyssal=settings.abyssalScanner?P_AbyssalDefinition(target.abyssalId):nullptr;
    if(abyssal){const char *rarity[]={"COMMON","RARE","UNIQUE","LEGENDARY"};std::snprintf(text,sizeof(text),"%s %s: %d/%d HP",abyssal->name,rarity[std::clamp(abyssal->rarity,0,3)],target.health,target.maxHealth);}
    else std::snprintf(text,sizeof(text),"%s: %d/%d HP",equipmentMonsterName(target.type),target.health,target.maxHealth);
    if(modernAmmoTextWidth(text)>SCREENWIDTH-8)std::snprintf(text,sizeof(text),"HP %d/%d",target.health,target.maxHealth);
    const bool ammo=settings.equipmentScannerPosition==1;
    const char *detail=nullptr;unsigned detailColor=0xffe3b2c9u;
    if(!ammo){
        if(target.hellfireBlind||target.hellfireBurn){detail=target.hellfireBlind?"HELLFIRE / BLIND":"HELLFIRE";detailColor=0xffef7950u;}
        else if(abyssal&&target.abyssalId==ABYSSAL_GHOUL){
            const bool raise=target.abyssalAbilities&ABYSSAL_MASS_RESURRECTION,summon=target.abyssalAbilities&ABYSSAL_PORTAL_SUMMONING;
            if(raise||summon)detail=raise?(summon?"RAISE 3 / SUMMON":"RAISE 3"):"SUMMON";
        }else if(abyssal&&target.abyssalId==ABYSSAL_BLOODY_LOST_SOUL)
            detail=(target.abyssalAbilities&ABYSSAL_CORRUPTED_SHOT)?"NIGHT / CORRUPTED BLOOD":"NOCTURNAL ENTITY";
        else if(abyssal&&target.abyssalId==ABYSSAL_HELL_REVENANT)
            detail=(target.abyssalAbilities&ABYSSAL_FURY)?"NIGHTMARE FURY / INFERNAL FIRE":"NOCTURNAL / INFERNAL FIRE";
        else if(abyssal&&target.abyssalId==ABYSSAL_ABADDON)detail="ABYSSAL BARRAGE";
        else if(abyssal&&target.abyssalId==ABYSSAL_AZAZEL)detail="INFERNAL BARRAGE / REGEN";
        else if(abyssal&&target.abyssalId==ABYSSAL_DEMON_MARINE){detail="RAIN ENTITY / PLASMA RIFLE";detailColor=0xffb3e5c1u;}
        else if(abyssal&&(target.abyssalAbilities&(ABYSSAL_EXPLOSIVE_IMMUNITY|ABYSSAL_CONTACT_FIRE))){
            const bool immune=target.abyssalAbilities&ABYSSAL_EXPLOSIVE_IMMUNITY,fire=target.abyssalAbilities&ABYSSAL_CONTACT_FIRE;
            detail=immune?(fire?"BLAST IMMUNE / FIRE":"BLAST IMMUNE"):"ABYSSAL FIRE";
        }
    }
    int y=ammo?std::max(viewwindowy+10,bottom-43):lowerScannerY(detail?2:1);
    if(y<0&&!ammo&&detail){detail=nullptr;y=lowerScannerY(1);}
    if(y<0)return;
    panel(text,ammo?SCREENWIDTH-68:SCREENWIDTH/2,y,
          target.health/float(std::max(1,target.maxHealth)),abyssal?0xffe3b2c9u:0xffdfc6b8u);
    if(detail)panel(detail,SCREENWIDTH/2,y+11,1.f,detailColor);
}
static void abyssalStatusHud(unsigned *out) {
    if(!worldPending||!settings.abyssalVisuals||displayplayer!=consoleplayer)return;
    const int corrupt=P_AbyssalCorrupted(players[consoleplayer].mo);
    const int t=corrupt?corrupt:P_AbyssalBurning(players[consoleplayer].mo);if(!t)return;
    char text[32];std::snprintf(text,sizeof(text),corrupt?"CORRUPTED BLOOD %d":"ABYSSAL FIRE %d",(t+TICRATE-1)/TICRATE);
    const int left=visorAllowed()?std::max(4,(SCREENWIDTH-int(std::strlen(text))*4)/2):std::max(4,viewwindowx+4),top=visorAllowed()?110:std::max(4,viewwindowy+6);
    auto pixel=[&](int x,int y,unsigned c){if(x>=0&&x<SCREENWIDTH&&y>=0&&y<SCREENHEIGHT)out[y*SCREENWIDTH+x]=c;};
    for(int y=top-2;y<top+7;++y)for(int x=left-2;x<left+int(std::strlen(text))*4+2;++x)pixel(x,y,0xd020142bu);
    for(int n=0;text[n];++n)if(const char *bits=hudGlyph(text[n]))for(int r=0;r<5;++r)for(int c=0;c<3;++c)if(bits[r*3+c]=='1')pixel(left+n*4+c,top+r,0xffe5b4e5u);
}
std::vector<unsigned> hudPixels(const unsigned *pixels,int renderW,int renderH) {
    float podiumRect[4];
    if(Arcade_PodiumRect(podiumRect)&&!arcadePodiumTexture){
        SDL_Surface *png=SDL_LoadPNG_IO(SDL_IOFromConstMem(arcade_podium_png,sizeof(arcade_podium_png)),true);
        SDL_Surface *rgba=png?SDL_ConvertSurface(png,SDL_PIXELFORMAT_RGBA32):nullptr;
        SDL_DestroySurface(png);
        if(rgba){arcadePodiumTexture=gpuCreateTexture(GpuFormat::RGBA8,rgba->w,rgba->h,rgba->pixels,rgba->pitch);SDL_DestroySurface(rgba);}
        arcade_podium_hires=arcadePodiumTexture?1:0;
    }
    constexpr int layerSize=SCREENWIDTH*SCREENHEIGHT;
    const bool only=worldPending&&speedrunOnlyHud(settings);
    const bool visor=visorMessagesVisible();
    std::vector<unsigned> overlay(layerSize*3,0);
    if(!only||menuactive||paused||automapactive||Arcade_MenuOpen()||Menu_BrandOpen()) {
        std::copy_n(pixels,layerSize,overlay.begin());
        if(worldPending)for(int i=0;i<layerSize;++i)overlay[i]=(overlay[i]&0xffffff)|(unsigned)v_overlaymask[i]<<24;
    }
    if(Arcade_MenuOpen()||Menu_BrandOpen()){
        std::vector<unsigned> ranks(SCREENWIDTH*SCREENHEIGHT,0);
        // Render-time animation avoids the old eight-tic colour jumps.
        double time=SDL_GetTicksNS()*1e-9;
        for(int i=0;i<SCREENWIDTH*SCREENHEIGHT;++i)if(arcade_rank_pixels[i]){
            unsigned tag=arcade_rank_pixels[i];int rank=tag>>24,x=i%SCREENWIDTH,y=i/SCREENWIDTH;
            float r,g,b;
            if(rank==1||rank==4){
                float hue=float(time*(rank==4?.10:.19)+x*(rank==4?.009:.035));hue-=std::floor(hue);
                auto channel=[&](float offset){float h=std::fmod(hue+offset,1.f);return .24f+.76f*std::clamp(std::abs(h*6-3)-1,0.f,1.f);};
                r=channel(0);g=channel(2.f/3);b=channel(1.f/3);
                float shine=.18f*std::pow(std::max(0.f,std::sin(float(time*2.2-x*.25))),12.f);
                r+=shine*(1-r);g+=shine*(1-g);b+=shine*(1-b);
            }else if(rank==2){
                float shine=std::pow(std::max(0.f,std::sin(float(time*2.1-x*.22))),18.f);
                r=.70f+.22f*shine;g=.22f+.40f*shine;b=1.f;
            }else{
                // Silver remains quieter than the animated top two.
                float silver=.69f+.12f*(1+std::cos(y*.8f))*.5f;
                r=g=b=silver;
            }
            float shade=rank==4?float(tag&255)/255.f:((tag&255)==2?1.f:.75f);
            ranks[i]=0xff000000u|((unsigned)(b*shade*255)<<16)|((unsigned)(g*shade*255)<<8)|(unsigned)(r*shade*255);
        }
        if(!arcadeRankTexture)arcadeRankTexture=gpuCreateTexture(GpuFormat::RGBA8,SCREENWIDTH,SCREENHEIGHT,ranks.data(),SCREENWIDTH*4);
        else gpuUpdateTexture(arcadeRankTexture,GpuFormat::RGBA8,{{0,0,SCREENWIDTH,SCREENHEIGHT}},ranks.data(),SCREENWIDTH*4);
    }
    speedrunAtlasPanels={};
    if((r_photoactive||director_watch||director_demo&&demoplayback)&&!menuactive){if(!r_photoactive)std::fill(overlay.begin(),overlay.end(),0);}
    else {
        if(!only) {
            modernHud(overlay.data()+layerSize,unifiedHudSelected(),visor);
            combatWidgets(overlay.data(),true,false,visor);
            if(visor)visorHeader(overlay.data());
            equipmentHud(overlay.data(),renderW,renderH);
            abyssalStatusHud(overlay.data());
        }
        classicPlasmaHud(overlay.data());
        combatWidgets(overlay.data()+layerSize*2,false,true);
    }
    directorMarkers(overlay);
    if(!r_photoactive&&!(director_demo&&demoplayback)){
        if(!only) {
            keyNotice(overlay);
            keyHandNotice();
            toastyNotice();
            romeroNotice();
        }else {keyHandVisible=0;toastyVisible=0;romeroAge=-1;}
        wheelDraw(overlay);
    }else {keyHandVisible=0;toastyVisible=0;romeroAge=-1;}
    if(!only&&!r_photoactive&&settings.fps&&worldPending&&!menuactive&&fps>0&&!(director_demo&&demoplayback)) {
        // Readable in fullscreen, independent of HUD layout and scale.
        char lines[2][48];snprintf(lines[0],48,"%.0f FPS",fps);
        snprintf(lines[1],48,"%.1f MS / MAX %.1f",frameMs,peakFrameMs);
        auto glyph=[](char c)->const Image* {
            if(c==' ')return nullptr;
            char name[9];snprintf(name,sizeof(name),"STCFN%03d",int((unsigned char)c));
            int lump=W_CheckNumForName(name);return lump<0?nullptr:&lumpImage(lump,false);
        };
        const byte *pal=(const byte*)W_CacheLumpName((char*)"PLAYPAL",PU_CACHE);
        for(int row=0;row<2;++row) {
            int width=0;for(char c:std::string(lines[row])){auto im=glyph(c);width+=im?im->width:4;}
            int x=visor?SCREENWIDTH-width-4:(SCREENWIDTH-width)/2;
            int y=3+row*12+(arcade_active?36:0);
            for(int yy=y-1;yy<std::min(SCREENHEIGHT,y+10);++yy)
                for(int xx=std::max(0,x-3);xx<std::min(SCREENWIDTH,x+width+3);++xx)overlay[yy*SCREENWIDTH+xx]=0xd010151a;
            for(char c:std::string(lines[row])) {
                auto im=glyph(c);if(!im){x+=4;continue;}
                for(int yy=0;yy<im->height;++yy)for(int xx=0;xx<im->width;++xx) {
                    size_t at=(yy*im->width+xx)*2;
                    if(!im->pixels[at+1]||x+xx<0||x+xx>=SCREENWIDTH||y+yy>=SCREENHEIGHT)continue;
                    auto rgb=pal+im->pixels[at]*3;unsigned shade=std::max({rgb[0],rgb[1],rgb[2]});
                    overlay[(y+yy)*SCREENWIDTH+x+xx]=0xff000000|(shade<<16)|(shade<<8)|shade;
                }
                x+=im->width;
            }
        }
    }
    return overlay;
}
// Current sector light and heights for seam blending and contact shading;
// w is 0 indoors, and under a sky packOutdoor.
std::vector<std::array<float,4>> sectorInfo() {
    std::vector<std::array<float,4>> info(std::max(1,numsectors));
    if(worldPending)for(int i=0;i<numsectors;++i)
        info[i]={lighting(&sectors[i]),floorZ(&sectors[i]),ceilZ(&sectors[i]),
            sectors[i].ceilingpic==skyflatnum?packOutdoor(&sectors[i]):0.0f};
    if(worldPending)appendWear(info);
    return info;
}
// -rendercheck <png> saves the first 3D frame after tic 10 (or -rendertic N)
// and quits; -rendersettings opens the F4 panel for that frame first.
// -renderframes M -renderevery K: M frames K tics apart, laid out as one contact
// sheet (-rendersheet columns, default 4) of the 3D view cropped to
// -rendercrop x0,y0,x1,y1 (shares of the frame) and scaled by -renderscale.
static int renderArg(const char *name,int fallback) {
    int at=M_CheckParm((char*)name);
    return at&&at+1<myargc?atoi(myargv[at+1]):fallback;
}
static int renderFramesTaken=0;
bool renderCheckDue() {
    int after=renderArg("-rendertic",10)+renderFramesTaken*std::max(1,renderArg("-renderevery",1));
    bool due=M_CheckParm((char*)"-rendercheck")&&worldPending&&gametic>after;
    if(due&&M_CheckParm((char*)"-rendersettings")&&!I_Render3DSettingsOpen()) {I_Render3DSettingsMenu();return false;}
    return due;
}
void saveScreenshot(const void *bgra,int width,int height,int stride) {
    const char *folder=SDL_getenv("HELLFORGE_SCREENSHOTS");
    if(!folder||!*folder)folder=SDL_getenv("TUIN_SCREENSHOTS");
    if(!folder||!*folder)folder="Screenshots";
    SDL_CreateDirectory(folder);
    char path[4096];snprintf(path,sizeof(path),"%s/%s-%llu.png",folder,Game_Title(),(unsigned long long)SDL_GetTicksNS());
    int test=M_CheckParm((char*)"-rendercheck");
    const char *output=test&&test+1<myargc?myargv[test+1]:profile.screenshotPath?profile.screenshotPath:path;
    profile.screenshotPath=nullptr;
    SDL_Surface *surface=bgra?SDL_CreateSurfaceFrom(width,height,SDL_PIXELFORMAT_BGRA32,(void*)bgra,stride):nullptr;
    int frames=test?renderArg("-renderframes",1):1;
    if(frames>1&&surface) {
        static SDL_Surface *sheet=nullptr;
        float crop[4]={0.1f,0.2f,0.9f,0.84f},scale=0.25f;
        int at=M_CheckParm((char*)"-rendercrop");
        if(at&&at+1<myargc)sscanf(myargv[at+1],"%f,%f,%f,%f",&crop[0],&crop[1],&crop[2],&crop[3]);
        at=M_CheckParm((char*)"-renderscale");
        if(at&&at+1<myargc)scale=(float)atof(myargv[at+1]);
        SDL_Rect from={(int)(crop[0]*width),(int)(crop[1]*height),(int)((crop[2]-crop[0])*width),(int)((crop[3]-crop[1])*height)};
        int columns=std::max(1,renderArg("-rendersheet",4)),cw=std::max(1,(int)(from.w*scale)),ch=std::max(1,(int)(from.h*scale)),gap=4;
        if(!sheet) {
            int rows=(frames+columns-1)/columns;
            sheet=SDL_CreateSurface(columns*(cw+gap)+gap,rows*(ch+gap)+gap,SDL_PIXELFORMAT_BGRA32);
            SDL_FillSurfaceRect(sheet,nullptr,SDL_MapSurfaceRGB(sheet,24,24,28));
        }
        int n=renderFramesTaken++;
        SDL_Rect to={gap+(n%columns)*(cw+gap),gap+(n/columns)*(ch+gap),cw,ch};
        SDL_BlitSurfaceScaled(surface,&from,sheet,&to,SDL_SCALEMODE_LINEAR);
        SDL_DestroySurface(surface);
        fprintf(stderr,"Render frame %d of %d at tic %d.\n",n+1,frames,gametic);
        if(renderFramesTaken<frames)return;
        surface=sheet;
    }
    bool saved=surface&&SDL_SavePNG(surface,output);SDL_DestroySurface(surface);
    if(!test&&r_photoactive)photoCaptureFeedback(saved,output);
    if(!test) players[consoleplayer].message=(char*)(saved?"SCREENSHOT SAVED":"SCREENSHOT FAILED");
    fprintf(stderr,"Screenshot %s: %s (%dx%d).\n",saved?"saved":"failed",output,width,height);
    if(test) {if(!saved)I_Error((char*)"Render check could not save image");I_Quit();}
}
void updateTitle(int width,int height,const char *renderer) {
    ++frameCount;
    uint64_t now=SDL_GetTicksNS();
    if(previousFrame)framePeak=std::max(framePeak,float((now-previousFrame)/1e6));
    previousFrame=now;
    if(!titleTime){titleTime=now;frameCount=0;}
    if(now-titleTime>1000000000) {
        fps=frameCount*1e9/(now-titleTime);frameMs=1000.f/std::max(fps,1.f);peakFrameMs=framePeak;framePeak=0;
        frameCount=0;titleTime=now;
        char rate[32]="";if(settings.fps)snprintf(rate,sizeof(rate)," ÃƒÆ’Ã†â€™ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â· %.0f fps",fps);
        char title[256];snprintf(title,sizeof(title),"%s ÃƒÆ’Ã†â€™ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â· %s ÃƒÆ’Ã†â€™ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â· %dx%d%s%s ÃƒÆ’Ã†â€™ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â· F4: graphics ÃƒÆ’Ã†â€™ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â· F7: screenshot ÃƒÆ’Ã†â€™ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â· Esc: menu",
            Game_Title(),settings.accelerated?renderer:"Classic",width,height,rate,
            Game_HasEffect(GAME_EFFECT_FLASHLIGHT)?" ÃƒÆ’Ã†â€™ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â· F: flashlight":"");
        SDL_SetWindowTitle(gameWindow,title);
    }
}
} // namespace doom3d


// Backend-independent parts of the renderer interface.
using namespace doom3d;
void I_Render3DStartFrame(void) {
    worldPending=false;v_overlayactive=false;
    if(settings.accelerated&&doom_terror::dynamicMode(settings.chromaticAberration))syncTerror(terrorPlayer());
}
#ifdef DOOM_TEST_DRIVER
extern "C" int I_TestLightingModelTransition(int frame) {
    using namespace doom_lighting_model;
    struct Preset {int model,baked,emissive;};
    static constexpr Preset presets[]={{Enhanced,1,1},{Hybrid,1,1},{Physical,1,1},
        {Physical,0,1},{Physical,1,1},{Physical,1,0},{Physical,1,1},{Hybrid,1,1},{Enhanced,1,1}};
    static unsigned expectedSerial;
    const auto &preset=presets[frame/3];
    if(frame%3==0) {
        settings.lightingModel=preset.model;
        settings.bakedLights=preset.baked;
        settings.emissive=preset.emissive;
        settings.gridSpriteLight=settings.bounce=1;
        expectedSerial=lightBakeSerial+(preset.baked&&lightBakeKey!=lightBakeInputs()?1:0);
        return 0;
    }

    int expectedModel=preset.baked&&preset.emissive?preset.model:Enhanced;
    if(settings.lightingModel!=preset.model||effectiveLightingModel(settings)!=expectedModel||
        lightBakeSerial!=expectedSerial||bakesPending()||bakedLightsActive!=(preset.baked!=0)||
        (preset.baked&&staticSerial!=lightBakeSerial))
        I_Error((char*)"Lighting model transition has stale bake state at frame %d",frame);

    bool indoor=false,outdoor=false;
    for(int i=0;i<numsectors;++i) {
        const auto &sector=sectors[i];
        const auto authored=sector.lightlevel;
        float expected=lampLightLevel(&sector)/255.f;
        if(sector.ceilingpic!=skyflatnum&&expectedModel!=Enhanced) {
            indoor=true;
            expected=std::clamp(expected,0.f,1.f)*(expectedModel==Hybrid?.25f:.05f);
        } else {
            if(preset.baked)expected-=lampDrop[i];
            if(sector.ceilingpic==skyflatnum) {outdoor=true;expected=settings.sun?expected*levelMood().outdoor*celestialProfile(activeCelestial,settings.eclipsePresentation,settings.eclipseWorldIntensity).ambient:.12f;}
            else indoor=true;
            expected=std::clamp(expected,.12f,1.f);
        }
        if((size_t)i<shotDim.size())expected*=shotDim[i];
        if(std::abs(lighting(&sector)-expected)>1e-6f||lighting(&sector,true)!=1.f||sector.lightlevel!=authored)
            I_Error((char*)"Incorrect sector ambient in mode %d, sector %d",expectedModel,i);
    }
    if(!indoor||!outdoor)I_Error((char*)"Lighting model test map needs both interior and sky sectors");
    if(frame%3==2)fprintf(stderr,"Illumination transition %d: model %d, direct generation %u.\n",frame/3,expectedModel,lightBakeSerial);
    return frame==(int)std::size(presets)*3-1;
}

extern "C" void I_TestBundledModSettings() {
    int weapons=settings.fluidWeapons,sounds=settings.fluidSounds,monsters=settings.fluidMonsters;
    int digSetting=settings.breakableWalls;
    for(int value=0;value<2;++value){settings.breakableWalls=value;applySettings();if(p_breakablewalls!=value)I_Error((char*)"Breakable walls live toggle failed");}
    settings.breakableWalls=digSetting;applySettings();
    {
        int blow=settings.doorBlowout,key=settings.keyDoorShield,remote=settings.switchDoorShield,breach=settings.breachDoors;
        settings.doorBlowout=settings.keyDoorShield=settings.switchDoorShield=settings.breachDoors=1;
        settings.breakableWalls=0;applySettings();
        if(p_destructibledoors||p_keydoorshield||p_switchdoorshield||p_breachdoors)I_Error((char*)"Destruction master failed to disable doors");
        settings.breakableWalls=1;applySettings();
        if(!p_destructibledoors||!p_keydoorshield||!p_switchdoorshield||!p_breachdoors)I_Error((char*)"Door preferences not restored with master");
        settings.doorBlowout=blow;settings.keyDoorShield=key;settings.switchDoorShield=remote;settings.breachDoors=breach;settings.breakableWalls=digSetting;applySettings();
    }
    int throughSetting=settings.throughWalls;
    for(int value=0;value<2;++value){settings.throughWalls=value;applySettings();if(p_throughwalls!=value)I_Error((char*)"Through-wall breach live toggle failed");}
    settings.throughWalls=throughSetting;applySettings();
    int doorsSetting=settings.breachDoors;
    for(int value=0;value<2;++value){settings.breachDoors=value;applySettings();if(p_breachdoors!=(value&&settings.breakableWalls))I_Error((char*)"Door breach live toggle failed");}
    settings.breachDoors=doorsSetting;applySettings();
    int damageSetting=settings.wallDamage;
    for(int value:{100,250,500}){settings.wallDamage=value;applySettings();if(p_wall_damage!=value)I_Error((char*)"Wall damage live setting failed");}
    settings.wallDamage=damageSetting;applySettings();
    int deeperSetting=settings.deeperDig;
    for(int value=0;value<2;++value){settings.deeperDig=value;applySettings();if(p_deeperdig!=value)I_Error((char*)"Deeper digging live toggle failed");}
    settings.deeperDig=deeperSetting;applySettings();
    int aggressiveSetting=settings.aggressiveAI;
    for(int value=0;value<2;++value){settings.aggressiveAI=value;applySettings();if(p_aggressiveai!=value)I_Error((char*)"Aggressive AI live toggle failed");}
    settings.aggressiveAI=aggressiveSetting;applySettings();
    int pursuitSetting=settings.persistentPursuit;
    for(int value=0;value<2;++value){settings.persistentPursuit=value;applySettings();if(p_persistentpursuit!=value)I_Error((char*)"Pursuit live toggle failed");}
    settings.persistentPursuit=pursuitSetting;applySettings();
    int patrolSetting=settings.monsterPatrols;
    for(int value=0;value<2;++value){settings.monsterPatrols=value;applySettings();if(p_monsterpatrols!=value)I_Error((char*)"Patrol live toggle failed");}
    settings.monsterPatrols=patrolSetting;applySettings();
    bool hq=ModSounds_Has("MRIntW/HQ/ShotgunPumpDown");
    for(int mask=0;mask<8;++mask) {
        settings.fluidWeapons=mask&1;settings.fluidSounds=(mask>>1)&1;settings.fluidMonsters=(mask>>2)&1;applySettings();
        if(bool(P_FluidWeaponsEnabled())!=bool((mask&1)&&M_CheckParm((char*)"-fluidweapons")))I_Error((char*)"Weapon toggle failed");
        if(bool(P_FluidEnabled())!=bool((mask&4)&&M_CheckParm((char*)"-fluidmonsters")&&!demoplayback&&!demorecording&&!netgame))I_Error((char*)"Monster toggle failed");
        if(hq&&bool(ModSounds_Has("MRIntW/HQ/ShotgunPumpDown"))!=bool(mask&2))I_Error((char*)"SFX addon toggle failed");
        if(M_CheckParm((char*)"-modsounds")) {
            mod_sound_view sample;char error[512];
            const char *name=(hq&&(mask&2))?"MRIntW/HQ/PistolFire":"MRIntW/PistolFire";
            if(!ModSounds_Get(name,0,&sample,error,sizeof(error)))I_Error((char*)"Sound toggle decode: %s",error);
        }
    }
    settings.fluidWeapons=weapons;settings.fluidSounds=sounds;settings.fluidMonsters=monsters;applySettings();
    puts("Bundled mods: all eight live toggle combinations and sound-bank switching passed.");
}
extern "C" void I_TestSmoothActor(mobj_t *actor){
    float step=actor->info->speed/4.f;
    for(float fraction:{0.f,.25f,.5f,.75f,1.f}){
        float x,y,z;interpolatedPosition(*actor,fraction,x,y,z);
        if(std::abs(x-(units(actor->x)-step+step*fraction))>.0001f)
            I_Error((char*)"Monster render interpolation skipped a subframe");
    }
}
#endif
int I_Render3DWheelOpen(void){return wheelState.active;}
int I_Render3DEquipmentKey(int scancode){
    if(scancode&&equipmentViewAllowed()&&!paused&&P_SpecialEnabled()){
        if(scancode==settings.specialDeployKey)return SPECIAL_DEPLOY;
        if(scancode==settings.specialSwitchKey)return SPECIAL_SWITCH;
    }
    if(!scancode||!equipmentViewAllowed()||!P_InventoryEnabled()||paused||
       scancode==settings.peekLeft||scancode==settings.peekRight||scancode==settings.plasmaProfileKey)return 0;
    const auto item=P_InventoryState(&players[consoleplayer],EQUIPMENT_NIGHT_AMPLIFIER);
    if(item.level&&scancode==settings.equipmentKey)return EQUIPMENT_TOGGLE;
    if(item.level>=2&&scancode==settings.equipmentModeKey)return EQUIPMENT_MODE;
    return 0;
}
int I_Render3DPlasmaProfileKey(int scancode){
    return scancode && scancode==key_plasma_profile && !I_Render3DWheelOpen();
}
int I_Render3DPeekKey(int scancode,int down){
    if(!peekAllowed())return 0;
    int direction=scancode&&scancode==settings.peekLeft?-1:scancode&&scancode==settings.peekRight?1:0;
    if(!direction)return 0;
    if(peekLevel!=r_levelserial||peekPlayer!=displayplayer)resetPeek();
    peekLevel=r_levelserial;peekPlayer=displayplayer;
    if(direction<0)peekHeldLeft=down!=0;else peekHeldRight=down!=0;
    peekDirection=int(peekHeldRight)-int(peekHeldLeft);
    return 1;
}
void I_Render3DPeekReset(void){resetPeek();}
extern "C" int I_Render3DPeekOrigin(mobj_t *actor,fixed_t *x,fixed_t *y,fixed_t *z){
    if(!peekAllowed()||actor!=players[displayplayer].mo||peekLevel!=r_levelserial||std::abs(peekAmount)<.001f)return 0;
    float yaw=double(actor->angle)*(6.283185307179586/4294967296.0);
    float sign=peekAmount<0?-1.f:1.f,dx=std::sin(yaw)*sign,dy=-std::cos(yaw)*sign;
    float angle=std::abs(peekAmount)/24.f*.785398163f;
    float reach=34.f*std::sin(angle),drop=34.f*(1-std::cos(angle));
    float eye[3]={units(actor->x),units(actor->y),units(actor->player->viewz)};
    float amount=peekClearance(eye,dx,dy,reach,-drop/reach);
    *x=actor->x+fixed_t(dx*amount*FRACUNIT);*y=actor->y+fixed_t(dy*amount*FRACUNIT);
    *z=actor->player->viewz-fixed_t(drop*(amount/reach)*FRACUNIT);
    return 1;
}

#ifdef DOOM_TEST_DRIVER
extern "C" void I_TestCornerPeek(void){
    Settings saved=settings;settings.cornerPeek=settings.accelerated=1;
    settings.peekLeft=SDL_SCANCODE_Z;settings.peekRight=SDL_SCANCODE_C;
    I_Render3DPeekReset();
    mobj_t *m=players[displayplayer].mo;fixed_t x=m->x,y=m->y,z=m->z;
    if(!I_Render3DPeekKey(SDL_SCANCODE_Z,1)||peekDirection!=-1)I_Error((char*)"Peek left press failed");
    I_Render3DPeekKey(SDL_SCANCODE_Z,1);
    if(peekDirection!=-1)I_Error((char*)"Peek repeat toggled hold");
    Uniforms view{};view.eye[0]=units(x);view.eye[1]=units(y);view.eye[2]=units(players[displayplayer].viewz);view.right[0]=1;view.up[2]=1;
    peekClock=SDL_GetTicksNS()-50000000;applyPeek(view);
    if(peekAmount>=0||std::abs(peekAmount)>8.1f)I_Error((char*)"Peek smoothing failed");
    I_Render3DPeekKey(SDL_SCANCODE_C,1);if(peekDirection!=0)I_Error((char*)"Opposed peek keys should center");
    I_Render3DPeekKey(SDL_SCANCODE_Z,0);if(peekDirection!=1)I_Error((char*)"Remaining held peek key lost");
    I_Render3DPeekKey(SDL_SCANCODE_C,0);if(peekDirection!=0)I_Error((char*)"Peek release failed");
    for(int i=0;i<4;++i){peekClock=SDL_GetTicksNS()-50000000;applyPeek(view);}
    if(peekAmount!=0||m->x!=x||m->y!=y||m->z!=z)I_Error((char*)"Peek moved player or failed to return");
    I_Render3DPeekKey(SDL_SCANCODE_Z,1);paused=true;applyPeek(view);paused=false;
    if(peekDirection||peekHeldLeft||peekAmount)I_Error((char*)"Peek stuck after pause");
    settings.cornerPeek=0;if(I_Render3DPeekKey(SDL_SCANCODE_Z,1))I_Error((char*)"Disabled peek consumed key");settings.cornerPeek=1;
    demoplayback=true;if(I_Render3DPeekKey(SDL_SCANCODE_Z,1))I_Error((char*)"Peek active during demo");demoplayback=false;
    settings.peekLeft=SDL_SCANCODE_V;
    if(I_Render3DPeekKey(SDL_SCANCODE_Z,1)||!I_Render3DPeekKey(SDL_SCANCODE_V,1))I_Error((char*)"Peek remapping failed");
    I_Render3DPeekReset();
    int checked=0;
    for(int i=0;i<numlines&&!checked;++i){const line_t &line=lines[i];if(line.backsector||!line.frontsector)continue;
        float dx=units(line.dx),dy=units(line.dy),length=std::hypot(dx,dy);if(length<64)continue;
        float nx=dy/length,ny=-dx/length;
        float eye[3]={(units(line.v1->x)+units(line.v2->x))*.5f+nx*8,(units(line.v1->y)+units(line.v2->y))*.5f+ny*8,units(line.frontsector->floorheight)+41};
        if(R_PointInSubsector(fixed_t(eye[0]*FRACUNIT),fixed_t(eye[1]*FRACUNIT))->sector!=line.frontsector)continue;
        float amount=peekClearance(eye,-nx,-ny,24);
        if(amount>5.1f)I_Error((char*)"Peek camera passed solid wall");checked=1;
    }
    if(!checked)I_Error((char*)"No wall fixture for peek camera");
    // Full lean in open space must reach 12 degrees while preserving an
    // orthonormal view basis; collision reduces the lean instead of clipping.
    int open=0;
    float eye[3]={units(x),units(y),units(players[displayplayer].viewz)};
    for(int n=0;n<8&&!open;++n){float a=n*.785398163f,dx=std::cos(a),dy=std::sin(a);
        if(peekClearance(eye,dx,dy,24.04163f,-.41421356f)<24.04f)continue;
        I_Render3DPeekKey(SDL_SCANCODE_C,1);
        for(int step=0;step<4;++step){view=Uniforms{};std::copy(eye,eye+3,view.eye);view.right[0]=dx;view.right[1]=dy;view.up[2]=1;
            peekClock=SDL_GetTicksNS()-50000000;applyPeek(view);}
        if(std::abs(cornerPeekRoll-.20943951f)>.001f||view.eye[2]>=eye[2]-9.9f)I_Error((char*)"Full peek did not use gentle 12-degree tilt along arc");
        float dot=0,len=0;for(int i=0;i<3;++i){dot+=view.right[i]*view.up[i];len+=view.right[i]*view.right[i];}
        if(std::abs(dot)>.001f||std::abs(len-1)>.001f)I_Error((char*)"Peek distorted camera basis");
        angle_t oldAngle=m->angle;
        double yaw=std::atan2(double(dx),double(-dy));if(yaw<0)yaw+=6.283185307179586;
        m->angle=angle_t(yaw*(4294967296.0/6.283185307179586));
        fixed_t sx=x,sy=y,sz=z;
        if(!P_PeekShotOrigin(m,&sx,&sy,&sz)||std::abs(units(sx)-view.eye[0])>.01f||std::abs(units(sy)-view.eye[1])>.01f||std::abs(units(sz)-view.eye[2])>.01f)
            I_Error((char*)"Peek firing origin does not match camera");
        P_LineAttack(m,m->angle,64*FRACUNIT,0,0);
        if(std::abs(trace.x-sx)>FRACUNIT||std::abs(trace.y-sy)>FRACUNIT)I_Error((char*)"Hitscan did not use leaning origin");
        if(cornerPeekAim[0]||cornerPeekAim[1])I_Error((char*)"Peek crosshair left screen centre");
        m->angle=oldAngle;
        open=1;I_Render3DPeekReset();
        sx=x;sy=y;sz=z;
        if(P_PeekShotOrigin(m,&sx,&sy,&sz)||sx!=x||sy!=y||sz!=z)I_Error((char*)"Inactive peek changed shot origin");
    }
    if(!open)I_Error((char*)"No open-space fixture for full lean");
    Settings config{};readOption(config,"peek_left",SDL_SCANCODE_V);readOption(config,"corner_peek",0);
    readOption(config,"peek_right",SDL_SCANCODE_F4);
    if(config.peekLeft!=SDL_SCANCODE_V||config.cornerPeek||config.peekRight!=SDL_SCANCODE_C)I_Error((char*)"Peek config validation failed");
    FILE *file=tmpfile();if(!file)I_Error((char*)"Peek config test file failed");
    writeOptions(file,config);rewind(file);Settings restored{};char key[128];double value;
    while(fscanf(file,"%127s %lf",key,&value)==2)readOption(restored,key,value);
    fclose(file);
    if(restored.peekLeft!=config.peekLeft||restored.peekRight!=config.peekRight||restored.cornerPeek!=config.cornerPeek)I_Error((char*)"Peek bindings did not persist");
    settings=saved;I_Render3DPeekReset();
}
#endif
extern "C" int I_TestWheelInterpolation(void){
    uint64_t saved=tickTime,now=SDL_GetTicksNS();
    bool wasOpen=wheelState.active;wheelState.active=true;tickTime=now;
    worldInterpolation(now);
    int ok=1;
    for(int i=1;i<=5;++i){
        double f=worldInterpolation(now+uint64_t(i)*100000000);
        if(std::abs(f-i*.175)>.0001)ok=0;
    }
    wheelState.active=wasOpen;tickTime=saved;
    worldInterpolation(SDL_GetTicksNS());return ok;
}
void I_Render3DWheelKey(int down){
    auto &player=players[consoleplayer];
    if(down>0){
        if(gamestate!=GS_LEVEL||menuactive||paused||demoplayback||demorecording||(netgame&&!lan_session)||player.health<=0)return;
        wheelState.open(r_levelserial,player.readyweapon);
        wheelLoadStockArt();
        return;
    }
    const int choice=wheelState.release(down==0,gamestate==GS_LEVEL&&!menuactive&&!paused&&player.health>0,
        r_levelserial,wheelOwned(wheelState.selected),player.readyweapon);
    if(choice>=0){
        if(lan_session){lan_wheelweapon=choice;++lan_wheelserial;}
        else player.pendingweapon=(weapontype_t)choice;
    }
}
void I_Render3DWheelMove(float x,float y){wheelState.move(x,y);}
int I_Render3DIsAccelerated(void) {return settings.accelerated;}
int I_Render3DModernHUD(void) {return unifiedHudSelected()||speedrunOnlyHud(settings);}
void I_Render3DFullscreenChanged(int enabled) {settings.fullscreen=enabled!=0;}
void I_Render3DLook(float delta) {
    if(!settings.look||!settings.accelerated||demoplayback)return;
    if(settings.invertLook)delta=-delta;
    float gameLook;
    if(Game_LookPitch(&gameLook))Game_Look(-delta*0.002f);
    else pitch=std::clamp(pitch-delta*0.002f,P_UseUZMovement()?-1.55334f:-1.2f,P_UseUZMovement()?1.55334f:1.2f);
}
void I_Render3DToggleFlashlight(void) {if(settings.accelerated&&Game_HasEffect(GAME_EFFECT_FLASHLIGHT))flashlightOn=!flashlightOn;}
void I_Render3DScreenshot(void) {photoSavedAt=0;r_photoNoticeUntil=0;screenshotPending=true;}
const I_Render3DFrameProfile *I_Render3DLastFrame(void) {return &profile.frame;}
void I_Render3DProfileTeleported(void) {surfaceSelection.clear();surfaceLightTime=0;}
void I_Render3DScreenshotTo(const char *path) {photoSavedAt=0;r_photoNoticeUntil=0;profile.screenshotPath=path;screenshotPending=true;}



// Regression fixture invoked by the GPU smoke harness with a real WAD loaded.
extern "C" void I_TestCombatPresentation(void) {
    using namespace doom3d;
    Settings saved=settings;int oldtime=leveltime;
    settings.hitFlinch=settings.deathMotion=settings.deathDirector=settings.deathFalls=settings.wounds=1;
    mobj_t *player=players[consoleplayer].mo;
    const int types[]={MT_POSSESSED,MT_SHOTGUY,MT_CHAINGUY,MT_TROOP,MT_SERGEANT,MT_HEAD,MT_KNIGHT,MT_BRUISER,MT_UNDEAD,MT_VILE,MT_FATSO};
    int directed=0,procedural=0;
    for(int type:types){
        mobj_t *actor=P_SpawnMobj(player->x+96*FRACUNIT,player->y,ONFLOORZ,(mobjtype_t)type);
        watchBodies();int health=actor->health;
        P_DamageMobj(actor,player,player,5);++leveltime;watchBodies();
        ++leveltime;BodyPose pose;if(!bodyPose(*actor,0.5f,pose))I_Error((char*)"Hit reaction missing");
        if(actor->health!=health-5)I_Error((char*)"Presentation changed damage");
        P_DamageMobj(actor,player,player,actor->health+1);++leveltime;watchBodies();
        for(int tick=0;tick<8;++tick){
            DeathView view={actor->sprite,actor->frame,actor->angle,false,1,0,{}};
            if(deathView(*actor,0.5f,view)){
                ++directed;if(view.fall.active)++procedural;
                if(view.fall.rig){std::vector<Vertex> vertices;fallQuads(vertices,{},view.fall,0,0,0,1,0,false);if(vertices.empty())I_Error((char*)"Procedural fall has no geometry");}
            }
            ++leveltime;
        }
        settings.deathDirector=settings.deathMotion=0;
        DeathView off={actor->sprite,actor->frame,actor->angle,false,1,0,{}};
        if(deathView(*actor,.5f,off)||bodyPose(*actor,.5f,pose))I_Error((char*)"Disabled death effects still draw a cached pose");
        settings.deathDirector=settings.deathMotion=1;
        P_RemoveMobj(actor);watchBodies();
    }
    settings.deathDirector=settings.deathFalls=settings.deathMotion=0;
    mobj_t *flinching=P_SpawnMobj(player->x+96*FRACUNIT,player->y,ONFLOORZ,MT_POSSESSED);
    watchBodies();P_DamageMobj(flinching,player,player,5);++leveltime;watchBodies();++leveltime;
    BodyPose pose;
    if(!bodyPose(*flinching,.5f,pose))I_Error((char*)"Living flinch fixture missing");
    P_DamageMobj(flinching,player,player,flinching->health+1);
    if(bodyPose(*flinching,.5f,pose))I_Error((char*)"Living flinch leaked into classic death before watcher");
    ++leveltime;watchBodies();
    if(bodyPose(*flinching,.5f,pose))I_Error((char*)"Classic death gained body motion");
    P_RemoveMobj(flinching);watchBodies();
    puts("PASS classic deaths ignore cached falls and living hit flinches with death effects off");
    if(!directed||!procedural)I_Error((char*)"Varied/procedural deaths not exercised");
    settings=saved;leveltime=oldtime;bodyMotionShutdown();
    printf("Combat presentation: real monster damage, flinches, varied deaths and procedural geometry passed.\n");
}

#ifdef DOOM_MONSTER_BENCHMARK
// Native validation fixture only: real artwork, wounds and body-motion records.
extern "C" void I_TestSpriteFilterScene(int frame){
    using namespace doom3d;static mobj_t *actors[3]={};mobj_t *p=players[0].mo;if(!p)return;
    float yaw=(float)(p->angle*(2*doomPi/4294967296.0)),dx=std::cos(yaw),dy=std::sin(yaw);
    if(frame==0)for(int i=0;i<3;++i){float side=(i-1)*64.f;
        float distance=i<2?-350.f:160.f;
        actors[i]=P_SpawnMobj(p->x+(fixed_t)((dx*distance-dy*side)*FRACUNIT),p->y+(fixed_t)((dy*distance+dx*side)*FRACUNIT),ONFLOORZ,MT_TROOP);
        actors[i]->angle=p->angle+ANG180;actors[i]->tics=-1;
    }
    if(frame==4)woundHit(actors[0],actors[0]->x-(fixed_t)(dx*64*FRACUNIT),actors[0]->y-(fixed_t)(dy*64*FRACUNIT),actors[0]->z+40*FRACUNIT,(fixed_t)(dx*FRACUNIT),(fixed_t)(dy*FRACUNIT),0,5,nullptr);
    if(frame==8)P_DamageMobj(actors[2],p,p,actors[2]->health+1);
    if(frame==12){bodyHit(actors[1],actors[1]->x,actors[1]->y,actors[1]->z+28*FRACUNIT,(fixed_t)(dx*FRACUNIT),(fixed_t)(dy*FRACUNIT),5);P_DamageMobj(actors[1],p,p,5);}
}
#endif

extern "C" void I_TestEffectsPreview(int t){
    using namespace doom3d;static mobj_t *actors[3]={};
    static int last=-1;if(t==last)return;last=t;players[consoleplayer].cheats|=CF_GODMODE;
    mobj_t *p=players[consoleplayer].mo;if(!p)return;
    float angle=(float)(p->angle*(2*doomPi/4294967296.0)),dx=std::cos(angle),dy=std::sin(angle);
    if(t==20){
        int types[]={MT_TROOP,MT_POSSESSED,MT_SHOTGUY};
        for(int i=0;i<3;++i){float side=(i-1)*48.f;
            actors[i]=P_SpawnMobj(p->x+(fixed_t)((dx*128-dy*side)*FRACUNIT),p->y+(fixed_t)((dy*128+dx*side)*FRACUNIT),ONFLOORZ,(mobjtype_t)types[i]);
            actors[i]->angle=p->angle+ANG180;actors[i]->reactiontime=1000;
        }
    }
    if(t==35)for(mobj_t *a:actors){
        bloodHit(a,p,a->x,a->y,a->z+32*FRACUNIT,(fixed_t)(dx*FRACUNIT),(fixed_t)(dy*FRACUNIT),0,5);
        P_DamageMobj(a,p,p,5);a->target=nullptr;a->momx=a->momy=0;
    }
    if(t==55)for(int i=1;i<3;++i){P_DamageMobj(actors[i],p,p,actors[i]->health+1);actors[i]->momx=actors[i]->momy=0;}
    if(t==40||t==60||t==68){
        static char path[1024];snprintf(path,sizeof(path),"%s/effects-%d.png",getenv("DOOM_EFFECTS_OUT"),t);I_Render3DScreenshotTo(path);
    }
    if(t>=80)I_Quit();
}

extern "C" void I_TestPS2Style(int enabled) {
    using namespace doom3d;
    Settings probe{};
    if(probe.ps2Style)I_Error("PS2 style must default off");
    readOption(probe,"ps2_style",1);
    if(!probe.ps2Style)I_Error("PS2 style config did not enable");
    readOption(probe,"ps2_style",0);
    if(probe.ps2Style)I_Error("PS2 style config did not disable");
    int found=0;
    for(auto &tab:optionTabs(probe))for(auto &section:tab.sections)for(auto &o:section.options)
        if(!strcmp(o.key,"ps2_style")) {
            ++found;probe.accelerated=0;
            if(o.isEnabled(probe))I_Error("PS2 style enabled for software renderer");
            probe.accelerated=1;
            if(!o.isEnabled(probe))I_Error("PS2 style unavailable for GPU renderer");
        }
    if(found!=1)I_Error("Missing or duplicate PS2 option");
    int filter=settings.filter,retro=settings.retro,palette=settings.palette;
    readOption(settings,"ps2_style",enabled);
    if(settings.filter!=filter||settings.retro!=retro||settings.palette!=palette)I_Error("PS2 style changed other preferences");
    printf("PASS PS2 style config, defaults, dependency and independent toggle %d\n",enabled);
}
