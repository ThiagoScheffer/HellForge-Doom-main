/* Weather: rain under the sky (settings.weather). Whether a map rains is
   authored, not derived: the episode's mood says so (levelMood, Game_Mood),
   or the player asks for rain everywhere. It pours from the start to the
   end of the map, driven slant by a wind of its own, apart from the sun:
   the way the episode's mood says (rainAngle), or the level picks it.
   Drawn as streaks of whole Doom pixels with interpolated render time,
   falling from the sky ceiling and splashing where they land; on
   liquids they ring. Through a broken window the wind blows it in, and the
   floor and wall under the window soak (wear.cpp draws them wet). The ground
   under the sky soaks and dries using shelter baked once (bakeWetness). The glass draws its drops itself (glass.frag), the ground its
   wetness (wear.glsl), the ambience its sound. Weather uses its own random
   numbers. In Hell, local lightning can also resurrect a corpse. */
#include "internal.h"
#include "rain_rules.h"
#include "../atmospheric_light.h"
#include "../abyssal_environment.h"
#include <type_traits>
#include <cstdlib>
#include "storm_audio.h"
#include "../storm_atmosphere.h"
#include "../episode_atmosphere.h"
#include "../lightning_interactions.h"
#include "../corpse_decomposition.h"
#include "../wad_probe.h"
#include "../../../volume.h"
extern "C" {
#include "../audio/sound_options.h"
#include "../../linuxdoom-1.10/p_solid.h"
#include "../../linuxdoom-1.10/p_local.h"
#include "../../linuxdoom-1.10/m_arcade.h"
}

namespace doom3d {
// Soft Fluid smoke masks are appended to the existing textured-effect
// batches after buildImpacts() has cleared them. No weapon particles,
// gameplay RNG, or new image keys are involved.
void fluidWeatherSmoke(const Uniforms &camera,float x,float y,float z,
    float radiusX,float radiusZ,const std::array<float,3> &color,
    float alpha,float rotation,int mask);
void drawHellfireGlow(const Uniforms &camera,lab::Vec at,float width,float height,
                     float roll,const std::array<float,3> &color,float alpha,bool additive,
                     bool floorAligned=false);

float rainNow=0,wetNow=0,glassWetNow=0;
float sunWeatherFactor=1.0f;
float dynamicCloudNow=0.f;
float liveStormCoverage() {return doom_cycle::coverage(atmosphericCloudCoverage(),rainNow,stormCurtainNow);}
int stormBoltLayerNow=0;
float stormFlashNow=0,stormBoltNow=0,stormBoltAzimuthNow=0,stormBoltSeedNow=0;
float stormCurtainNow=0,stormHazeNow=0;
int episodeAtmosphereNow=0; // Selected profile that drives themed atmospheric effects.
int episodeLightningProfileNow=0; // Map/profile identity used by electrical effects independently of atmosphere rendering.
float deimosBlizzardNow=0,deimosGustNow=0; // D2.1: cosmetic-only whiteout progression.
float starportDustNow=0,starportGustNow=0; // E1: dry sandstorm intensity and gusts.
float citySmokeNow=0,bloodHellMistNow=0; // E2/E3: themed haze, without water rain.
float rainWind[2]={0,0};
namespace {
namespace hellfire=doom_episode::hellfire;
hellfire::State fallingHellfire;
unsigned weatherLevelSerial=~0u,soakPaneSerial=~0u;
uint32_t weatherSeed=0;
doom_storm::State stormState;
doom_cycle::Front livingFront;
doom_abyssal::RainTimeline abyssalRainTimeline;
bool livingFrontActive=false;
// Only coordinates survive an event: never retain a mobj_t* across tics.
struct LocalStrike {
    float x=0,y=0,ground=0,crownZ=0,skyZ=0,crownOffset=0;
    int born=-1,sector=-1,type=-1,sprite=-1,spriteLump=-1,impactTic=-1;
    bool impactProcessed=false,corpse=false;
    std::uint32_t seed=0;
};
struct BurningTree {
    float x=0,y=0,ground=0,height=0,crownZ=0;
    int born=-1,sector=-1,type=-1,sprite=-1;
    std::uint32_t seed=0;
};
struct CharredTree {
    float x=0,y=0;
    int sector=-1,type=-1,sprite=-1;
};
// Bounded per-map history: prefer never-hit trees, then those struck least
// recently. This distributes strikes across TRE1 and TRE2 instead of repeatedly
// favoring whichever tree is nearest the player. No retained actor pointers.
struct TreeStrikeHistory {
    float x=0,y=0;
    int sector=-1,type=-1,sprite=-1;
    unsigned hits=0,order=0;
};
LocalStrike localStrike;
std::array<BurningTree,doom_strike::maxBurningTrees> treeFires{};
std::array<CharredTree,doom_strike::maxCharredTrees> charredTrees{};
int charredCount=0;
std::array<TreeStrikeHistory,doom_strike::maxStrikeHistory> treeHistory{};
int historyCount=0;
unsigned strikeOrder=0;
doom_strike::CloseThunder treeCloseThunder{};
struct StormLightSite {
    float x=0,y=0,z=0,radius=0,inX=0,inY=0,score=0;
    int line=-1,outer=-1,inner=-1,frame=-1,pane=-1;
};
std::array<StormLightSite,2> stormOpenings{};
unsigned stormOpeningEvent=0,stormPaneSerial=0;
doom_storm::Kind stormStrikeKind=doom_storm::Kind::None;
unsigned stormStrikeEvent=0;
struct WindMotion {
    std::array<float,2> previous{},current{},previousAcceleration{},acceleration{};
    bool active=false;
};
WindMotion windMotion;
float stormInterpolate(float from,float to,float fraction) {
    return from+(to-from)*fraction;
}
const sector_t *preciseWeatherSector(float x,float y) {
    return R_PointInSubsector(fixed_t(x*FRACUNIT),fixed_t(y*FRACUNIT))->sector;
}
void resetStormSites() {
    stormOpenings={};stormOpeningEvent=stormStrikeEvent=0;
    stormStrikeKind=doom_storm::Kind::None;stormBoltLayerNow=0;
}
float windSpeed=0;
int weatherTic=-1;
std::vector<float> soak,paneInputs,sillReserve;
std::vector<uint8_t> openPanes;
int paneGlassMode=-1;
bool rainy() {
    if(dynamicWeatherAllowed())return livingFront.sample().rain>0.f;
    return settings.weather==2||((settings.weather==1||settings.weather==3)&&levelMood().rain);
}
// Conservative authored gate: use the existing game-profile authority rather
// than guessing from sky color or assigning a custom PWAD the classic E3 look.
int activeSkyKind() {
    // SKY1/2/3 are logical wall-texture names, normally backed by RSKY1/2/3.
    // Map numbers alone are not sufficient: PWADs and sky-transfer effects
    // can select different textures. Never guess a profile from RGB colors.
    const int sky=skytexture;
    return sky>=0&&sky==R_CheckTextureNumForName("SKY1")?1:
        sky>=0&&sky==R_CheckTextureNumForName("SKY2")?2:
        sky>=0&&sky==R_CheckTextureNumForName("SKY3")?3:0;
}
doom_episode::Profile episodeProfile() {
    if(settings.episodeAtmosphere==0)return doom_episode::Profile::None;
    return doom_episode::selectSky(settings.episodeAtmosphere,
        settings.authored!=0,Game_HasEffect(GAME_EFFECT_AUTHORED_EPISODES)!=0,
        gamemode!=commercial,gameepisode,gamemode==commercial,activeSkyKind());
}
doom_episode::Profile episodeLightningProfile(doom_episode::Profile atmosphereProfile) {
    if(settings.episodeAtmosphere!=0)return atmosphereProfile;
    return doom_episode::selectLightningProfile(0,settings.authored!=0,
        Game_HasEffect(GAME_EFFECT_AUTHORED_EPISODES)!=0,gamemode!=commercial,
        gameepisode,gamemode==commercial,activeSkyKind());
}
uint32_t levelWeatherSeed() {
    return hash32((uint32_t)gameepisode*7919u+(uint32_t)gamemap*104729u+(uint32_t)skytexture*31u+17u);
}
bool hellfireColumn(const sector_t &sector) {
    bool solid=sector.floorpic>=0&&sector.floorpic<numflats&&
        sector.floorpic!=skyflatnum&&liquidLook(sector.floorpic)==LIQUID_LOOK_NONE;
#ifdef DOOM_BOOM_SECTORS
    solid=solid&&sector.heightsec<0;
#endif
    return hellfire::openColumn(sector.ceilingpic==skyflatnum,solid,
        units(sector.ceilingheight)-units(sector.floorheight));
}
bool hellfireSiteValid(const hellfire::Site &site) {
    const sector_t &sector=sectors[site.sector];
    if(units(sector.floorheight)!=site.floor||units(sector.ceilingheight)!=site.ceiling||
       !hellfireColumn(sector))return false;
    if(!SV_MapMode())return true;
    for(int i=0;i<9;++i) {
        const float angle=i*float(doomPi/4);
        const float radius=i?hellfire::clearance:0.f;
        const float x=site.x+radius*std::cos(angle),y=site.y+radius*std::sin(angle);
        if(SV_Edited(x,y,site.floor)||SV_Edited(x,y,site.floor-2.f))return false;
    }
    return true;
}
hellfire::Site findHellfireSite(std::uint32_t seed) {
    const mobj_t *player=players[consoleplayer].mo;
    if(!player||!subsectors||!sectors)return {};
    // An annulus around the simulation player, independent of view angle.
    for(int i=0;i<48;++i) {
        const std::uint32_t h=hellfire::hash(seed+std::uint32_t(i)*0x9e3779b9u);
        const float angle=2.f*float(doomPi)*hashUnit(i,0,h);
        const float distance=112.f+300.f*hashUnit(i,1,h);
        const float x=units(player->x)+distance*std::cos(angle);
        const float y=units(player->y)+distance*std::sin(angle);
        // Leave room for fixed-point conversion and the full descent corridor.
        if(std::abs(x)>32738.f||std::abs(y)>32738.f)continue;
        const sector_t *sector=R_PointInSubsector(fixed_t(x*FRACUNIT),fixed_t(y*FRACUNIT))->sector;
        if(!sector||!hellfireColumn(*sector))continue;
        // With every linedef outside this disk, the slanted descent and
        // impact footprint stay in one unobstructed outdoor sector.
        hellfire::LandingDisk disk{x,y};
        for(int n=0;n<sector->linecount&&disk.clear;++n) {
            const line_t &line=*sector->lines[n];
            disk.edge(units(line.v1->x),units(line.v1->y),units(line.v2->x),units(line.v2->y),
                      line.frontsector!=line.backsector);
        }
        if(!disk.inside||!disk.clear)continue;
        const hellfire::Site site{x,y,units(sector->floorheight),units(sector->ceilingheight),
            12.f*std::cos(angle),12.f*std::sin(angle),int(sector-sectors),h};
        if(hellfireSiteValid(site))return site;
    }
    return {};
}
// How hard it rains: a downpour, or less as the mood says (rainAmount), the
// gusts varying it a little.
float downpour(float t) {return (0.8f+0.2f*valueNoise(t,0,6,weatherSeed^0x5bd1e995u))*levelMood().rainAmount;}
void newLevel() {
    weatherLevelSerial=r_levelserial;weatherTic=-1;
    weatherSeed=levelWeatherSeed();
    doom_storm::reset(stormState);
    localStrike=LocalStrike{};
    treeFires={};charredTrees={};charredCount=0;
    treeHistory={};historyCount=0;strikeOrder=0;
    treeCloseThunder={};
    resetStormSites();windMotion={};
    stormFlashNow=stormBoltNow=stormBoltAzimuthNow=stormBoltSeedNow=0;
    stormCurtainNow=stormHazeNow=0;
    deimosBlizzardNow=deimosGustNow=0;
    starportDustNow=starportGustNow=0;
    citySmokeNow=bloodHellMistNow=0;
    sunWeatherFactor=1.0f;
    const doom_episode::Profile atmosphereProfile=episodeProfile();
    episodeAtmosphereNow=static_cast<int>(atmosphereProfile);
    episodeLightningProfileNow=static_cast<int>(episodeLightningProfile(atmosphereProfile));
    storm_audio::muteQueued();
    windSpeed=90+50*hashUnit(3,4,weatherSeed);
    livingFrontActive=dynamicWeatherAllowed();dynamicCloudNow=0.f;livingFront={};abyssalRainTimeline={};
    if(livingFrontActive) {
        // Cosmetic entropy only; new map entries vary between playthroughs.
        if(P_AbyssalRainRequired())livingFront=abyssalRainTimeline.at(weatherSeed^0x3d193da7u,leveltime,TICRATE);
        else livingFront.reset(weatherSeed^uint32_t(SDL_GetTicksNS())^r_levelserial,true);
        const auto front=livingFront.sample();dynamicCloudNow=front.cloud;rainNow=front.rain;
    } else rainNow=rainy()?downpour(0):0;
    wetNow=rainNow>.05f?rainfx::initialRainyMoisture:0.f;glassWetNow=rainNow;
    soak.clear();paneInputs.clear();sillReserve.clear();openPanes.clear();paneGlassMode=-1;soakPaneSerial=~0u;
    fprintf(stderr,"3D weather: %s.\n",rainy()?levelMood().rain?"authored rain":"rain everywhere":"dry");
}
// A broken pane's share of the wind blowing in through it: none when the
// rain slants away from it or past it, so only windows facing the rain let
// it in.
// Map-local eligibility. Trees already alight or burned to charcoal must
// never receive another local strike. Normal sky lightning continues if no
// untouched tree is available. These tests are deliberately type-aware.
bool treeAlreadyBurned(int sector,int type,int sprite,float x,float y) {
    for(const BurningTree &fire:treeFires)
        if(fire.born>=0&&
           doom_strike::sameTree(sector,type,sprite,x,y,
               fire.sector,fire.type,fire.sprite,fire.x,fire.y))return true;
    for(int n=0;n<charredCount;++n) {
        const CharredTree &charred=charredTrees[n];
        if(doom_strike::sameTree(sector,type,sprite,x,y,
                charred.sector,charred.type,charred.sprite,charred.x,charred.y))return true;
    }
    return false;
}
const TreeStrikeHistory *treeHistoryFor(int sector,int type,int sprite,float x,float y) {
    for(int n=0;n<historyCount;++n) {
        const TreeStrikeHistory &entry=treeHistory[n];
        if(doom_strike::sameTree(sector,type,sprite,x,y,
                entry.sector,entry.type,entry.sprite,entry.x,entry.y))return &entry;
    }
    return nullptr;
}
void rememberTreeStrike(const LocalStrike &target) {
    int index=-1;
    for(int n=0;n<historyCount;++n) {
        const TreeStrikeHistory &entry=treeHistory[n];
        if(doom_strike::sameTree(target.sector,target.type,target.sprite,target.x,target.y,
                entry.sector,entry.type,entry.sprite,entry.x,entry.y)) {index=n;break;}
    }
    if(index<0) {
        if(historyCount<doom_strike::maxStrikeHistory)index=historyCount++;
        else {
            // Bounded memory even on maps with hundreds of tree decorations.
            // Evict the least recently hit entry, not any game actor.
            index=0;
            for(int n=1;n<historyCount;++n)
                if(treeHistory[n].order<treeHistory[index].order)index=n;
        }
        treeHistory[index]=TreeStrikeHistory{};
        treeHistory[index].x=target.x;treeHistory[index].y=target.y;
        treeHistory[index].sector=target.sector;
        treeHistory[index].type=target.type;treeHistory[index].sprite=target.sprite;
    }
    TreeStrikeHistory &entry=treeHistory[index];
    entry.hits=std::min(entry.hits+1u,0xfffffffeu);
    entry.order=++strikeOrder;
}
// A rare fork can connect to a nearby, sky-exposed stock dead tree.
// Candidate selection runs only when the approved storm scheduler flashes.
bool corpseStrikeEnabled() {
    return settings.infernoCorpseStrikes&&Game_WadKind()==DOOM_WAD_DOOM&&
        !netgame&&!demoplayback&&!demorecording&&!arcade_active;
}

bool eligibleLightningCorpse(mobj_t *thing) {
    if(!P_AbyssalCanRaise(thing)||P_HazardLavaCorpse(thing)||P_CombatCharred(thing)||
       corpseReaction(thing)||corpseDecayStage(thing)>=doom_decay::putridStage||
       thing->z!=thing->floorz||ragdollDeathPending(thing))return false;
    CorpseRestLocation rest;
    const auto state=ragdollRestLocation(thing,rest);
    return state==CorpseRestState::NoRagdoll||(state==CorpseRestState::Resting&&thing->subsector&&
        rest.sector==thing->subsector->sector-sectors&&std::abs(rest.floor-units(thing->z))<=4.f&&
        std::hypot(rest.x-units(thing->x),rest.y-units(thing->y))<=12.f);
}

bool chooseCorpseStrike(std::uint32_t seed) {
    mobj_t *viewer=players[consoleplayer].mo;
    if(!viewer||viewer->health<=0||seed%5u!=0)return false;
    float nearest=doom_strike::maxTargetDistance;
    for(int s=0;s<numsectors;++s) {
        auto *sector=&sectors[s];
        if(sector->ceilingpic!=skyflatnum)continue;
        for(mobj_t *thing=sector->thinglist;thing;thing=thing->snext) {
            if(!eligibleLightningCorpse(thing))continue;
            const float x=units(thing->x),y=units(thing->y),z=units(thing->z);
            const float distance=std::hypot(x-units(viewer->x),y-units(viewer->y));
            if(distance<24.f||distance>=nearest||!P_CheckSight(viewer,thing))continue;
            nearest=distance;
            localStrike={};
            localStrike.x=x;localStrike.y=y;localStrike.ground=z;
            localStrike.crownZ=z+std::clamp(units(thing->height)*.6f,3.f,12.f);
            localStrike.skyZ=std::max(ceilZ(sector)-1.5f,localStrike.crownZ+96.f);
            localStrike.born=leveltime;localStrike.sector=s;
            localStrike.type=thing->type;localStrike.sprite=thing->sprite;
            localStrike.seed=seed;localStrike.corpse=true;
            localStrike.impactTic=leveltime+doom_strike::crownContactAge;
        }
    }
    return localStrike.corpse;
}

bool strikeCorpseContact() {
    if(localStrike.sector<0||localStrike.sector>=numsectors)return false;
    auto *sector=&sectors[localStrike.sector];
    if(sector->ceilingpic!=skyflatnum)return false;
    for(mobj_t *thing=sector->thinglist;thing;thing=thing->snext) {
        if(thing->type!=localStrike.type||thing->sprite!=localStrike.sprite||
           units(thing->x)!=localStrike.x||units(thing->y)!=localStrike.y||
           units(thing->z)!=localStrike.ground||!eligibleLightningCorpse(thing))continue;
        P_AbyssalRaiseCorpseIfClear(thing);
        return true;
    }
    return false;
}

void chooseTreeStrike(std::uint32_t eventSeed) {
    localStrike=LocalStrike{};
    if(!doom_strike::selectEvent(eventSeed)||gamestate!=GS_LEVEL||
       !players[displayplayer].mo)return;
    const mobj_t *viewer=players[displayplayer].mo;
    const float vx=units(viewer->x),vy=units(viewer->y);
    const float angle=float(double(viewer->angle)*(2.0*doomPi/4294967296.0));
    const float fx=std::cos(angle),fy=std::sin(angle);
    unsigned bestHits=~0u,bestOrder=~0u;
    float bestTie=2.f;
    for(int s=0;s<numsectors;++s) {
        const sector_t *sector=&sectors[s];
        if(sector->ceilingpic!=skyflatnum)continue;
        for(const mobj_t *thing=sector->thinglist;thing;thing=thing->snext) {
            if(!doom_strike::stockTree(thing->type,thing->sprite,
                    MT_MISC40,SPR_TRE1,MT_MISC76,SPR_TRE2))continue;
            const float x=units(thing->x),y=units(thing->y);
            const float dx=x-vx,dy=y-vy,dist=std::hypot(dx,dy);
            const float base=units(thing->z),ceil=ceilZ(sector);
            if(dist<24.f||dist>doom_strike::maxTargetDistance)continue;
            // Keep the established camera-facing and sector ownership rules.
            if(dx*fx+dy*fy<-.18f*dist)continue;
            if(!thing->subsector||thing->subsector->sector!=sector)continue;
            if(treeAlreadyBurned(s,thing->type,thing->sprite,x,y))continue;
            const TreeStrikeHistory *history=treeHistoryFor(s,thing->type,thing->sprite,x,y);
            const unsigned hits=history?history->hits:0;
            const unsigned order=history?history->order:0;
            const std::uint32_t h=doom_strike::hash(eventSeed^
                std::uint32_t(s)*0x9e3779b9u^
                std::uint32_t(thing->x)^std::uint32_t(thing->y));
            // Fair rotation: always favor a tree with fewer hits. When counts
            // match, pick the one least recently struck. Hash breaks ties.
            // This lets TRE1 be struck even beside a prominent TRE2.
            const float tie=doom_strike::unit(h)*.85f+
                .15f*dist/doom_strike::maxTargetDistance;
            if(hits>bestHits||(hits==bestHits&&(order>bestOrder||
                (order==bestOrder&&tie>=bestTie))))continue;
            int lump;
            float offset,crown;
            if(!treeCrownArtwork(*thing,lump,offset,crown)||crown<=base+1.f)continue;
            bestHits=hits;bestOrder=order;bestTie=tie;
            localStrike.x=x;localStrike.y=y;localStrike.ground=base;
            localStrike.crownZ=crown;localStrike.crownOffset=offset;
            localStrike.skyZ=std::max(ceil-1.5f,crown+96.f);
            localStrike.spriteLump=lump;
            localStrike.impactTic=leveltime+doom_strike::crownContactAge;
            localStrike.seed=h;localStrike.born=leveltime;
            localStrike.sector=s;localStrike.type=thing->type;localStrike.sprite=thing->sprite;
        }
    }
    if(localStrike.born>=0)rememberTreeStrike(localStrike);
}

// Store coordinates only, not actor pointers. A cosmetic fire lasts at most
// 24 seconds and never edits actor health, collision, sprites, or the WAD.
void tryIgniteTree() {
    if(localStrike.born<0||!doom_strike::ignite(localStrike.seed))return;
    int burning=0;
    for(const BurningTree &fire:treeFires) {
        // Includes a just-expired fire awaiting this tic's cleanup pass.
        if(fire.born<0)continue;
        ++burning;
        if(doom_strike::sameTree(localStrike.sector,localStrike.type,localStrike.sprite,
               localStrike.x,localStrike.y,fire.sector,fire.type,fire.sprite,fire.x,fire.y))return;
    }
    // Every new ignition reserves room for a permanent cosmetic charred entry.
    // Never start fires we cannot later mark as burned-out and ineligible.
    if(charredCount+burning>=doom_strike::maxCharredTrees||
       treeAlreadyBurned(localStrike.sector,localStrike.type,localStrike.sprite,
           localStrike.x,localStrike.y))return;
    for(BurningTree &fire:treeFires) {
        if(doom_strike::fireActive(fire.born,leveltime))continue;
        fire.x=localStrike.x;fire.y=localStrike.y;fire.ground=localStrike.ground;
        const bool small=localStrike.type==MT_MISC40;
        fire.height=small?std::clamp((localStrike.crownZ-localStrike.ground)*.48f,22.f,46.f):
            std::clamp((localStrike.crownZ-localStrike.ground)*.45f,36.f,76.f);
        fire.crownZ=localStrike.crownZ;
        fire.sector=localStrike.sector;fire.born=leveltime;
        fire.type=localStrike.type;fire.sprite=localStrike.sprite;
        fire.seed=doom_strike::hash(localStrike.seed^0x7589de31u);
        break;
    }
}

// A destroyed/replaced decoration stops burning. At most four sector-list
// checks per second, with no retained mobj_t pointer or actor mutation.
bool fireHasTree(const BurningTree &fire) {
    if(fire.sector<0||fire.sector>=numsectors)return false;
    const sector_t *sector=&sectors[fire.sector];
    if(sector->ceilingpic!=skyflatnum)return false;
    for(const mobj_t *thing=sector->thinglist;thing;thing=thing->snext)
        if(thing->type==fire.type&&thing->sprite==fire.sprite&&
           doom_strike::stockTree(thing->type,thing->sprite,
               MT_MISC40,SPR_TRE1,MT_MISC76,SPR_TRE2)&&
           thing->subsector&&thing->subsector->sector==sector&&
           std::abs(units(thing->x)-fire.x)<1.f&&
           std::abs(units(thing->y)-fire.y)<1.f)return true;
    return false;
}
bool validateTreeContact() {
    if(localStrike.sector<0||localStrike.sector>=numsectors)return false;
    const auto *sector=&sectors[localStrike.sector];
    if(sector->ceilingpic!=skyflatnum)return false;
    for(const auto *thing=sector->thinglist;thing;thing=thing->snext) {
        if(!doom_strike::sameTree(localStrike.sector,thing->type,thing->sprite,
            units(thing->x),units(thing->y),localStrike.sector,localStrike.type,localStrike.sprite,
            localStrike.x,localStrike.y)||treeAlreadyBurned(localStrike.sector,thing->type,thing->sprite,
                units(thing->x),units(thing->y)))continue;
        int lump;float offset,z;
        if(!treeCrownArtwork(*thing,lump,offset,z)||lump!=localStrike.spriteLump)continue;
        localStrike.crownZ=z;localStrike.crownOffset=offset;
        localStrike.ground=units(thing->z);
        return z>localStrike.ground+1.f;
    }
    return false;
}

// This map-local registry is bounded, and never stores mobj_t pointers.
// A tree becomes charcoal only once an actual 24-second fire has ended.
void finishTreeFire(const BurningTree &fire) {
    if(!fireHasTree(fire))return;
    for(int n=0;n<charredCount;++n) {
        const CharredTree &c=charredTrees[n];
        if(c.sector==fire.sector&&c.type==fire.type&&c.sprite==fire.sprite&&
           std::abs(c.x-fire.x)<1.f&&std::abs(c.y-fire.y)<1.f)return;
    }
    if(charredCount>=doom_strike::maxCharredTrees)return;
    CharredTree &c=charredTrees[charredCount++];
    c.x=fire.x;c.y=fire.y;c.sector=fire.sector;
    c.type=fire.type;c.sprite=fire.sprite;
}
}

bool infernoTreeFireVisual(const mobj_t *thing,doom_pixel_fx::FireVisual &visual) {
    if(!thing||!thing->subsector||weatherLevelSerial!=r_levelserial||
       !settings.stormMode||!settings.infernoTreeStrikes||!settings.episodeLightning||!settings.stormBolts)return false;
    const int sector=int(thing->subsector->sector-sectors);
    for(const BurningTree &fire:treeFires) {
        if(!doom_strike::fireActive(fire.born,leveltime)||
           !doom_strike::sameTree(sector,thing->type,thing->sprite,units(thing->x),units(thing->y),
                fire.sector,fire.type,fire.sprite,fire.x,fire.y))continue;
        visual=doom_pixel_fx::fireVisual(leveltime-fire.born,TICRATE);
        visual.frame=(visual.frame+fire.seed)%4u;
        return true;
    }
    return false;
}

// Read-only from geometry's sprite-rendering path. The active tree is verified
// against its sector and sprite, so merely sharing an old coordinate is not enough.
bool infernoTreeCharred(const mobj_t *thing) {
    if(!thing||charredCount<=0||!settings.infernoTreeStrikes||
       (episodeLightningProfileNow!=int(doom_episode::Profile::Inferno)&&
        episodeLightningProfileNow!=int(doom_episode::Profile::BloodHell))||
       !doom_strike::stockTree(thing->type,thing->sprite,
           MT_MISC40,SPR_TRE1,MT_MISC76,SPR_TRE2)||
       !thing->subsector||!thing->subsector->sector)return false;
    const int sector=int(thing->subsector->sector-sectors);
    const float x=units(thing->x),y=units(thing->y);
    for(int n=0;n<charredCount;++n) {
        const CharredTree &c=charredTrees[n];
        if(c.sector==sector&&c.type==thing->type&&c.sprite==thing->sprite&&
           std::abs(c.x-x)<1.f&&std::abs(c.y-y)<1.f)return true;
    }
    return false;
}

static float paneWeatherValue(const std::vector<float> &values,int pane) {
    return settings.weather&&levelSerial==r_levelserial&&weatherLevelSerial==r_levelserial&&
        soakPaneSerial==windowPaneSerial()&&pane>=0&&size_t(pane)<values.size()?values[pane]:0.f;
}
float paneSoak(int pane) {return paneWeatherValue(soak,pane);}
bool paneAtmosphereOpen(int pane) {
    return settings.weatherPenetration&&levelSerial==r_levelserial&&soakPaneSerial==windowPaneSerial()&&
        paneGlassMode==settings.windowGlass&&pane>=0&&size_t(pane)<openPanes.size()&&openPanes[pane];
}
float paneRainInput(int pane) {
    return rainNow>.02f&&paneAtmosphereOpen(pane)?paneWeatherValue(paneInputs,pane):0.f;
}
float paneDripReserve(int pane) {return paneWeatherValue(sillReserve,pane);}

// Where the rain blows (unit): the episode mood's rain angle, or else the
// level's own, picked by its hash. Never the sun's: the two are apart.
void rainHeading(float &x,float &y) {
    float authored=levelMood().rainAngle;
    float angle=authored>=0?authored*(float)doomPi/180:hashUnit(1,2,levelWeatherSeed())*2*(float)doomPi;
    x=std::cos(angle);y=std::sin(angle);
}

namespace {
// The ground's wetness susceptibility per map cell under the sky (1 + wetness * 254; 0:
// not open to the sky), for the level and rain heading it was baked for.
std::vector<uint8_t> wetCells;
unsigned wetLevelSerial=~0u;
float wetHeading[2]={0,0};
}
float outdoorWetFactor(int sector,float x,float y) {
    if(levelSerial!=r_levelserial||sector<0||sector>=numsectors||
       sectors[sector].ceilingpic!=skyflatnum)return 0;
    if(wetLevelSerial!=r_levelserial||mapCell<=0||mapWidth<=0||mapHeight<=0)return 1;
    const float cx=(x-mapOrigin[0])/mapCell,cy=(y-mapOrigin[1])/mapCell;
    if(cx<0||cx>=mapWidth||cy<0||cy>=mapHeight)return 1;
    const size_t cell=size_t(cy)*mapWidth+size_t(cx);
    if(cell>=wetCells.size()||cell>=seamCells.size()||seamCells[cell].own!=sector||!wetCells[cell])return 1;
    return (wetCells[cell]-1)/254.f;
}

float outdoorRainExposureAt(int sector,float x,float y) {
    if(!settings.weather||weatherLevelSerial!=r_levelserial||rainNow<=rainfx::rainThreshold)return 0;
    return rainfx::unit(rainNow*outdoorWetFactor(sector,x,y));
}

// Bakes the wetness of the ground under the sky into the floor light's
// spare alpha (bake_atlas.cpp's floorLight layer; wear.glsl reads it). The
// rain comes in slanted on the wind, falling about four and a half units for
// one across: the foot of a wall facing it runs soaked, the lee of a wall,
// roof or ledge stays nearly dry; elsewhere the ground lies in patches damp,
// wet and soaked with puddles between. Steps of wetness, not a gradient, and
// the same all map long: the rain has been falling a while.
void bakeWetness() {
    if(flatLightCells.size()<(size_t)mapWidth*mapHeight*4||seamCells.size()<(size_t)mapWidth*mapHeight)return;
    float hx,hy;rainHeading(hx,hy);
    if(wetLevelSerial!=r_levelserial||wetCells.size()!=seamCells.size()||hx!=wetHeading[0]||hy!=wetHeading[1]) {
        wetLevelSerial=r_levelserial;wetHeading[0]=hx;wetHeading[1]=hy;
        wetCells.assign(seamCells.size(),0);
        uint32_t seed=levelWeatherSeed()^0x27d4eb2fu;
        constexpr float fall=4.5f,shelter=96;
        auto sectorIn=[&](float x,float y)->int {
            int cx=(int)std::floor((x-mapOrigin[0])/mapCell),cy=(int)std::floor((y-mapOrigin[1])/mapCell);
            if(cx<0||cy<0||cx>=mapWidth||cy>=mapHeight)return -1;
            int own=seamCells[(size_t)cy*mapWidth+cx].own;
            return own==noSector?-1:own;
        };
        // Whether rain at height z over (x, y) is stopped there: by the
        // void, a room (its roof runs up to the sky), or higher ground.
        auto stops=[&](float x,float y,float z) {
            int s=sectorIn(x,y);
            return s<0||sectors[s].ceilingpic!=skyflatnum||units(sectors[s].floorheight)>z;
        };
        for(int cy=0;cy<mapHeight;++cy)for(int cx=0;cx<mapWidth;++cx) {
            size_t i=(size_t)cy*mapWidth+cx;
            int own=seamCells[i].own;
            if(own==noSector||sectors[own].ceilingpic!=skyflatnum)continue;
            if((size_t)own<sectorMist.size()&&sectorMist[own].liquid) {wetCells[i]=1;continue;}
            float x=mapOrigin[0]+(cx+0.5f)*mapCell,y=mapOrigin[1]+(cy+0.5f)*mapCell,z=units(sectors[own].floorheight);
            bool lee=false,windward=false;
            for(float d=mapCell;d<=shelter&&!lee;d+=mapCell)lee=stops(x-hx*d,y-hy*d,z+fall*d);
            for(float d=mapCell;d<=std::max(mapCell,8.0f)&&!windward;d+=mapCell)windward=stops(x+hx*d,y+hy*d,z+24);
            float n=valueNoise(x,y,72,seed),wet=n<0.4f?0.35f:n<0.68f?0.6f:0.85f;
            if(valueNoise(x,y,40,seed^0x165667b1u)>0.7f)wet=1;
            if(windward)wet=std::max(wet,0.9f);
            if(lee)wet=0.12f;
            wetCells[i]=(uint8_t)(1+std::lround(wet*254));
        }
    }
    for(size_t i=0;i<wetCells.size();++i)flatCell(floorLight,i)[3]=wetCells[i];
}

void resetHellfire() {fallingHellfire={};}
void tickHellfire() {
    hellfire::advance(fallingHellfire,leveltime,TICRATE,r_levelserial,
        levelWeatherSeed()^0xda1f1e2du,hellfire::enabled(episodeProfile(),settings.accelerated),
        findHellfireSite,hellfireSiteValid);
}

// Each tic: the rain, the wind's gusts, whether the ground is wet (it is
// while it rains), how wet the glass gets (soaking in about 6 seconds,
// drying over one minute), and how much rain each broken window has let in:
// quick, the floor under it soaked in about 8 seconds with the wind blowing
// straight in, the wet spreading out from the sill as it does; four minutes
// to dry. Only a window facing the rain lets it in. One already broken when
// the level starts has been letting it in all along.
int abyssalRainPercent() {
    return doom_abyssal::waterRainPercent(weatherLevelSerial==r_levelserial&&weatherTic==leveltime&&atmosphericSessionAllowed(),
        settings.accelerated!=0,settings.weather!=0,episodeAtmosphereNow==int(doom_episode::Profile::BloodHell),rainNow);
}
void watchWeather() {
    if(gamestate!=GS_LEVEL||levelSerial!=r_levelserial) return;
    if(weatherLevelSerial!=r_levelserial) newLevel();
    if(leveltime==weatherTic) return;
    const bool consecutive=leveltime==weatherTic+1;
    if(leveltime<weatherTic) {
        localStrike={};treeFires={};treeCloseThunder={};
        resetStormSites();windMotion={};
        storm_audio::muteQueued();
    }
    weatherTic=leveltime;
    float t=leveltime/(float)TICRATE,gust=valueNoise(t,0,4,weatherSeed^0x68e31da4u);
    const bool dynamic=dynamicWeatherAllowed();
    if(dynamic!=livingFrontActive) {
        livingFrontActive=dynamic;livingFront={};
        if(dynamic)livingFront.reset(weatherSeed^uint32_t(SDL_GetTicksNS())^r_levelserial,false);
    }
    if(dynamic&&P_AbyssalRainRequired())livingFront=abyssalRainTimeline.at(weatherSeed^0x3d193da7u,leveltime,TICRATE);
    else if(dynamic)livingFront.tick(1./TICRATE);
    const auto front=dynamic?livingFront.sample():doom_cycle::Weather{};
    dynamicCloudNow=front.cloud;
    const bool rainEnabled=rainy();
    const doom_episode::Profile atmosphereProfile=episodeProfile();
    episodeAtmosphereNow=static_cast<int>(atmosphereProfile);
    episodeLightningProfileNow=static_cast<int>(episodeLightningProfile(atmosphereProfile));
    // Independent slow storm front; regular rain is unchanged when the
    // advanced atmosphere setting is disabled (or storms are Off).
    const doom_storm::Atmosphere atmosphere=doom_storm::atmosphere(
        leveltime,TICRATE,settings.stormMode,rainEnabled&&settings.accelerated,
        settings.stormAtmosphere!=0,weatherSeed^0x43b817a9u,
        std::clamp(settings.stormWindMode,0,2));
    const float baseRain=dynamic?front.rain*(.85f+.15f*gust):(rainEnabled?downpour(t):0.f);
    // A/B behavior is unchanged when atmospheric progression is disabled.
    rainNow=atmosphere.curtain>0.f?
        std::clamp(baseRain*atmosphere.rainScale,0.f,1.f):baseRain;
    stormCurtainNow=dynamic?atmosphere.curtain*front.rain:atmosphere.curtain;
    stormHazeNow=dynamic?std::max(atmosphere.haze*front.rain,.16f*front.cloud):atmosphere.haze;
    // Deimos is a dry, abrasive blizzard even with Rain=Never or Storm=Off.
    // Its extra gusts only change wind speed; heading stays map-authored.
    const bool deimos=episodeAtmosphereNow==int(doom_episode::Profile::Deimos);
    const doom_episode::Blizzard blizzard=doom_episode::deimosBlizzard(
        deimos?leveltime:-1,TICRATE,weatherSeed^0x2dcf1357u);
    deimosBlizzardNow=blizzard.intensity;
    deimosGustNow=blizzard.gust;
    const bool starport=episodeAtmosphereNow==int(doom_episode::Profile::Starport);
    const doom_episode::Sandstorm sand=doom_episode::starportStorm(
        starport?leveltime:-1,TICRATE,weatherSeed^0x53b7a41du);
    starportDustNow=rainNow>rainfx::rainThreshold?0.f:sand.intensity*(dynamic?1.f-.75f*wetNow:1.f);
    starportGustNow=sand.gust;
    const doom_episode::CityAir cityAir=doom_episode::burningCity(
        episodeAtmosphereNow==int(doom_episode::Profile::BurningCity)?leveltime:-1,
        TICRATE,weatherSeed^0x83e70d91u);
    const doom_episode::BloodWeather bloodAir=doom_episode::bloodHellWeather(
        episodeAtmosphereNow==int(doom_episode::Profile::BloodHell)?leveltime:-1,
        TICRATE,weatherSeed^0x426eb7d3u);
    citySmokeNow=rainNow>rainfx::rainThreshold?0.f:cityAir.intensity;
    bloodHellMistNow=bloodAir.intensity;

    // Weather dims only the direct global sun. Keep the strongest active
    // obscuring medium instead of adding correlated rain/curtain values:
    // the storm curtain is derived from the same front as rainNow.
    // The existing diffuse sky/sector baseline remains available, and the
    // factor is smoothed on the game-tic clock to avoid visible pumping.
    float sunObscuration=dynamic?.54f*front.cloud:0.f;
    sunObscuration=std::max(sunObscuration,0.48f*std::clamp(rainNow,0.0f,1.0f));
    sunObscuration=std::max(sunObscuration,0.54f*std::clamp(stormCurtainNow,0.0f,1.0f));
    sunObscuration=std::max(sunObscuration,0.38f*std::clamp(deimosBlizzardNow,0.0f,1.0f));
    sunObscuration=std::max(sunObscuration,0.30f*std::clamp(starportDustNow,0.0f,1.0f));
    sunObscuration=std::max(sunObscuration,0.26f*std::clamp(citySmokeNow,0.0f,1.0f));
    sunObscuration=std::max(sunObscuration,0.20f*std::clamp(bloodHellMistNow,0.0f,1.0f));
    // Inferno has dry volcanic haze even without rain; it attenuates the
    // active celestial source but never the separate lightning flash.
    if(episodeAtmosphereNow==int(doom_episode::Profile::Inferno))
        sunObscuration=std::max(sunObscuration,0.18f);
    const float sunWeatherTarget=std::clamp(1.0f-sunObscuration,0.35f,1.0f);
    const float weatherStep=1.0f-std::exp(-1.0f/(float(TICRATE)*2.0f));
    sunWeatherFactor+= (sunWeatherTarget-sunWeatherFactor)*weatherStep;

    // All other episodes retain the original rain/wind calculation.
    float wx,wy;rainHeading(wx,wy);
    const float frontWind=dynamic?doom_cycle::mix(1.f,atmosphere.windScale,front.wind):atmosphere.windScale;
    float speed=windSpeed*(0.6f+0.8f*gust)*frontWind*
                      (deimos?blizzard.windScale:starport?sand.windScale:
                       episodeAtmosphereNow==int(doom_episode::Profile::BurningCity)?cityAir.windScale:
                       episodeAtmosphereNow==int(doom_episode::Profile::BloodHell)?bloodAir.windScale:1.f);
    if(dynamic) speed*=1.f+1.25f*front.wind;
    const bool liveWind=dynamic||(atmosphere.curtain>0.f&&settings.stormWindMode>0);
    float visualX=wx,visualY=wy;
    if(liveWind) {
        const float heading=atmosphere.headingOffset*(dynamic?front.wind:1.f);
        const float cs=std::cos(heading),sn=std::sin(heading);
        visualX=wx*cs-wy*sn;visualY=wx*sn+wy*cs;
        speed=std::min(speed,420.f);
    }
    const std::array<float,2> target={visualX*speed,visualY*speed};
    if(liveWind&&windMotion.active&&consecutive) {
        windMotion.previous=windMotion.current;
        windMotion.previousAcceleration=windMotion.acceleration;
        for(int axis=0;axis<2;++axis) {
            const float step=std::clamp(target[axis]-windMotion.current[axis],
                -120.f/TICRATE,120.f/TICRATE);
            windMotion.current[axis]+=step;
            windMotion.acceleration[axis]=step*TICRATE;
        }
    } else {
        windMotion={};
        windMotion.current=windMotion.previous=target;
    }
    windMotion.active=liveWind;
    rainWind[0]=windMotion.current[0];rainWind[1]=windMotion.current[1];
    // The heading turned (the authored layer switched on or off): the ground's wetness anew.
    if(flatLightTexture&&wetLevelSerial==r_levelserial&&(wx!=wetHeading[0]||wy!=wetHeading[1])) {
        bakeWetness();
        gpuUpdateTexture(flatLightTexture,GpuFormat::RGBA8,{{0,floorLight*mapHeight,mapWidth,mapHeight}},flatLightCells.data(),mapWidth*4);
    }
    constexpr float tic=1.0f/TICRATE;
    wetNow=rainfx::approach(wetNow,rainNow,tic,rainfx::soakSeconds,rainfx::drySeconds);
    glassWetNow=rainNow>glassWetNow?glassWetNow+(rainNow-glassWetNow)*tic/6:std::max(rainNow,glassWetNow-tic/60);
    if(soakPaneSerial!=windowPaneSerial()||soak.size()!=size_t(windowPaneCount())) {
        soakPaneSerial=windowPaneSerial();
        soak.assign(windowPaneCount(),0);
        paneInputs.assign(soak.size(),0);
        sillReserve.assign(soak.size(),0);
        openPanes.assign(soak.size(),0);
    }
    paneGlassMode=settings.windowGlass;
    for(size_t i=0;i<soak.size();++i) {
        PaneView p;
        openPanes[i]=settings.weatherPenetration&&windowPane(int(i),p)&&weatherPaneOpen(p);
        float supply=0;
        if(openPanes[i]&&settings.weather&&rainNow>.02f) {
            const float wind=rainfx::alignment(rainWind[0],rainWind[1],p.inX,p.inY);
            if(wind>.05f)supply=rainNow*rainfx::unit(wind*1.5f);
        }
        paneInputs[i]=supply;
        soak[i]=rainfx::approach(soak[i],supply,tic,rainfx::windowSoak,rainfx::windowDry);
        sillReserve[i]=rainfx::approach(sillReserve[i],supply,tic,rainfx::sillSoak,rainfx::sillDrain);
    }
    I_AmbienceRain(settings.accelerated?rainNow:0);
    // Thunder lives on the game-tic clock, not camera distance or wall time.
    // This does not consume Doom gameplay RNG or alter rain simulation.
    // Themed electrical storms may run on recognized dry Inferno, Deimos and
    // Blood Hell maps without enabling water rain, wet floors or window droplets.
    // Their map identity is independent of the atmospheric effects selector;
    // sound scheduling still uses the original Storm A/B scheduler and samples.
    const bool themedDryStorm=(episodeLightningProfileNow==int(doom_episode::Profile::Inferno)||
        episodeLightningProfileNow==int(doom_episode::Profile::Deimos)||
        episodeLightningProfileNow==int(doom_episode::Profile::BloodHell))&&settings.episodeLightning!=0;
    const bool active=settings.accelerated&&(
        (rainNow>.01f&&settings.weather!=0&&(!dynamic||(front.severity>.60f&&front.rain>.28f)))||themedDryStorm);
    doom_storm::Frame storm=doom_storm::advance(stormState,leveltime,TICRATE,
        settings.stormMode,active,settings.stormStrongFlashes!=0,
        weatherSeed^0x6a2b9b51u,settings.stormBolts!=0);
    stormFlashNow=storm.flash;
    stormBoltNow=storm.bolt;
    stormBoltAzimuthNow=storm.azimuth;
    stormBoltSeedNow=storm.boltSeed;
    const bool newStorm=storm.strikeEvent!=stormStrikeEvent||stormState.flashTic==leveltime;
    if(newStorm||!active||!settings.stormMode||!settings.stormEnvironmentalLight) {
        stormOpenings={};stormOpeningEvent=0;
    }
    stormStrikeKind=storm.strikeKind;stormStrikeEvent=storm.strikeEvent;
    stormBoltLayerNow=int(doom_storm::boltLayer(storm.strikeKind));
    if(storm.strikeEvent==0){localStrike={};treeCloseThunder={};}
    const bool localMode=(episodeLightningProfileNow==int(doom_episode::Profile::Inferno)||
        episodeLightningProfileNow==int(doom_episode::Profile::BloodHell))&&
        settings.episodeLightning&&settings.stormBolts&&
        settings.stormMode>0&&settings.accelerated;
    const bool treeMode=active&&localMode&&settings.infernoTreeStrikes;
    const bool corpseMode=active&&localMode&&corpseStrikeEnabled();
    if(!treeMode)treeFires={};
    if(!treeMode&&!corpseMode) {
        localStrike={};treeCloseThunder={};
    } else {
        if(localStrike.corpse?!corpseMode:!treeMode)localStrike={};
        if(storm.flash>0.f&&stormState.flashTic==leveltime) {
            const auto seed=doom_strike::hash(weatherSeed^std::uint32_t(storm.strikeEvent)*0x4b7d1365u);
            localStrike={};
            if(!(corpseMode&&chooseCorpseStrike(doom_strike::hash(seed^0x4d5fce5bu)))&&treeMode)
                chooseTreeStrike(seed);
        }
        if(localStrike.born>=0&&!localStrike.impactProcessed&&leveltime>=localStrike.impactTic) {
            if(!(localStrike.corpse?strikeCorpseContact():validateTreeContact()))localStrike={};
            else {
                localStrike.impactProcessed=true;
                if(!localStrike.corpse)tryIgniteTree();
                doom_strike::scheduleClose(treeCloseThunder,leveltime,TICRATE);
                // A skipped render interval can deliver the ordinary event
                // in this call. Otherwise replace only its queued recording.
                treeCloseThunder.replaceOriginal=stormState.thunderTic>=0||
                    storm.thunder!=doom_storm::Kind::None;
            }
        }
        for(BurningTree &fire:treeFires) {
            if(fire.born<0)continue;
            if(!doom_strike::fireActive(fire.born,leveltime)) {
                finishTreeFire(fire);
                fire=BurningTree{};
            } else if(leveltime%TICRATE==0&&!fireHasTree(fire))fire=BurningTree{};
        }
    }
    if(!active||settings.stormMode<=0)storm_audio::muteQueued();
    else {
        // Never double-play close and ordinary thunder for one local impact.
        if(storm.thunder!=doom_storm::Kind::None&&
           doom_strike::useOrdinaryThunder(treeCloseThunder))
            storm_audio::play(storm.thunder,settings.stormVolume/100.f,snd_SfxVolume);
        if(doom_strike::closeReady(treeCloseThunder,leveltime)) {
            // The 14-second distant sample may still be playing from a prior
            // event. Clear it so the local impact always gets audio priority.
            storm_audio::muteQueued();
            storm_audio::play(doom_storm::Kind::Close,
                settings.stormVolume/100.f,snd_SfxVolume);
        }
    }
}

namespace {
std::array<float,3> stormColor() {
    if(!settings.episodeLightning)return {.72f,.85f,1.f};
    switch(static_cast<doom_episode::Profile>(episodeLightningProfileNow)) {
    case doom_episode::Profile::Inferno:return {1.f,.40f,.15f};
    case doom_episode::Profile::BloodHell:return {1.f,.16f,.28f};
    case doom_episode::Profile::Deimos:return {.52f,.85f,1.f};
    default:return {.72f,.85f,1.f};
    }
}

bool stormOpeningHeight(const StormLightSite &site,float &bottom,float &top) {
    const auto &outer=sectors[site.outer],&inner=sectors[site.inner],&frame=sectors[site.frame];
#ifdef DOOM_BOOM_SECTORS
    if(outer.heightsec>=0||inner.heightsec>=0||frame.heightsec>=0)return false;
#endif
    if(outer.ceilingpic!=skyflatnum||inner.ceilingpic==skyflatnum||
       !weatherLineClear(site.line,site.pane>=0))return false;
    bottom=std::max({units(outer.floorheight),units(inner.floorheight),units(frame.floorheight)});
    top=std::min({units(outer.ceilingheight),units(inner.ceilingheight),units(frame.ceilingheight)});
    return top-bottom>=4.f;
}

void chooseStormOpenings(const Uniforms &camera) {
    stormOpenings={};
    const float strikeX=std::cos(stormBoltAzimuthNow),strikeY=std::sin(stormBoltAzimuthNow);
    auto consider=[&](StormLightSite site,float ax,float ay,float bx,float by) {
        const float mx=(ax+bx)*.5f,my=(ay+by)*.5f;
        const float distance=std::hypot(camera.eye[0]-mx,camera.eye[1]-my);
        if(distance>640.f)return;
        float bottom,top;
        if(!stormOpeningHeight(site,bottom,top))return;
        PaneView pane;
        if(site.pane>=0) {
            if(!windowPane(site.pane,pane)||!weatherPaneOpen(pane,true))return;
            bottom=std::max(bottom,pane.bottom);top=std::min(top,pane.top);
            if(top-bottom<4.f)return;
        }
        const auto &line=lines[site.line];
        const float lx=(units(line.v1->x)+units(line.v2->x))*.5f;
        const float ly=(units(line.v1->y)+units(line.v2->y))*.5f;
        // Preserve the pane midpoint along the line, but place the source
        // outside the outer line even if the glass sits inside the frame.
        const float depth=(mx-lx)*site.inX+(my-ly)*site.inY;
        site.x=mx-(depth+3.f)*site.inX;site.y=my-(depth+3.f)*site.inY;
        if(preciseWeatherSector(site.x,site.y)!=&sectors[site.outer])return;
        site.z=(bottom+top)*.5f;
        site.radius=std::clamp(155.f+std::hypot(bx-ax,by-ay)*.55f+(top-bottom)*.25f,160.f,280.f);
        const float alignment=.30f+.70f*std::max(0.f,-site.inX*strikeX-site.inY*strikeY);
        site.score=alignment/(distance+96.f);
        for(const auto &entry:stormOpenings)if(entry.line==site.line)return;
        for(auto &entry:stormOpenings)
            if(site.score>entry.score)std::swap(site,entry);
    };
    for(int p=0;p<windowPaneCount();++p) {
        PaneView pane;
        if(!windowPane(p,pane)||!pane.sky||pane.inner<0||pane.inner>=numsectors)continue;
        StormLightSite site;
        site.line=pane.line;site.outer=pane.outer;site.inner=pane.inner;site.frame=pane.frame;site.pane=p;
        site.inX=pane.inX;site.inY=pane.inY;
        consider(site,pane.ax,pane.ay,pane.bx,pane.by);
    }
    for(int i:linesAround(camera.eye[0],camera.eye[1],640.f)) {
        if(!weatherLineClear(i,false)||windowPaneForLine(i)>=0)continue;
        const auto &line=lines[i];
        const bool frontSky=line.frontsector->ceilingpic==skyflatnum;
        if(frontSky==(line.backsector->ceilingpic==skyflatnum))continue;
        const float ax=units(line.v1->x),ay=units(line.v1->y);
        const float bx=units(line.v2->x),by=units(line.v2->y),length=std::hypot(bx-ax,by-ay);
        if(length<4.f)continue;
        StormLightSite site;
        site.line=i;site.outer=int((frontSky?line.frontsector:line.backsector)-sectors);
        site.inner=site.frame=int((frontSky?line.backsector:line.frontsector)-sectors);
        const float sign=frontSky?-1.f:1.f;
        site.inX=sign*(by-ay)/length;site.inY=-sign*(bx-ax)/length;
        consider(site,ax,ay,bx,by);
    }
    stormPaneSerial=windowPaneSerial();
    stormOpeningEvent=stormStrikeEvent;
}
} // namespace

void collectStormLights(const Uniforms &camera) {
    if(!settings.stormEnvironmentalLight||!settings.stormMode||camera.effects[2]!=0||
       weatherLevelSerial!=r_levelserial||flashes.count>=maxLights)return;
    const auto color=stormColor();
    const auto oldKind=lightKind;
    lightKind=I_RENDER3D_LIGHT_DECORATION;
    if(localStrike.impactProcessed&&(localStrike.corpse?corpseStrikeEnabled():settings.infernoTreeStrikes)&&
       settings.episodeLightning&&settings.stormBolts) {
        const auto visual=doom_strike::strikeVisual(leveltime-localStrike.born);
        const float strength=std::min(visual.impact*.70f,settings.stormStrongFlashes?.70f:.19f);
        if(strength>0.f&&localStrike.crownZ<ceilZ(&sectors[localStrike.sector]))
            appendLight(localStrike.x,localStrike.y,localStrike.crownZ,180.f,strength,color,nullptr,.75f);
    }
    if(camera.weather[3]>0.f&&stormStrikeEvent&&stormStrikeKind==doom_storm::Kind::Close) {
        if(stormOpeningEvent!=stormStrikeEvent)chooseStormOpenings(camera);
        const float strikeX=std::cos(stormBoltAzimuthNow),strikeY=std::sin(stormBoltAzimuthNow);
        for(const auto &site:stormOpenings) {
            if(site.line<0||flashes.count>=maxLights)break;
            float bottom,top;
            if(!stormOpeningHeight(site,bottom,top)||site.z<=bottom||site.z>=top)continue;
            float transmission=1.f;
            if(site.pane>=0) {
                PaneView pane;
                if(stormPaneSerial!=windowPaneSerial()||!windowPane(site.pane,pane)||
                   pane.line!=site.line||site.z<=pane.bottom||site.z>=pane.top||
                   !weatherPaneOpen(pane,true))continue;
                if(settings.windowGlass&&!pane.broken)transmission=.58f;
            }
            const float alignment=.30f+.70f*std::max(0.f,-site.inX*strikeX-site.inY*strikeY);
            appendLight(site.x,site.y,site.z,site.radius,
                stormFlashNow*transmission*alignment*.65f,color,nullptr,.75f);
        }
    }
    lightKind=oldKind;
}

namespace {
// Rain is pale grey-blue catching the sky's tint, unlit; the flashlight
// beam lights it from this too.
std::array<float,3> rainAlbedo() {return {0.5f+0.12f*skyTint[0],0.5f+0.12f*skyTint[1],0.53f+0.12f*skyTint[2]};}
// What a streak of rain at (x, y, z) looks like: in its sector's light, a
// little brighter than the walls behind it so it reads against them, and
// the baked lamp light of the floor under it, which it catches more the
// nearer the ground: a glowing pool or a lamp's pool of light below takes
// the rain falling into it over to its own color, by its share of the
// light there, and brightens it a little in that color. One lookup a drop.
// Selected once per weather frame. Indices refer to the current CPU light
// records (before GPU blocker packing). No pointers survive the frame.
std::array<unsigned,12> rainLightIndices{};
int rainLightCount=0;
void selectRainLights(const Uniforms &camera) {
    rainLightCount=0;
    if(!settings.atmosphericLight||!settings.illuminatedRain||!settings.weather||
       (rainNow<=.01f&&wetNow<=.01f&&glassWetNow<=.01f))return;
    std::array<std::pair<float,unsigned>,maxLights> ranked{};
    int count=0;
    for(unsigned i=0;i<flashes.count;++i) {
        const auto &f=flashes.lights[i];
        if(f.strength<=0.f||f.position[3]<=0.f||f.direction[3]>0.f)continue;
        if(lightKinds[i]!=I_RENDER3D_LIGHT_SURFACE&&lightKinds[i]!=I_RENDER3D_LIGHT_FOG&&
           lightKinds[i]!=I_RENDER3D_LIGHT_DECORATION&&lightKinds[i]!=I_RENDER3D_LIGHT_DOOR)continue;
        if(profile.enabled&&(profile.skip&(1u<<lightKinds[i])))continue;
        const float distance=std::hypot(f.position[0]-camera.eye[0],f.position[1]-camera.eye[1]);
        if(distance>f.position[3]+704.f)continue;
        ranked[count++]={f.strength/(1.f+distance/128.f),i};
    }
    std::sort(ranked.begin(),ranked.begin()+count,[](auto a,auto b){return a.first==b.first?a.second<b.second:a.first>b.first;});
    rainLightCount=std::min(count,doom_atmospheric_light::candidates(settings.atmosphericLightQuality));
    for(int n=0;n<rainLightCount;++n)rainLightIndices[n]=ranked[n].second;
}
// Reuse the existing celestial exposure map. Floor-cell visibility is a
// conservative low-cost approximation for water streaks; the short blood
// atmosphere can use the height-aware cached query without a new ray budget.
static float eclipseRainAmount(const sector_t &sector,float x,float y,float z,bool heightAware=false) {
    if(!settings.atmosphericLight||!settings.illuminatedRain||!settings.sun||settings.eclipsePresentation<=0||
       !isEclipse(activeCelestial)||sector.ceilingpic!=skyflatnum||sunLevel<=0.f)return 0.f;
    const float visible=heightAware?sunVisibilityAt(x,y,z,&sector):sunVisibilityAt(x,y);
    if(visible<=0.f)return 0.f;
    return std::clamp(sunLevel*liveCelestialTransmission()*visible*sunCloudTransmissionAt(x,y,z),0.f,1.f);
}
static void addEclipseRain(std::array<float,3> &color,const std::array<float,3> &albedo,float amount) {
    if(amount<=0.f)return;
    const auto tint=liveCelestialTint();
    for(int c=0;c<3;++c)color[c]=std::min(1.f,color[c]+albedo[c]*tint[c]*amount*.55f);
}
std::array<float,3> rainColor(const sector_t &sector,float x,float y,float z) {
    float light=lighting(&sector),glow[3]={0,0,0};
    if(bakedLightsActive&&!flatLightCells.empty()) {
        int cx=std::clamp((int)std::floor((x-mapOrigin[0])/mapCell),0,mapWidth-1);
        int cy=std::clamp((int)std::floor((y-mapOrigin[1])/mapCell),0,mapHeight-1);
        const uint8_t *baked=flatCell(floorLight,(size_t)cy*mapWidth+cx);
        float near=1-0.85f*std::clamp((z-floorZ(&sector))/128,0.0f,1.0f);
        for(int c=0;c<3;++c)glow[c]=baked[c]/255.0f*2*near;
    }
    auto albedo=rainAlbedo();
    float peak=std::max({glow[0],glow[1],glow[2]}),share=peak>0.01f?std::min(1.0f,peak/(peak+light*0.5f)):0;
    std::array<float,3> color;
    for(int c=0;c<3;++c) {
        float tint=peak>0.01f?glow[c]/peak:1;
        color[c]=std::min(1.0f,albedo[c]*light*1.15f*(1+(tint-1)*share)+glow[c]*0.15f+0.04f);
    }
    if(rainLightCount>0) {
        // Cheap open-light rejection/ranking first; at most two expensive
        // portal/blocker evaluations per streak or impact, not per pixel.
        std::array<std::pair<float,unsigned>,2> best{};
        for(int n=0;n<rainLightCount;++n) {
            const unsigned i=rainLightIndices[n];
            const float score=doom_atmospheric_light::openAmount(flashes.lights[i],x,y,z);
            if(score<=.001f)continue;
            if(score>best[0].first){best[1]=best[0];best[0]={score,i};}
            else if(score>best[1].first)best[1]={score,i};
        }
        std::array<float,3> direct{};
        for(int n=0;n<doom_atmospheric_light::rainSamples(settings.atmosphericLightQuality);++n) {
            if(best[n].first<=0.f)continue;
            const auto &f=flashes.lights[best[n].second];
            const float amount=flashAt(x,y,z,f);
            for(int c=0;c<3;++c)direct[c]+=f.color[c]*amount;
        }
        color=doom_atmospheric_light::coupleRain(color,direct);
    }
    addEclipseRain(color,albedo,eclipseRainAmount(sector,x,y,z));
    return color;
}
const sector_t *sectorAt(float x,float y) {
    int cx=(int)std::floor((x-mapOrigin[0])/mapCell),cy=(int)std::floor((y-mapOrigin[1])/mapCell);
    if(cx<0||cy<0||cx>=mapWidth||cy>=mapHeight) return nullptr;
    int own=seamCells[(size_t)cy*mapWidth+cx].own;
    return own==noSector?nullptr:&sectors[own];
}
// A streak of rain whose head is at (x, y, z), moving along (vx, vy, vz):
// length units of it trail behind the head, drawn in pieces of whole Doom
// pixels, so a slant shows as a stair the way an old sprite would draw it.
void streak(const Uniforms &camera,float x,float y,float z,float vx,float vy,float vz,float length,int pieces,
            const std::array<float,3> &color,float alpha,float width=.55f) {
    const float speed=std::sqrt(vx*vx+vy*vy+vz*vz);
    if(speed<1.f||pieces<=0)return;
    width=std::clamp(width,.35f,2.5f);
    const float step=length/pieces,dx=vx/speed,dy=vy/speed,dz=vz/speed;
    const auto albedo=rainAlbedo();
    for(int k=0;k<pieces;++k) {
        const float back=step*(k+.5f);
        pixelBlock(particleVertices,camera,x-dx*back,y-dy*back,z-dz*back,width,step/width,
                   color,false,&albedo,true,nullptr,alpha);
    }
}
bool reserveRainBlocks(int *remaining,int cost) {
    if(!remaining)return true;
    if(cost>*remaining)return false;
    *remaining-=cost;
    return true;
}
// Keep the original impact on bare floors and existing map liquids.
bool splash(const Uniforms &camera,float x,float y,float z,float tics,const sector_t &sector,uint32_t seed,
            float alpha,int *remaining) {
    const size_t index=&sector-sectors;
    const bool liquid=index<sectorMist.size()&&sectorMist[index].liquid;
    if(tics<0.f)return false;
    const int tic=int(tics);
    if(tic>(liquid?3:2)||!reserveRainBlocks(remaining,liquid?4+2*tic:2))return false;
    const auto color=rainColor(sector,x,y,z);
    if(liquid) {
        const float radius=1.5f+1.5f*tic;
        const int count=4+2*tic;
        for(int n=0;n<count;++n) {
            const float a=(n+hashUnit(n,tic,seed)*.5f)*2*float(doomPi)/count;
            pixelBlock(particleVertices,camera,x+std::cos(a)*radius,y+std::sin(a)*radius,z+.3f,
                       .5f,1,color,true,nullptr,true,nullptr,alpha*(.55f-.1f*tic));
        }
    } else {
        const float angle=hashUnit(5,6,seed)*2*float(doomPi),out=1.f+1.2f*tic,up=tic==1?1.5f:.5f;
        for(int side=-1;side<=1;side+=2)
            pixelBlock(particleVertices,camera,x+std::cos(angle)*out*side,y+std::sin(angle)*out*side,z+up,
                       .5f,1,color,true,nullptr,true,nullptr,alpha*.6f);
    }
    return true;
}
}

// World-anchored short gusts: no persistent actors or accumulating particles.
// Check the full drift path so specks fade instead of passing through shelter.
void visualRainHeading(float &x,float &y) {
    const float speed=std::hypot(rainWind[0],rainWind[1]);
    if(windMotion.active&&speed>1.f){x=rainWind[0]/speed;y=rainWind[1]/speed;}
    else rainHeading(x,y);
}

void buildOutdoorWind(const Uniforms &camera) {
    if(!settings.outdoorWind||camera.effects[2]!=0||seamCells.empty()||levelSerial!=r_levelserial||rainNow>rainfx::rainThreshold)return;
    constexpr float cell=64,reach=448,life=2.4f;
    float now=gameSeconds(),wx,wy;visualRainHeading(wx,wy);
    float density=std::clamp(settings.outdoorWindDensity,.25f,2.f)*.38f;
    int cx=int(std::floor(camera.eye[0]/cell)),cy=int(std::floor(camera.eye[1]/cell)),count=0;
    for(int gy=cy-8;gy<=cy+8&&count<128;++gy)for(int gx=cx-8;gx<=cx+8&&count<128;++gx){
        uint32_t seed=levelWeatherSeed()^0x871ab9u;
        if(hashUnit(gx,gy,seed)>density)continue;
        float clock=now+hashUnit(gx,gy,seed^1)*life;
        int cycle=int(std::floor(clock/life));float age=clock-cycle*life;
        seed^=uint32_t(cycle)*2654435761u;
        float x0=(gx+hashUnit(gx,gy,seed^2))*cell,y0=(gy+hashUnit(gx,gy,seed^3))*cell;
        const sector_t *room=sectorAt(x0,y0);
        if(!room||room->ceilingpic!=skyflatnum)continue;
        int own=int(room-sectors);bool ground=hashUnit(gx,gy,seed^4)<.35f;
        if(ground&&sectorMist[own].liquid)continue;
        float speed=(ground?105.f:85.f)+70*hashUnit(gx,gy,seed^5),phase=hashUnit(gx,gy,seed^6)*2*doomPi;
        // Integrate shared gusts so nearby specks surge together without
        // jumping when the wind changes speed. Small eddies add crosswind.
        float born=now-age;
        auto drift=[&](float t,float &dx,float &dy){
            float travel=speed*(t+.32f*(std::sin((born+t)*2)-std::sin(born*2)));
            float swirl=(ground?7.f:13.f)*(std::sin(t*4+phase)-std::sin(phase));
            dx=wx*travel-wy*swirl;dy=wy*travel+wx*swirl;
        };
        float driftX,driftY;drift(age,driftX,driftY);
        float x=x0+driftX,y=y0+driftY;
        bool sheltered=false;
        int steps=std::clamp(int(std::ceil(speed*1.7f*age/8)),1,96);
        for(int k=1;k<=steps;++k){float sx,sy;drift(age*k/steps,sx,sy);
            if(sectorAt(x0+sx,y0+sy)!=room){sheltered=true;break;}}
        if(sheltered)continue;
        float floor=floorZ(room),z=floor+(ground?2.f:12+100*hashUnit(gx,gy,seed^7));
        z+=ground?4*std::abs(std::sin(age*7+phase)):9*std::sin(age*4+phase);
        if(z>=ceilZ(room)-2)continue;
        float dx=x-camera.eye[0],dy=y-camera.eye[1],dist=std::hypot(dx,dy);
        if(dist>reach||dist<16)continue;
        float fade=std::min({1.f,age*2,(life-age)*2,(reach-dist)/96,(dist-16)/24});
        Image &flat=lumpImage(firstflat+flattranslation[room->floorpic],true);
        auto tint=averageColor(flat);
        float light=lighting(room);
        for(float &c:tint)c=(.32f+c*.45f)*light;
        pixelBlock(particleVertices,camera,x,y,z,ground?1.2f:.55f,ground?.65f:1.f,tint,false,nullptr,false,nullptr,fade*(ground?.65f:.38f));
        ++count;
    }
}

extern "C" void I_TestOutdoorWind() {
    auto saved=settings;float oldRain=rainNow;auto savedVertices=std::move(particleVertices);
    settings.outdoorWind=1;settings.outdoorWindDensity=2;rainNow=0;
    Uniforms camera={};camera.forward[0]=1;camera.right[1]=1;camera.up[2]=1;camera.projection[0]=camera.projection[1]=1;
    size_t dry=0;
    for(int y=0;y<mapHeight&&!dry;y+=4)for(int x=0;x<mapWidth&&!dry;x+=4){
        float px=mapOrigin[0]+(x+.5f)*mapCell,py=mapOrigin[1]+(y+.5f)*mapCell;
        const sector_t *s=sectorAt(px,py);if(!s||s->ceilingpic!=skyflatnum)continue;
        camera.eye[0]=px;camera.eye[1]=py;camera.eye[2]=floorZ(s)+40;
        particleVertices.clear();buildOutdoorWind(camera);dry=particleVertices.size();
    }
    if(!dry||dry>128*6)I_Error("Outdoor wind missing or over particle budget");
    particleVertices.clear();rainNow=1;buildOutdoorWind(camera);
    if(particleVertices.size()>dry)I_Error("Rain increased wind dust");
    particleVertices.clear();settings.outdoorWind=0;buildOutdoorWind(camera);
    if(!particleVertices.empty())I_Error("Wind toggle failed");
    settings=saved;rainNow=oldRain;particleVertices=std::move(savedVertices);
    puts("PASS outdoor wind renders under sky, respects particle cap, rain reduction and toggle");
}

// Milestone C: world-anchored distant rain curtains under actual sky sectors.
// Fixed 12-curtain / 96-streak ceiling, with no dynamic actors or persistent
// geometry. This adds to (not replaces) the existing per-cell rain and splash.
// Each streak is validated against sky exposure so it cannot enter a room.
static void buildStormCurtains(const Uniforms &camera,float now) {
    if(stormCurtainNow<0.10f||!settings.stormAtmosphere)return;
    constexpr float cell=160.f,reach=640.f;
    constexpr int maxCurtains=12,streaksPerCurtain=8;
    const int cx=int(std::floor(camera.eye[0]/cell));
    const int cy=int(std::floor(camera.eye[1]/cell));
    const float windLength=std::hypot(rainWind[0],rainWind[1]);
    if(windLength<1.f)return;
    const float wx=rainWind[0]/windLength,wy=rainWind[1]/windLength;
    const uint32_t salt=weatherSeed^0x7dbbe321u;
    int rendered=0;
    for(int gy=cy-4;gy<=cy+4&&rendered<maxCurtains;++gy)
    for(int gx=cx-4;gx<=cx+4&&rendered<maxCurtains;++gx) {
        if(hashUnit(gx,gy,salt)>.12f+.17f*stormCurtainNow)continue;
        const float centerX=(gx+.25f+.50f*hashUnit(gx,gy,salt^1u))*cell;
        const float centerY=(gy+.25f+.50f*hashUnit(gx,gy,salt^2u))*cell;
        const float dist=std::hypot(centerX-camera.eye[0],centerY-camera.eye[1]);
        if(dist<190.f||dist>reach)continue;
        const sector_t *sector=sectorAt(centerX,centerY);
        if(!sector||sector->ceilingpic!=skyflatnum)continue;
        const float bottom=floorZ(sector)+12.f;
        const float top=rainfx::outdoorRainTop(floorZ(sector),ceilZ(sector))-14.f;
        if(top-bottom<36.f)continue;
        const float phase=hashUnit(gx,gy,salt^3u);
        // Horizontal sweep repeats per cell; fade the curtain near its wrap.
        const float motion=std::fmod(now*(28.f+20.f*stormCurtainNow)+phase*cell,cell)/cell;
        const float sweep=(motion-.5f)*cell*.42f;
        const float wrapFade=std::clamp(std::min(motion,1.f-motion)*8.f,0.f,1.f);
        const float distanceFade=std::clamp((reach-dist)/120.f,0.f,1.f);
        const float alpha=stormCurtainNow*wrapFade*distanceFade*.21f;
        if(alpha<.015f)continue;
        auto tint=rainAlbedo();
        for(float &component:tint)component=std::min(1.f,component*1.18f);
        for(int n=0;n<streaksPerCurtain;++n) {
            // A sparse narrow vertical sheet, perpendicular to wind.
            const float across=(float(n)-3.5f)*10.f;
            const float x=centerX-wy*across+wx*sweep;
            const float y=centerY+wx*across+wy*sweep;
            const sector_t *at=sectorAt(x,y);
            if(!at||at->ceilingpic!=skyflatnum)continue;
            const float speed=440.f+70.f*hashUnit(n,gx,salt^4u);
            // One vertical cycle per curtain cell: sweeping across another
            // sector must not rephase it. Fade both ends of the wrap, and
            // reject drops that would cross the receiving floor.
            const auto fall=rainfx::curtainFall(now,speed,hashUnit(n,gy,salt^5u),bottom,top);
            const float z=fall.z;
            if(z<floorZ(at)+10.f||fall.fade<.015f)continue;
            const float opacity=alpha*fall.fade*(.65f+.35f*hashUnit(n,gy,salt^6u));
            auto litTint=tint;
            addEclipseRain(litTint,tint,eclipseRainAmount(*at,x,y,z));
            streak(camera,x,y,z,rainWind[0],rainWind[1],-speed,
                   12.f,1,litTint,opacity);
        }
        ++rendered;
    }
}

namespace {
struct RainDetailFrame {
    int blocks;
    const std::vector<RainPuddleSite> &puddles;
    int indoorParticles=0;
    bool hasNearbyPuddles=false;
    std::array<bool,rainfx::maxPuddles> nearby{},hit{};
};

struct NearbySource { int index; float distance2; };
template<int Max,class Sites,class Eligible>
auto nearbySources(const Uniforms &camera,const Sites &sites,int limit,float reach,int &count,Eligible eligible) {
    std::array<NearbySource,Max> order{};
    count=0;
    for(size_t i=0;i<sites.size();++i) {
        const auto &site=sites[i];
        if(!eligible(site))continue;
        const auto position=[](const auto &source) {
            if constexpr(std::is_same_v<std::decay_t<decltype(source)>,RainRunoffEdge>)
                return std::array<float,2>{source.lowerX,source.lowerY};
            else return std::array<float,2>{source.x,source.y};
        }(site);
        const float dx=position[0]-camera.eye[0],dy=position[1]-camera.eye[1],d2=dx*dx+dy*dy;
        if(d2>reach*reach)continue;
        if(d2>96.f*96.f&&dx*camera.forward[0]+dy*camera.forward[1]<-.3f*std::sqrt(d2))continue;
        if(count==limit&&d2>=order[count-1].distance2)continue;
        int at=std::min(count,limit-1);
        for(;at>0&&d2<order[at-1].distance2;--at)order[at]=order[at-1];
        order[at]={int(i),d2};
        count=std::min(limit,count+1);
    }
    return order;
}

int animatedPuddle(const RainDetailFrame &frame,int sector,float x,float y) {
    int site;
    return frame.hasNearbyPuddles&&rainPuddleContains(sector,x,y,&site)&&frame.nearby[site]?site:-1;
}

void floorWaterBlock(float x,float y,float z,float tx,float ty,float length,float width,
                     const std::array<float,3> &color,float alpha) {
    auto point=[&](float u,float v) {
        Vertex out={x+tx*u-ty*v,y+ty*u+tx*v,z,0,0,alpha,0};
        out.red=color[0];out.green=color[1];out.blue=color[2];
        return out;
    };
    const float u=length*.5f,v=width*.5f;
    quad(particleVertices,point(-u,-v),point(u,-v),point(u,v),point(-u,v));
}

bool drawPuddleRipple(int site,float x,float y,float z,float age,float strength,uint32_t seed,RainDetailFrame &frame) {
    constexpr float lifetime=.60f;
    if(age<0.f||age>=lifetime||strength<=rainfx::moistureThreshold)return false;
    const auto &p=frame.puddles[site];
    const float q=age/lifetime;
    const float width=1.05f+.35f*q;
    // Fit the whole ring inside the shader's minimum irregular boundary.
    const float available=p.radius*.80f-std::hypot(x-p.x,y-p.y)-width*.75f-1.f;
    const float radius=std::min(10.f,available)*(.20f+.80f*q);
    if(radius<.60f)return false;
    const int points=std::clamp(int(2.f*doomPi*radius/width),8,32);
    if(!reserveRainBlocks(&frame.blocks,points))return false;
    const auto color=paletteColor(rainColor(sectors[p.sector],x,y,z));
    const float phase=float(seed&255u)*(2.f*float(doomPi)/256.f);
    const float opacity=strength*(1.f-q)*.78f;
    for(int n=0;n<points;++n) {
        const float a=phase+2.f*float(doomPi)*float(n)/float(points);
        const float nx=std::cos(a),ny=std::sin(a);
        floorWaterBlock(x+nx*radius,y+ny*radius,z+.22f,-ny,nx,width,width*.72f,color,opacity);
    }
    frame.hit[site]=true;
    return true;
}

void rainImpact(const Uniforms &camera,float x,float y,float z,float tics,const sector_t &sector,
                uint32_t seed,float alpha,RainDetailFrame &frame,int *budget=nullptr) {
    const int site=animatedPuddle(frame,int(&sector-sectors),x,y);
    if(site>=0) {
        // Ambient cycles own open-sky puddles. Sills, leaks, runoff and
        // penetrating rain use their actual landing event.
        const auto origin=frame.puddles[site].origin;
        const auto &p=frame.puddles[site];
        if(frame.hit[site]||origin==RainPuddleSite::Origin::Outdoor||
           (origin==RainPuddleSite::Origin::Portal&&rainExposureAt(p.sector,p.x,p.y)>.02f))return;
        if(drawPuddleRipple(site,x,y,z,tics/TICRATE,alpha,seed,frame))return;
    }
    splash(camera,x,y,z,tics,sector,seed,alpha,budget);
}

// Use actual world-space dimensions, not pixelBlock's minimum projected
// Doom pixel. Fine strands stay narrow even near the camera.
void fineFlowQuad(float x,float y,float tx,float ty,float bottom,float top,
                  float lowWidth,float highWidth,const std::array<float,3> &color,
                  float alpha,RainDetailFrame &frame,float lowShift=0.f,float highShift=0.f) {
    if(top<=bottom||alpha<=.01f||!reserveRainBlocks(&frame.blocks,1))return;
    auto v=[&](float u,float z) {
        Vertex out={x+tx*u,y+ty*u,z,0,0,alpha,0};
        out.red=color[0];out.green=color[1];out.blue=color[2];return out;
    };
    quad(particleVertices,v(highShift-highWidth*.5f,top),v(highShift+highWidth*.5f,top),
         v(lowShift+lowWidth*.5f,bottom),v(lowShift-lowWidth*.5f,bottom));
}

std::array<float,3> flowColor(int sector,float x,float y,float z,bool blood) {
    if(!blood)return rainColor(sectors[sector],x,y,z);
    const float l=std::clamp(lighting(&sectors[sector]),.12f,1.f);
    const float gain=1.f+.65f*eclipseRainAmount(sectors[sector],x,y,z);
    return {std::min(1.f,.64f*l*gain),.075f*l*gain,.065f*l*gain};
}

void fineFallingDrop(const Uniforms &camera,int sector,float x,float y,float bottom,float top,
                     float width,float alpha,RainDetailFrame &frame,bool blood=false) {
    const float len=std::hypot(camera.right[0],camera.right[1]);
    if(len<.001f)return;
    fineFlowQuad(x,y,camera.right[0]/len,camera.right[1]/len,bottom,top,
        width*.72f,width,flowColor(sector,x,y,(bottom+top)*.5f,blood),alpha,frame);
}

void drawWaterColumn(const Uniforms &camera,int sector,float x,float y,float top,float floor,
                     float strength,float phase,RainDetailFrame &frame,bool blood=false) {
    const float height=top-floor;
    if(height<3.f)return;
    const auto &m=blood?rainfx::bloodFlow:rainfx::waterFlow;
    const float length=std::min(height-.8f,2.f+4.f*strength);
    const float head=top-.35f-length-phase*(height-length-.7f);
    fineFallingDrop(camera,sector,x,y,head,head+length,m.beadWidth*(.65f+.35f*strength),
        m.beadAlpha*std::sqrt(rainfx::unit(strength)),frame,blood);
}

// A dark wet channel and a tapered highlight adhere to the true wall plane.
// The moving leading bead is independent of the continuous film. All pieces
// share the rain detail budget and deterministic source phase.
void drawSurfaceFlow(int sector,float x,float y,float tx,float ty,float top,float floor,
                     float strength,float phase,uint32_t seed,RainDetailFrame &frame,bool blood) {
    const float height=top-floor;
    if(height<.5f||strength<=.035f)return;
    const auto &m=blood?rainfx::bloodFlow:rainfx::waterFlow;
    const float fade=std::sqrt(rainfx::unit(strength));
    const float width=m.width*(.75f+.25f*strength);
    const auto tint=flowColor(sector,x,y,(top+floor)*.5f,blood);
    const std::array<float,3> dark=blood?std::array<float,3>{.16f,.018f,.016f}:
        std::array<float,3>{.055f,.07f,.08f};
    const float low=floor+.15f,high=top-.12f;
    const float bend=(hashUnit(1,7,seed)-.5f)*width*.5f;
    fineFlowQuad(x,y,tx,ty,low,high,width*1.8f,width*2.5f,dark,.18f*fade,frame);
    const float middle=low+(high-low)*.52f;
    fineFlowQuad(x,y,tx,ty,middle,high,width*.85f,width,tint,m.trailAlpha*fade,frame,bend,0.f);
    fineFlowQuad(x,y,tx,ty,low,middle,width*.60f,width*.85f,tint,m.trailAlpha*.8f*fade,frame,0.f,bend);
    const float beadLength=std::min(height*.45f,1.5f+2.f*strength);
    const float beadTop=high-phase*std::max(0.f,high-low-beadLength);
    fineFlowQuad(x,y,tx,ty,std::max(low,beadTop-beadLength),beadTop,m.beadWidth*.75f,m.beadWidth*.45f,
                 tint,m.beadAlpha*fade,frame);
}

void drawWeatherDrip(const Uniforms &camera,int sector,float x,float y,float top,float floor,
                     float strength,float now,uint32_t seed,RainDetailFrame &frame,
                     float dx=0,float dy=0,bool sill=false) {
    if(strength<(sill?rainfx::sillThreshold:.03f)||top<=floor+2.f||top>ceilZ(&sectors[sector])+.05f)return;
    constexpr float gravity=800.f,impact=.55f;
    const auto &room=sectors[sector];
    const float fall=std::sqrt(2.f*(top-floor)/gravity);
    const float hang=.25f+.35f*hashUnit(3,0,seed);
    const float period=hang+fall+impact,clock=now+hashUnit(4,0,seed)*period;
    const float age=clock-std::floor(clock/period)*period;
    const float alpha=.28f+.27f*std::sqrt(rainfx::unit(strength));
    if(sill&&strength>.22f) {
        const float phase=std::fmod(now*1.8f+hashUnit(0,5,seed),1.f);
        if(phase<.72f)drawWaterColumn(camera,sector,x-dx,y-dy,top,floor,strength,phase/.72f,frame);
    }
    if(age<hang) {
        if(age>hang*.35f)
            fineFallingDrop(camera,sector,x-dx,y-dy,top-.65f,top-.12f,.34f+.18f*strength,alpha,frame);
    } else if(age<hang+fall) {
        const float t=age-hang,z=top-.5f*gravity*t*t;
        const float px=x-dx*(1.f-t/fall),py=y-dy*(1.f-t/fall);
        const float length=std::min(3.f+2.f*strength,top-z);
        if(length>.10f)fineFallingDrop(camera,sector,px,py,z,z+length,.34f+.20f*strength,alpha,frame);
    } else {
        rainImpact(camera,x,y,floor,(age-hang-fall)*TICRATE,room,seed,alpha,frame,&frame.blocks);
    }
}

// Atmospheric blood landing marks are transient geometry only. Do not call
// rainImpact (water) or any combat blood/decal API.
void drawFlowLanding(int sector,float x,float y,float floor,float phase,float strength,
                     RainDetailFrame &frame,bool blood,float outwardX=0.f,float outwardY=0.f) {
    if(phase<.76f||phase>=1.f)return;
    const float age=(phase-.76f)/.24f,alpha=(1.f-age)*strength*.38f;
    const auto tint=flowColor(sector,x,y,floor,blood);
    for(int k=0;k<4;++k) {
        const bool edge=outwardX!=0.f||outwardY!=0.f;
        const float a=edge?std::atan2(outwardY,outwardX)+(float(k)-1.5f)*float(doomPi/6):float(k)*float(doomPi*.5);
        const float nx=std::cos(a),ny=std::sin(a),r=.45f+age*(edge?1.2f:2.5f);
        const float px=x+nx*r,py=y+ny*r;
        if(std::abs(px)>=32767.f||std::abs(py)>=32767.f)continue;
        const auto *sub=R_PointInSubsector(fixed_t(px*FRACUNIT),fixed_t(py*FRACUNIT));
        if(!sub||sub->sector!=&sectors[sector])continue;
        if(SV_Active()&&SV_TraceTagged(SVRay_Weather,x,y,floor+.3f,px-x,py-y,0,nullptr,nullptr)<1.f)continue;
        if(!reserveRainBlocks(&frame.blocks,1))break;
        floorWaterBlock(px,py,floor+.16f,-ny,nx,.7f+age*.5f,.25f,tint,alpha);
    }
}

void drawRoofRunoff(const Uniforms &camera,float now,int detail,RainDetailFrame &frame,bool blood) {
    if(!settings.weatherPenetration||(!settings.rainDripping&&!settings.rainRunoff))return;
    const auto &sites=roofRunoffSites();
    int count=0;
    const auto near=nearbySources<rainfx::maxRoofRunoff>(camera,sites,rainfx::roofBudget(detail),384.f,count,
        [&](const auto &e){return e.supported&&(blood?e.blood:e.water)>.035f;});
    const auto &m=blood?rainfx::bloodFlow:rainfx::waterFlow;
    for(int n=0;n<count;++n) {
        const auto &e=sites[near[n].index];
        const auto *sky=&sectors[e.sky],*roof=&sectors[e.covered];
        if(sky->ceilingpic!=skyflatnum||roof->ceilingpic==skyflatnum||
           !weatherLineClear(e.line,false)||windowPaneForLine(e.line)>=0)continue;
        const float top=ceilZ(roof),floor=floorZ(sky),skyTop=ceilZ(sky);
        if(!rainfx::roofOpening(floor,skyTop,floorZ(roof),top))continue;
        const float strength=blood?e.blood:e.water;
        const float period=(.65f+.30f*hashUnit(2,0,e.seed)+std::sqrt((top-floor)/400.f))/m.speed;
        const float phase=std::fmod(now/period+hashUnit(0,0,e.seed),1.f);
        const float nx=e.ty,ny=-e.tx;
        if(settings.rainRunoff&&e.wallSupported)
            drawSurfaceFlow(e.sky,e.x+nx*rainfx::surfaceOffset,e.y+ny*rainfx::surfaceOffset,
                e.tx,e.ty,std::min(skyTop,top+18.f),top,strength,phase,e.seed,frame,blood);
        if(settings.rainDripping) {
            const float x=e.x+nx*rainfx::roofDropOffset,y=e.y+ny*rainfx::roofDropOffset;
            if(phase<.76f)drawWaterColumn(camera,e.sky,x,y,top,floor,strength,phase/.76f,frame,blood);
            else drawFlowLanding(e.sky,x,y,floor,phase,strength,frame,blood,nx,ny);
        }
    }
}

void drawRainCell(const Uniforms &camera,int gx,int gy,float now,float density,float lodAlpha,
                  float fx,float fy,bool cullBehind,RainDetailFrame &frame) {
    constexpr float cell=16.f;
    if(hashUnit(gx,gy,weatherSeed)>=density)return;
    float x0=(gx+hashUnit(gx,gy,weatherSeed^1u))*cell,y0=(gy+hashUnit(gx,gy,weatherSeed^2u))*cell;
    const float dx=x0-camera.eye[0],dy=y0-camera.eye[1],d2=dx*dx+dy*dy;
    if(d2>640.f*640.f)return;
    const float distance=std::sqrt(d2);
    // Behind the eye only near it, where a glance down still shows them.
    if(distance>96&&(dx*fx+dy*fy)<-.3f*distance&&cullBehind)return;
    const sector_t *sector=sectorAt(x0,y0);
    if(!sector||sector->ceilingpic!=skyflatnum) return;
    float floor=floorZ(sector),top=rainfx::outdoorRainTop(floor,ceilZ(sector)),height=top-floor;
    if(height<8) return;
    uint32_t seed=hash32((uint32_t)gx*73856093u^(uint32_t)gy*19349663u^weatherSeed);
    float speed=520*(0.85f+0.3f*hashUnit(gx,gy,weatherSeed^3u)),fall=height/speed,period=fall+0.15f;
    float clock=now+hashUnit(gx,gy,weatherSeed^4u)*period*7;
    int cycle=(int)std::floor(clock/period);
    float age=clock-cycle*period;
    uint32_t own=seed^(uint32_t)cycle*2654435761u;
    // It lands in its cell, coming in on the wind from upwind of it; on
    // the way it may cross other open sky, or pass over a roof, never
    // through a room.
    float lx=x0+(hashUnit(cycle,1,own)-0.5f)*cell*0.5f,ly=y0+(hashUnit(cycle,2,own)-0.5f)*cell*0.5f;
    float early=std::min(age,fall)-fall;
    float x=lx+rainWind[0]*early,y=ly+rainWind[1]*early;
    if(windMotion.active) {
        const float horizon=std::min(-early,.45f);
        const float f=std::clamp(renderFraction,0.f,1.f);
        const auto displacement=[&](int axis) {
            const float velocity=stormInterpolate(windMotion.previous[axis],windMotion.current[axis],f);
            const float acceleration=stormInterpolate(windMotion.previousAcceleration[axis],
                                               windMotion.acceleration[axis],f);
            return velocity*early-.5f*acceleration*horizon*horizon;
        };
        x=lx+displacement(0);y=ly+displacement(1);
    }
    const sector_t *landing=sectorAt(lx,ly);
    if(landing!=sector) return;
    const sector_t *at=sectorAt(x,y);
    float zHere=top-speed*std::min(age,fall);
    if(!at||(at!=sector&&at->ceilingpic!=skyflatnum&&zHere<ceilZ(at))) return;
    if(age<fall) {
        float z=zHere;
        if(z<floor+1) return;
        float alpha=0.32f+0.25f*hashUnit(cycle,3,own);
        streak(camera,x,y,z,rainWind[0],rainWind[1],-speed,10,distance<320?3:distance<520?2:1,rainColor(*sector,x,y,z),alpha*lodAlpha*std::min(1.0f,rainNow*2));
    }
    else if(distance<384)rainImpact(camera,lx,ly,floor,(age-fall)*TICRATE,*sector,own,lodAlpha,frame);
}

void drawOutdoorRain(const Uniforms &camera,float now,int detail,RainDetailFrame &frame) {
    constexpr float cell=32.f,reach=640.f,padding=23.f;
    const int x0=int(std::floor((camera.eye[0]-reach)/cell)),x1=int(std::floor((camera.eye[0]+reach)/cell));
    const int y0=int(std::floor((camera.eye[1]-reach)/cell)),y1=int(std::floor((camera.eye[1]+reach)/cell));
    const float flat=std::hypot(camera.forward[0],camera.forward[1]);
    const float fx=flat>1e-3f?camera.forward[0]/flat:0,fy=flat>1e-3f?camera.forward[1]/flat:0;
    constexpr std::array<float,3> first{128.f,256.f,448.f},second{128.f,448.f,704.f};
    for(int gy=y0;gy<=y1;++gy)for(int gx=x0;gx<=x1;++gx) {
        const float dx=(gx+.5f)*cell-camera.eye[0],dy=(gy+.5f)*cell-camera.eye[1],d2=dx*dx+dy*dy;
        if(d2>(reach+padding)*(reach+padding))continue;
        const float distance=std::sqrt(d2);
        if(flat>.5f&&distance>96.f+padding&&dx*fx+dy*fy<-.3f*distance-padding)continue;
        const float inner=rainfx::unit((first[detail]+64.f-distance)/64.f);
        const float middle=rainfx::unit((second[detail]+64.f-distance)/64.f);
        const int rotation=int(hashUnit(gx,gy,weatherSeed^0x21cae2u)*4.f)&3;
        // Far rain keeps one stable 16-unit trajectory from each 32-unit
        // cell. The other samples fade out without relocating visible drops.
        for(int rank=0;rank<4;++rank) {
            const float alpha=rank==0?1.f:rank==1?middle:inner;
            if(alpha<.015f)break;
            const int local=(rank+rotation)&3;
            drawRainCell(camera,2*gx+(local&1),2*gy+(local>>1),now,.7f*rainNow,alpha,fx,fy,flat>.5f,frame);
        }
    }
}

std::array<float,3> sandTint(float variation,bool heavy,float light) {
    std::array<float,3> tint=heavy?
        std::array<float,3>{.51f+.13f*variation,.32f+.11f*variation,.18f+.07f*variation}:
        std::array<float,3>{.56f+.14f*variation,.39f+.12f*variation,.24f+.07f*variation};
    for(float &c:tint)c*=.68f+.32f*light;
    return tint;
}

void drawOpeningParticles(const Uniforms &camera,float now,const rainfx::DetailBudget &limit,RainDetailFrame &frame) {
    const auto &portals=rainPortals();
    const bool sand=settings.episodeAtmosphere&&
        episodeAtmosphereNow==int(doom_episode::Profile::Starport)&&starportDustNow>.01f;
    const float dry=rainNow>rainfx::rainThreshold?0.f:1.f;
    const float dust=settings.outdoorWind?dry*std::min(1.f,settings.outdoorWindDensity*.65f):0.f;
    float wx=rainWind[0],wy=rainWind[1];
    if(!sand)visualRainHeading(wx,wy);
    int count=0;
    const auto ordered=nearbySources<rainfx::maxPortals>(camera,portals,limit.indoorParticles,384.f,count,
        [&](const RainPortal &p) {
            const auto openNow=[](const RainPortal &opening) {
                const auto &from=sectors[opening.source],&to=sectors[opening.sector];
                return opening.open&&(opening.pane<0||paneAtmosphereOpen(opening.pane))&&
                    weatherLineClear(opening.line,opening.pane>=0)&&
                    units(std::min(from.ceilingheight,to.ceilingheight))-
                    units(std::max(from.floorheight,to.floorheight))>=4.f;
            };
            if(!openNow(p)||(p.upstream>=0&&!openNow(portals[p.upstream])))return false;
            return (settings.weather&&p.fresh>.02f)||
                (sand||dust>.01f)&&rainfx::alignment(wx,wy,p.ty,-p.tx)>.03f;
        });
    for(int i=0;i<count&&frame.indoorParticles<limit.indoorParticles&&frame.blocks>0;++i) {
        const auto &p=portals[ordered[i].index];
        const float normalX=p.ty,normalY=-p.tx;
        const float wind=rainfx::alignment(wx,wy,normalX,normalY);
        const float drySupply=(sand?starportDustNow:dust)*wind;
        const auto &room=sectors[p.sector];
        const float floor=floorZ(&room);
        if(p.top-p.bottom<4.f)continue;
        const int samples=std::clamp(int(p.length*(std::max(p.fresh,drySupply))*.15f)+1,1,8);
        for(int n=0;n<samples&&frame.indoorParticles<limit.indoorParticles&&frame.blocks>0;++n) {
            const uint32_t seed=p.seed^uint32_t(n)*0x9e3779b9u;
            const bool water=settings.weather&&p.fresh>.02f&&(drySupply<=.02f||hashUnit(n,1,seed)<p.fresh/(p.fresh+drySupply));
            if(!water&&drySupply<=.02f)continue;
            const float period=water?.52f+.42f*hashUnit(n,0,seed):1.2f+.7f*hashUnit(n,0,seed);
            const float clock=now+period*hashUnit(n,2,seed);
            const int cycle=int(std::floor(clock/period));
            const float age=clock-period*cycle;
            const float along=p.length*(.06f+.88f*hashUnit(cycle,4,seed));
            const float z0=p.bottom+1.f+(p.top-p.bottom-2.f)*(.22f+.65f*hashUnit(cycle,5,seed));
            const float speed=water?45.f+85.f*p.fresh:p.reach/period;
            const float t=water?std::min(age,(std::sqrt(2500.f+1680.f*std::max(0.f,z0-floor))-50.f)/840.f):age;
            const float travel=.65f+speed*t;
            const float z=water?z0-50.f*t-420.f*t*t:
                z0-9.f*age/period+2.f*std::sin(age*6.f+hashUnit(n,5,seed)*6.f);
            const float x=p.ax+p.tx*along+normalX*travel,y=p.ay+p.ty*along+normalY*travel;
            if(!rainPortalPath(p,along,travel,z0,std::max(floor+.15f,z)))continue;
            if(water) {
                const float alpha=.48f+.24f*p.fresh;
                if(t<age) {
                    const int before=frame.blocks;
                    rainImpact(camera,x,y,floor,(age-t)*TICRATE,room,seed,alpha,frame,&frame.blocks);
                    if(frame.blocks<before)++frame.indoorParticles;
                } else if(reserveRainBlocks(&frame.blocks,2)) {
                    const float vz=-50.f-840.f*t;
                    const float length=std::min(8.f,travel*std::hypot(speed,vz)/speed);
                    streak(camera,x,y,z,normalX*speed,normalY*speed,vz,length,2,rainColor(room,x,y,z),alpha*.72f,.55f);
                    ++frame.indoorParticles;
                }
            } else if(z>floor+1.f&&reserveRainBlocks(&frame.blocks,1)) {
                std::array<float,3> tint;
                if(sand)tint=sandTint(hashUnit(cycle,6,seed),false,rainfx::unit(lighting(&room)));
                else {
                    tint=averageColor(lumpImage(firstflat+flattranslation[room.floorpic],true));
                    const float light=lighting(&room);
                    for(float &c:tint)c=(.32f+c*.45f)*light;
                }
                const float life=age/period;
                const float alpha=drySupply*std::min(life*8.f,1.f)*(1.f-life)*.65f;
                pixelBlock(particleVertices,camera,x,y,z,.9f,1.f,tint,false,nullptr,false,nullptr,alpha);
                ++frame.indoorParticles;
            }
        }
    }
}

void logRainDetails(const RainDetailFrame &frame,const rainfx::DetailBudget &limit,int nearbyPuddles) {
    static const bool enabled=[] {
        const char *value=std::getenv("DOOM_RAIN_DEBUG");
        return value&&std::strcmp(value,"1")==0;
    }();
    if(!enabled)return;
    static unsigned lastLevel=~0u;
    static int lastSecond=-1;
    const int second=leveltime/TICRATE;
    if(lastLevel==r_levelserial&&lastSecond==second)return;
    lastLevel=r_levelserial;lastSecond=second;
    int open=0,receiving=0;
    for(int i=0;i<windowPaneCount();++i) {
        open+=paneAtmosphereOpen(i);
        receiving+=paneRainInput(i)>.02f;
    }
    const auto &portals=rainPortals();
    const auto &edges=rainRunoffEdges();
    const auto activePortals=std::count_if(portals.begin(),portals.end(),[](const auto &p){return p.open;});
    const auto activePuddles=std::count_if(frame.puddles.begin(),frame.puddles.end(),[](const auto &p){return p.radius>0.f;});
    const bool blood=episodeAtmosphereNow==int(doom_episode::Profile::BloodHell);
    const auto activeRunoff=std::count_if(edges.begin(),edges.end(),[&](const auto &e){return e.supported&&(blood?e.bloodAmount:e.amount)>.035f;});
    const auto &roofs=roofRunoffSites();
    const auto activeRoofs=std::count_if(roofs.begin(),roofs.end(),[&](const auto &e){return e.supported&&(blood?e.blood:e.water)>.035f;});
    std::fprintf(stderr,"RAIN 2.2 rain=%.2f wet=%.2f windows=%d/%d receiving=%d portals=%zu/%zu "
        "puddles=%zu/%zu nearby=%d runoff=%zu/%zu roofs=%zu/%zu blood=%d indoor=%d/%d blocks=%d/%d\n",
        rainNow,wetNow,open,windowPaneCount(),receiving,size_t(activePortals),portals.size(),
        size_t(activePuddles),frame.puddles.size(),nearbyPuddles,size_t(activeRunoff),edges.size(),
        size_t(activeRoofs),roofs.size(),int(blood),frame.indoorParticles,limit.indoorParticles,limit.blocks-frame.blocks,limit.blocks);
}
} // namespace

void buildRain(const Uniforms &camera) {
    rainLightCount=0;
    if(!settings.accelerated||gamestate!=GS_LEVEL||camera.effects[2]!=0||seamCells.empty()||
       levelSerial!=r_levelserial||weatherLevelSerial!=r_levelserial)return;
    selectRainLights(camera);
    const bool blood=episodeAtmosphereNow==int(doom_episode::Profile::BloodHell);
    // Normal rain and Blood Hell share a single local detail budget; when
    // both are configured, the themed liquid wins for the surface streams.
    const int detail=std::clamp(blood&&rainNow<=rainfx::rainThreshold?settings.episodeParticles:settings.rainDetail,0,2);
    const auto &limit=rainfx::detailBudgets[detail];
    const auto &puddles=rainPuddles();
    RainDetailFrame frame{limit.blocks,puddles};
    const bool raining=settings.weather&&rainNow>rainfx::rainThreshold;
    const float now=gameSeconds();
    int puddleCount=0;
    const auto nearPuddles=nearbySources<rainfx::maxPuddles>(camera,puddles,limit.puddles,384.f,puddleCount,
        [](const auto &p){return settings.rainPuddles&&p.amount>rainfx::moistureThreshold;});
    frame.hasNearbyPuddles=puddleCount>0;
    for(int n=0;n<puddleCount;++n)frame.nearby[nearPuddles[n].index]=true;

    if(settings.rainDripping&&settings.weather) {
        const auto &windows=windowDripSites();
        int count=0;
        const auto nearWindows=nearbySources<rainfx::maxWindowDrips>(camera,windows,limit.windowDrips,384.f,count,
            [](const auto &d){return d.supported&&paneDripReserve(d.pane)>rainfx::sillThreshold;});
        for(int n=0;n<count;++n) {
            const auto &d=windows[nearWindows[n].index];
            const auto *room=&sectors[d.sector],*sill=&sectors[d.frame];
            const float top=floorZ(sill),floor=floorZ(room);
            if(std::min(ceilZ(sill),ceilZ(room))<=top+4.f)continue;
            drawWeatherDrip(camera,d.sector,d.x,d.y,top,floor,paneDripReserve(d.pane),now,d.seed,frame,d.dx,d.dy,true);
        }
        const auto &leaks=ceilingLeaks();
        const auto nearLeaks=nearbySources<rainfx::maxLeaks>(camera,leaks,limit.leaks,384.f,count,
            [](const auto &l){return l.supported&&l.dripReserve>.03f;});
        for(int n=0;n<count;++n) {
            const auto &l=leaks[nearLeaks[n].index];
            const auto *sector=&sectors[l.sector];
            const float top=ceilZ(sector),floor=floorZ(sector);
            drawWeatherDrip(camera,l.sector,l.x,l.y,top,floor,l.dripReserve,now,l.seed,frame);
            if(rainNow>.8f&&l.dripReserve>.65f&&hashUnit(leveltime/(2*TICRATE),0,l.seed)<.45f)
                drawWeatherDrip(camera,l.sector,l.x,l.y,top,floor,l.dripReserve*.6f,now,l.seed^0xe8f241u,frame);
        }
    }


    if(settings.rainRunoff&&(settings.weather||blood)) {
        const auto &edges=rainRunoffEdges();
        int count=0;
        // Use the same nearest admission as puddles, at the receiving floor.
        const auto nearRunoff=nearbySources<rainfx::maxRunoff>(camera,edges,limit.runoff,384.f,count,
            [&](const auto &e){return e.supported&&(blood?e.bloodAmount:e.amount)>.035f;});
        for(int n=0;n<count;++n) {
            const auto &e=edges[nearRunoff[n].index];
            const auto *upper=&sectors[e.upper],*lower=&sectors[e.lower];
            const float top=floorZ(upper),floor=floorZ(lower);
            if(top-floor<4.f||top-floor>40.f||std::min(ceilZ(upper),ceilZ(lower))<top+4.f||
               !weatherLineClear(e.line,false))continue;
            const float strength=blood?e.bloodAmount:e.amount;
            const auto &m=blood?rainfx::bloodFlow:rainfx::waterFlow;
            const float period=(.8f+.30f*hashUnit(1,0,e.seed))/m.speed;
            const float phase=std::fmod(now/period+hashUnit(0,0,e.seed),1.f);
            const float lipX=e.upperX-e.ty*3.f,lipY=e.upperY+e.tx*3.f;
            if(e.approach>=4.f&&reserveRainBlocks(&frame.blocks,1)) {
                const float length=std::min(7.f,e.approach-1.f);
                const float depth=1.f+length*.5f+(e.approach-length-1.f)*(1.f-phase);
                const float x=lipX+e.ty*depth,y=lipY-e.tx*depth;
                floorWaterBlock(x,y,top+.18f,e.ty,-e.tx,length,m.width,
                                flowColor(e.upper,x,y,top,blood),m.trailAlpha*strength);
            }
            if(e.wallSupported) {
                drawSurfaceFlow(e.lower,lipX-rainfx::surfaceOffset*e.ty,lipY+rainfx::surfaceOffset*e.tx,
                    e.tx,e.ty,top,floor,strength,phase,e.seed,frame,blood);
            } else if(phase<.68f) {
                const float x=lipX-1.4f*e.ty,y=lipY+1.4f*e.tx;
                drawWaterColumn(camera,e.lower,x,y,top,floor,strength,phase/.68f,frame,blood);
            }
            if(blood)drawFlowLanding(e.lower,e.lowerX,e.lowerY,floor,phase,strength,frame,true);
            else {
                const float impactAge=std::fmod(phase+.32f,1.f)*period;
                rainImpact(camera,e.lowerX,e.lowerY,floor,impactAge*TICRATE,*lower,
                           e.seed,.32f+.22f*strength,frame,&frame.blocks);
            }
        }
    }

    if(settings.weather||blood)drawRoofRunoff(camera,now,detail,frame,blood);
    drawOpeningParticles(camera,now,limit,frame);
    if(raining) {
        drawOutdoorRain(camera,now,detail,frame);
        buildStormCurtains(camera,now);
        for(int n=0;n<puddleCount;++n) {
            const int site=nearPuddles[n].index;
            const auto &p=puddles[site];
            if(frame.hit[site]||(p.origin!=RainPuddleSite::Origin::Outdoor&&
                p.origin!=RainPuddleSite::Origin::Portal))continue;
            const float fresh=rainExposureAt(p.sector,p.x,p.y);
            if(fresh<=.02f)continue;
            const float period=.65f+.55f*hashUnit(0,0,p.seed);
            const float clock=now+period*hashUnit(1,0,p.seed);
            const float age=std::fmod(clock,period);
            const auto &sector=sectors[p.sector];
            drawPuddleRipple(site,p.x,p.y,floorZ(&sector),age,.50f+.40f*fresh,p.seed,frame);
        }
    }
    logRainDetails(frame,limit,puddleCount);
    rainLightCount=0;
}

// D2.1 — Whiteout: Deimos has a near-field windblown layer and a thinner
// drifting powder layer. Uses deterministic world cells; no gameplay actors,
// persistent allocation or new shader. Every candidate and the swept motion
// path must remain under open sky. Ring order prioritizes near-camera flecks
// when the hard particle budget is reached, avoiding a far-side bias.
static void buildDeimosAtmosphere(const Uniforms &camera) {
    if(camera.effects[2]!=0||levelSerial!=r_levelserial||seamCells.empty())return;
    constexpr float cell=28.f,reach=455.f;
    const int density=std::clamp(settings.episodeParticles,0,2);
    const int crystalLimit=doom_episode::crystalBudget(density);
    const int dustLimit=doom_episode::frostDustBudget(density);
    const float now=gameSeconds();
    const float windLength=std::hypot(rainWind[0],rainWind[1]);
    const float wx=windLength>1.f?rainWind[0]/windLength:1.f;
    const float wy=windLength>1.f?rainWind[1]/windLength:0.f;
    const float gust=std::clamp(deimosGustNow,0.f,1.f);
    const float storm=std::clamp(deimosBlizzardNow,0.f,1.f);
    // The same depth extinction as outdoor surfaces: far crystals blend
    // into the cold veil instead of floating sharply over obscured scenery.
    const float frostStrength=settings.fog?
        doom_episode::deimosFogStrength(settings.deimosFog,storm):0.f;
    const float wind=std::clamp(windLength,90.f,270.f);
    const uint32_t salt=weatherSeed^0x65ba19d3u;
    const int cx=(int)std::floor(camera.eye[0]/cell);
    const int cy=(int)std::floor(camera.eye[1]/cell);
    int crystals=0,dust=0;
    // Bounded 33x33 neighboring cells. The inner rings are processed first,
    // so foreground density does not disappear when the cap is reached.
    for(int ring=0;ring<=16&&(crystals<crystalLimit||dust<dustLimit);++ring)
    for(int gy=cy-ring;gy<=cy+ring&&(crystals<crystalLimit||dust<dustLimit);++gy)
    for(int gx=cx-ring;gx<=cx+ring&&(crystals<crystalLimit||dust<dustLimit);++gx) {
        if(std::max(std::abs(gx-cx),std::abs(gy-cy))!=ring)continue;
        const uint32_t seed=hash32(uint32_t(gx)*0x9f28a713u^
                                   uint32_t(gy)*0x6c8e9cf5u^salt);
        for(int kind=0;kind<2;++kind) {
            const bool fine=kind!=0;
            if(fine?dust>=dustLimit:crystals>=crystalLimit)continue;
            const float selection=hashUnit(gx,gy,seed^(fine?0x293a16u:0xb1ce49u));
            if(selection>(fine?.75f+.10f*storm:.91f+.07f*storm))continue;
            const float life=fine?3.5f:2.8f;
            const float phase=hashUnit(gx,gy,seed^0x4c741fu);
            const float clock=now+phase*life;
            const int cycle=(int)std::floor(clock/life);
            const float age=clock-float(cycle)*life;
            const uint32_t own=hash32(seed^uint32_t(cycle)*0x9e3779b9u);
            const float x0=(gx+.12f+.76f*hashUnit(gx,gy,own^0x14u))*cell;
            const float y0=(gy+.12f+.76f*hashUnit(gx,gy,own^0x25u))*cell;
            const sector_t *origin=sectorAt(x0,y0);
            if(!origin||origin->ceilingpic!=skyflatnum)continue;
            const float floor=floorZ(origin),ceiling=ceilZ(origin),height=ceiling-floor;
            if(height<18.f)continue;
            const float start=floor+std::min(height-5.f,8.f+height*
                (.18f+.68f*hashUnit(gx,gy,own^0x41u)));
            const float vz=fine?-(3.f+7.f*hashUnit(gx,gy,own^0x63u)):
                -(11.f+15.f*hashUnit(gx,gy,own^0x54u));
            // Ice cuts across the air with sustained sideways motion. Powder
            // blows slower and broadens the nearby field between gusts.
            const float drift=wind*(fine?.35f:.61f)*(0.80f+.36f*gust);
            const float swirl=(fine?8.f:4.f)*std::sin(age*(fine?1.5f:2.2f)+phase*6.2831853f);
            const float dx=wx*drift*age-wy*swirl;
            const float dy=wy*drift*age+wx*swirl;
            const float x=x0+dx,y=y0+dy,z=start+vz*age;
            const sector_t *at=sectorAt(x,y);
            if(!at||at->ceilingpic!=skyflatnum||z<=floorZ(at)+2.f||
               z>=ceilZ(at)-2.f)continue;
            bool blocked=false;
            // Up to five conservative samples prevent wind transport through
            // indoor rooms (including a narrow roof along the swept path).
            for(int step=1;step<=5;++step) {
                const float u=float(step)/6.f;
                const sector_t *through=sectorAt(x0+dx*u,y0+dy*u);
                const float hz=start+vz*age*u;
                if(!through||through->ceilingpic!=skyflatnum||
                   hz<=floorZ(through)+2.f||hz>=ceilZ(through)-2.f) {
                    blocked=true;break;
                }
            }
            if(blocked)continue;
            const float dist=std::hypot(x-camera.eye[0],y-camera.eye[1]);
            if(dist<12.f||dist>reach)continue;
            const float fade=std::clamp(std::min({age*2.7f,(life-age)*2.7f,
                       (reach-dist)/80.f,(dist-12.f)/18.f}),0.f,1.f);
            if(fade<.025f)continue;
            const float light=std::clamp(lighting(at),.22f,1.1f);
            const float hue=hashUnit(gx,gy,own^0x78u);
            std::array<float,3> color=fine?
                std::array<float,3>{(.65f+.10f*hue)*(.75f+.25f*light),
                                    (.68f+.10f*hue)*(.75f+.25f*light),
                                    (.78f+.10f*hue)*(.75f+.25f*light)}:
                std::array<float,3>{(.72f+.13f*hue)*(.75f+.25f*light),
                                    (.83f+.10f*hue)*(.75f+.25f*light),
                                    (.98f+.02f*hue)*(.75f+.25f*light)};
            const float spatialDistance=std::hypot(dist,z-camera.eye[2]);
            const float fogAmount=doom_episode::deimosFogOpacity(spatialDistance,frostStrength);
            const std::array<float,3> frost={.43f,.46f,.56f};
            for(int c=0;c<3;++c)color[c]=color[c]*(1.f-fogAmount*.58f)+frost[c]*(fogAmount*.58f);
            const float alpha=fade*(fine?.43f:.72f)*(0.82f+.18f*storm)*
                (1.f-.48f*fogAmount);
            // Separate bright head and dimmer trailing shard make a short,
            // oblique gust streak without adding any new renderer primitives.
            pixelBlock(particleVertices,camera,x,y,z,
                       fine?.75f:.77f,fine?.85f:1.80f,color,
                       false,nullptr,false,nullptr,alpha);
            if(!fine) {
                // Tail stays close to the validated head; the full path to
                // the current head was already conservatively checked.
                const float trail=2.3f+2.4f*gust;
                const float tx=x-wx*trail,ty=y-wy*trail,tz=z+.55f;
                const sector_t *tail=sectorAt(tx,ty);
                if(tail&&tail->ceilingpic==skyflatnum&&
                   tz>floorZ(tail)+2.f&&tz<ceilZ(tail)-2.f)
                    pixelBlock(particleVertices,camera,tx,ty,tz,
                               .48f,.90f,color,false,nullptr,false,nullptr,alpha*.35f);
                ++crystals;
            } else ++dust;
        }
    }
}

// E1 — Starport dusk duststorm. Analytic world-cell billboards; dry, cosmetic,
// and bounded. A swept open-sky check rejects particles crossing an indoor
// sector. Near dust and larger gust flecks share the same moving wind field.
static void buildStarportAtmosphere(const Uniforms &camera) {
    if(camera.effects[2]!=0||levelSerial!=r_levelserial||seamCells.empty()||rainNow>rainfx::rainThreshold)return;
    constexpr float cell=35.f,reach=480.f;
    const int density=std::clamp(settings.episodeParticles,0,2);
    const int fineCap=doom_episode::sandBudget(density);
    const int gritCap=doom_episode::sandGustBudget(density);
    const float now=gameSeconds();
    const float windLength=std::hypot(rainWind[0],rainWind[1]);
    const float wx=windLength>1.f?rainWind[0]/windLength:1.f;
    const float wy=windLength>1.f?rainWind[1]/windLength:0.f;
    const float speed=std::clamp(windLength,95.f,275.f);
    const float intensity=std::clamp(starportDustNow,0.f,1.f);
    const uint32_t salt=weatherSeed^0x45f6a12du;
    const int cx=(int)std::floor(camera.eye[0]/cell);
    const int cy=(int)std::floor(camera.eye[1]/cell);
    int fine=0,grit=0;
    // Nearest rings first: no distant-field bias if the hard cap is reached.
    for(int ring=0;ring<=15&&(fine<fineCap||grit<gritCap);++ring)
    for(int gy=cy-ring;gy<=cy+ring&&(fine<fineCap||grit<gritCap);++gy)
    for(int gx=cx-ring;gx<=cx+ring&&(fine<fineCap||grit<gritCap);++gx) {
        if(std::max(std::abs(gx-cx),std::abs(gy-cy))!=ring)continue;
        const uint32_t seed=hash32(uint32_t(gx)*0x769d5bbdu^
                                    uint32_t(gy)*0x2bb4e31bu^salt);
        for(int type=0;type<2;++type) {
            const bool heavy=type!=0;
            if(heavy?grit>=gritCap:fine>=fineCap)continue;
            if(hashUnit(gx,gy,seed^(heavy?0x91ca13u:0x0dc4e7u))>
                (heavy?.20f+.08f*intensity:.66f+.24f*intensity))continue;
            const float life=heavy?2.5f:3.6f;
            const float phase=hashUnit(gx,gy,seed^0x541cc5u);
            const float clock=now+phase*life;
            const int cycle=(int)std::floor(clock/life);
            const float age=clock-float(cycle)*life;
            const uint32_t own=hash32(seed^uint32_t(cycle)*0x9e3779b9u);
            const float x0=(gx+.12f+.76f*hashUnit(gx,gy,own^0x1fu))*cell;
            const float y0=(gy+.12f+.76f*hashUnit(gx,gy,own^0x26u))*cell;
            const sector_t *origin=sectorAt(x0,y0);
            if(!origin||origin->ceilingpic!=skyflatnum)continue;
            const float floor=floorZ(origin),ceiling=ceilZ(origin);
            const float room=ceiling-floor;
            if(room<17.f)continue;
            const float start=floor+std::min(room-5.f,5.f+room*
                (.11f+.58f*hashUnit(gx,gy,own^0x45u)));
            const float velocity=heavy?-(4.f+7.f*hashUnit(gx,gy,own^0x35u)):
                -(1.5f+5.f*hashUnit(gx,gy,own^0x41u));
            const float travel=speed*(heavy?.65f:.42f)*age;
            const float eddy=(heavy?9.f:14.f)*
                (std::sin(age*(heavy?2.4f:1.9f)+phase*6.2831853f)-
                 std::sin(phase*6.2831853f));
            const float dx=wx*travel-wy*eddy;
            const float dy=wy*travel+wx*eddy;
            const float x=x0+dx,y=y0+dy,z=start+velocity*age;
            const sector_t *at=sectorAt(x,y);
            if(!at||at->ceilingpic!=skyflatnum||z<=floorZ(at)+2.f||
               z>=ceilZ(at)-2.f)continue;
            bool sheltered=false;
            for(int k=1;k<=5;++k) {
                const float u=float(k)/6.f;
                const sector_t *along=sectorAt(x0+dx*u,y0+dy*u);
                const float zz=start+velocity*age*u;
                if(!along||along->ceilingpic!=skyflatnum||
                   zz<=floorZ(along)+2.f||zz>=ceilZ(along)-2.f) {sheltered=true;break;}
            }
            if(sheltered)continue;
            const float dist=std::hypot(x-camera.eye[0],y-camera.eye[1]);
            if(dist<12.f||dist>reach)continue;
            const float fade=std::clamp(std::min({age*2.4f,(life-age)*2.4f,
                (reach-dist)/85.f,(dist-12.f)/20.f}),0.f,1.f);
            if(fade<.025f)continue;
            const float light=std::clamp(lighting(at),.26f,1.f);
            const float variation=hashUnit(gx,gy,own^0x73u);
            const auto tint=sandTint(variation,heavy,light);
            const float fog=1.f-std::exp(-std::max(dist-75.f,0.f)/430.f);
            const float alpha=fade*(heavy?.72f:.49f)*(.78f+.22f*intensity)*
                (1.f-.42f*fog);
            pixelBlock(particleVertices,camera,x,y,z,
                heavy?1.5f:.85f,heavy?1.4f:1.0f,tint,
                false,nullptr,false,nullptr,alpha);
            if(heavy)++grit;else ++fine;
        }
    }
}

// E2.2 — Burning City: textured Fluid smoke masks, soot and rare embers.
// Two alpha-masked quads per puff (NSHSF0 and NSHSA0), not rectangular
// pixelBlock tiers. Reuses the existing Fluid GPU image cache and effect
// pipeline, with no persistent actors, gameplay RNG, rain, or wetness.
// Maximum at High: 40 wisps + 56 ash = 96 quads.
// Renderer order: buildImpacts clears effectBatches BEFORE this function. 
static void buildBurningCityAtmosphere(const Uniforms &camera) {
    if(camera.effects[2]!=0||levelSerial!=r_levelserial||seamCells.empty()||rainNow>rainfx::rainThreshold)return;
    constexpr float cell=38.f,reach=490.f;
    const int density=std::clamp(settings.episodeParticles,0,2);
    const int smokeCap=doom_episode::citySmokeBudget(density);
    const int ashCap=doom_episode::cityAshBudget(density);
    const float now=gameSeconds();
    const float windLength=std::hypot(rainWind[0],rainWind[1]);
    const float wx=windLength>1.f?rainWind[0]/windLength:1.f;
    const float wy=windLength>1.f?rainWind[1]/windLength:0.f;
    const float intensity=std::clamp(citySmokeNow,0.f,1.f);
    const uint32_t salt=weatherSeed^0x4bb29f7du;
    const int cx=int(std::floor(camera.eye[0]/cell));
    const int cy=int(std::floor(camera.eye[1]/cell));
    int smoke=0,ash=0;
    for(int ring=0;ring<=15&&(smoke<smokeCap||ash<ashCap);++ring)
    for(int gy=cy-ring;gy<=cy+ring&&(smoke<smokeCap||ash<ashCap);++gy)
    for(int gx=cx-ring;gx<=cx+ring&&(smoke<smokeCap||ash<ashCap);++gx) {
        if(std::max(std::abs(gx-cx),std::abs(gy-cy))!=ring)continue;
        const uint32_t seed=hash32(uint32_t(gx)*0x6e8feb86u^
                                    uint32_t(gy)*0x49b1ca15u^salt);
        for(int kind=0;kind<2;++kind) {
            const bool soot=kind!=0;
            if(soot?ash>=ashCap:smoke>=smokeCap)continue;
            if(hashUnit(gx,gy,seed^(soot?0x71d13au:0xe54c3bu))>
               (soot?.48f:.34f+.10f*intensity))continue;
            const float life=soot?4.8f:6.3f;
            const float phase=hashUnit(gx,gy,seed^0x83a31du);
            const float clock=now+phase*life;
            const int cycle=int(std::floor(clock/life));
            const float age=clock-float(cycle)*life;
            const uint32_t own=hash32(seed^uint32_t(cycle)*0x9e3779b9u);
            const float x0=(gx+.12f+.76f*hashUnit(gx,gy,own^0x31u))*cell;
            const float y0=(gy+.12f+.76f*hashUnit(gx,gy,own^0x42u))*cell;
            const sector_t *origin=sectorAt(x0,y0);
            if(!origin||origin->ceilingpic!=skyflatnum)continue;
            const float floor=floorZ(origin),ceiling=ceilZ(origin);
            const float height=ceiling-floor;
            if(height<24.f)continue;
            const float start=floor+std::min(height-6.f,8.f+height*
                (.07f+.48f*hashUnit(gx,gy,own^0x53u)));
            const bool ember=soot&&hashUnit(gx,gy,own^0x64u)<.28f;
            const float rise=soot?(ember?7.f:-4.f):8.f+6.f*hashUnit(gx,gy,own^0x75u);
            const float drift=(soot?13.f:19.f)*age;
            const float swirl=(soot?5.f:11.f)*
                (std::sin(age*(soot?1.7f:.84f)+phase*6.2831853f)-
                 std::sin(phase*6.2831853f));
            const float dx=wx*drift-wy*swirl,dy=wy*drift+wx*swirl;
            const float x=x0+dx,y=y0+dy,z=start+rise*age;
            const sector_t *at=sectorAt(x,y);
            if(!at||at->ceilingpic!=skyflatnum||z<=floorZ(at)+2.f||
               z>=ceilZ(at)-2.f)continue;
            bool blocked=false;
            for(int k=1;k<=5;++k) {
                const float u=float(k)/6.f;
                const sector_t *through=sectorAt(x0+dx*u,y0+dy*u);
                const float zz=start+rise*age*u;
                if(!through||through->ceilingpic!=skyflatnum||
                   zz<=floorZ(through)+2.f||zz>=ceilZ(through)-2.f) {blocked=true;break;}
            }
            if(blocked)continue;
            const float dist=std::hypot(x-camera.eye[0],y-camera.eye[1]);
            const float near=soot?15.f:38.f;
            if(dist<near||dist>reach)continue;
            const float fade=std::clamp(std::min({age*1.4f,(life-age)*1.4f,
                (reach-dist)/90.f,(dist-near)/(soot?25.f:48.f)}),0.f,1.f);
            if(fade<.03f)continue;
            const float hue=hashUnit(gx,gy,own^0x86u);
            const float light=std::clamp(lighting(at),.20f,1.0f);
            if(!soot) {
                // Use the feathered Fluid mask (NSHSA0) for a thin wisp.
                const std::array<float,3> gray={
                    (.23f+.10f*hue)*(.75f+.25f*light),
                    (.215f+.085f*hue)*(.75f+.25f*light),
                    (.20f+.075f*hue)*(.75f+.25f*light)};
                const float opacity=fade*(.13f+.075f*intensity);
                // Clamp the textured quad to the local sky-sector clearance
                // rather than allowing the soft sprite to cross a low roof.
                const float clearance=std::min(z-floorZ(at),ceilZ(at)-z)-3.5f;
                const float height=std::min(clearance,
                    (3.4f+2.0f*hashUnit(gx,gy,own^0x29f17u))*(.84f+.035f*age));
                if(height>1.5f) {
                    const float radius=height*(1.72f+.32f*hue);
                    const float roll=(hashUnit(gx,gy,own^0x7d912u)-.5f)*.35f;
                    fluidWeatherSmoke(camera,x,y,z,radius,height,gray,opacity,roll,16);
                }
                ++smoke;
            } else {
                const std::array<float,3> color=ember?
                    std::array<float,3>{.87f+.10f*hue,.28f+.17f*hue,.05f+.07f*hue}:
                    std::array<float,3>{.23f+.08f*hue,.20f+.07f*hue,.18f+.05f*hue};
                pixelBlock(particleVertices,camera,x,y,z,ember?.55f:.75f,
                    ember?.80f:1.1f,color,false,nullptr,false,nullptr,
                    fade*(ember?.72f:.54f));
                ++ash;
            }
        }
    }
}

// E3 — Blood Hell: atmospheric *blood-colored* droplets plus cold embers.
// Free-falling droplets vanish at the floor. Surface runoff is rendered
// separately in buildRain using its own cosmetic reserve, never water
// moisture, combat blood decals, gameplay blood pools or damage code.
// Geometry <= 3*bloodRainBudget + bloodEmberBudget (392 at High).
static void buildBloodHellAtmosphere(const Uniforms &camera) {
    if(camera.effects[2]!=0||levelSerial!=r_levelserial||seamCells.empty())return;
    constexpr float cell=30.f,reach=455.f;
    const int density=std::clamp(settings.episodeParticles,0,2);
    const int dropCap=doom_episode::bloodRainBudget(density);
    const int emberCap=doom_episode::bloodEmberBudget(density);
    const float now=gameSeconds();
    const float speed=std::hypot(rainWind[0],rainWind[1]);
    const float wx=speed>1.f?rainWind[0]/speed:1.f;
    const float wy=speed>1.f?rainWind[1]/speed:0.f;
    const float intensity=std::clamp(bloodHellMistNow,0.f,1.f);
    const uint32_t salt=weatherSeed^0xbd19f8a3u;
    const int cx=int(std::floor(camera.eye[0]/cell));
    const int cy=int(std::floor(camera.eye[1]/cell));
    int drops=0,embers=0;
    for(int ring=0;ring<=16&&(drops<dropCap||embers<emberCap);++ring)
    for(int gy=cy-ring;gy<=cy+ring&&(drops<dropCap||embers<emberCap);++gy)
    for(int gx=cx-ring;gx<=cx+ring&&(drops<dropCap||embers<emberCap);++gx) {
        if(std::max(std::abs(gx-cx),std::abs(gy-cy))!=ring)continue;
        const uint32_t seed=hash32(uint32_t(gx)*0x17e9c1fbu^
                                    uint32_t(gy)*0x4cb29a37u^salt);
        for(int kind=0;kind<2;++kind) {
            const bool ember=kind!=0;
            if(ember?embers>=emberCap:drops>=dropCap)continue;
            if(hashUnit(gx,gy,seed^(ember?0x154u:0x276u))>
               (ember?.18f:.66f+.18f*intensity))continue;
            const float life=ember?4.2f:2.1f;
            const float phase=hashUnit(gx,gy,seed^0x4d1u);
            const float clock=now+phase*life;
            const int cycle=int(std::floor(clock/life));
            const float age=clock-float(cycle)*life;
            const uint32_t own=hash32(seed^uint32_t(cycle)*0x9e3779b9u);
            const float x0=(gx+.13f+.74f*hashUnit(gx,gy,own^0x386u))*cell;
            const float y0=(gy+.13f+.74f*hashUnit(gx,gy,own^0x497u))*cell;
            const sector_t *origin=sectorAt(x0,y0);
            if(!origin||origin->ceilingpic!=skyflatnum)continue;
            const float floor=floorZ(origin),ceiling=ceilZ(origin);
            const float height=ceiling-floor;
            if(height<25.f)continue;
            const float start=floor+std::min(height-5.f,10.f+height*
                (.30f+.56f*hashUnit(gx,gy,own^0x508u)));
            const float vz=ember?5.f+7.f*hashUnit(gx,gy,own^0x619u):
                -(100.f+70.f*hashUnit(gx,gy,own^0x72au));
            const float drift=(ember?15.f:17.f)*age;
            const float swirl=3.4f*(std::sin(age*1.7f+phase*6.2831853f)-
                                     std::sin(phase*6.2831853f));
            const float dx=wx*drift-wy*swirl,dy=wy*drift+wx*swirl;
            const float x=x0+dx,y=y0+dy,z=start+vz*age;
            const sector_t *at=sectorAt(x,y);
            if(!at||at->ceilingpic!=skyflatnum||z<=floorZ(at)+1.f||
               z>=ceilZ(at)-2.f)continue;
            bool sheltered=false;
            for(int k=1;k<=5;++k) {
                const float u=float(k)/6.f;
                const sector_t *through=sectorAt(x0+dx*u,y0+dy*u);
                const float zz=start+vz*age*u;
                if(!through||through->ceilingpic!=skyflatnum||
                   zz<=floorZ(through)+1.f||zz>=ceilZ(through)-2.f) {sheltered=true;break;}
            }
            if(sheltered)continue;
            const float dist=std::hypot(x-camera.eye[0],y-camera.eye[1]);
            if(dist<11.f||dist>reach)continue;
            const float fade=std::clamp(std::min({age*2.2f,(life-age)*2.2f,
                (reach-dist)/80.f,(dist-11.f)/19.f}),0.f,1.f);
            if(fade<.03f)continue;
            const float light=std::clamp(lighting(at),.23f,1.f);
            const float variation=hashUnit(gx,gy,own^0x83bu);
            if(ember) {
                const std::array<float,3> color={.83f+.15f*variation,
                    .18f+.13f*variation,.07f+.045f*variation};
                pixelBlock(particleVertices,camera,x,y,z,.44f,.72f,color,
                    false,nullptr,false,nullptr,fade*.70f);
                ++embers;
            } else {
                // Dark crimson drips, two short separated segments.
                std::array<float,3> red={(.43f+.22f*variation)*light,
                    (.055f+.07f*variation)*light,
                    (.060f+.065f*variation)*light};
                const float gain=1.f+.65f*eclipseRainAmount(*at,x,y,z,true);
                for(float &channel:red)channel=std::min(1.f,channel*gain);
                pixelBlock(particleVertices,camera,x,y,z,.73f,2.9f,red,
                    false,nullptr,false,nullptr,fade*.86f);
                pixelBlock(particleVertices,camera,x-wx*.75f,y-wy*.75f,z+2.f,
                    .48f,1.8f,red,false,nullptr,false,nullptr,fade*.43f);
                // Tiny transient droplet break-up at ground level, not a decal.
                if(z-floorZ(at)<10.f)
                    pixelBlock(particleVertices,camera,x,y,floorZ(at)+1.1f,
                        1.25f,.55f,red,false,nullptr,false,nullptr,fade*.42f);
                ++drops;
            }
        }
    }
}

namespace {
void drawInfernoParticle(const Uniforms &camera,const doom_episode::inferno::Point &p,
                         float width,float height,float roll,float skew,
                         const std::array<float,3> &color,float alpha) {
    const float c=std::cos(roll),s=std::sin(roll);
    auto vertex=[&](float u,float v) {
        const float x=c*u-s*v,y=s*u+c*v;
        Vertex out={p.x+camera.right[0]*x+camera.up[0]*y,
                    p.y+camera.right[1]*x+camera.up[1]*y,
                    p.z+camera.right[2]*x+camera.up[2]*y,0,0,alpha,0};
        out.red=color[0];out.green=color[1];out.blue=color[2];
        return out;
    };
    quad(particleVertices,vertex(-width,-.34f*height),
         vertex(skew*width,height),vertex(width,.22f*height),
         vertex(-.36f*width,-height));
}

void buildInfernoAtmosphere(const Uniforms &camera) {
    namespace inferno=doom_episode::inferno;
    constexpr float cell=32.f,nearLimit=18.f;
    const int density=std::clamp(settings.episodeParticles,0,2);
    std::array<std::array<int,3>,2> remaining={
        inferno::layerBudgets(doom_episode::ashBudget(density)),
        inferno::layerBudgets(doom_episode::emberBudget(density))};
    const float now=gameSeconds();
    float wx,wy;
    visualRainHeading(wx,wy);
    const uint32_t salt=weatherSeed^0x4a71f2e9u;
    const auto wind=inferno::wind(salt);
    const float windNow=wind.travel(now);
    const float windRoll=std::atan2(wx*camera.up[0]+wy*camera.up[1]-.18f*camera.up[2],
        wx*camera.right[0]+wy*camera.right[1]-.18f*camera.right[2]);
    // Search a fixed world grid centered upwind, so advected flakes can
    // enter the view from behind the unshifted camera range.
    const int cx=int(std::floor((camera.eye[0]-wx*66.f)/cell));
    const int cy=int(std::floor((camera.eye[1]-wy*66.f)/cell));
    auto skyCell=[](int x,int y,float entry,float exit) {
        if(x<0||y<0||x>=mapWidth||y>=mapHeight)return false;
        const int own=seamCells[size_t(y)*mapWidth+x].own;
        if(own==noSector||sectors[own].ceilingpic!=skyflatnum)return false;
        const sector_t *sector=&sectors[own];
        return std::min(entry,exit)>floorZ(sector)+2.f&&std::max(entry,exit)<ceilZ(sector)-2.f;
    };
    auto visit=[&](int gx,int gy) {
        const uint32_t seed=hash32(uint32_t(gx)*0x632be59bu^
                                   uint32_t(gy)*0x85157af5u^salt);
        constexpr float ashChance[]={.48f,.72f,.96f};
        constexpr float emberChance[]={.13f,.23f,.36f};
        for(int kind=0;kind<2;++kind) {
            const bool ember=kind==1;
            auto &budget=remaining[kind];
            if(budget[0]+budget[1]+budget[2]==0)continue;
            auto sample=[&](uint32_t s) {return hashUnit(gx,gy,seed^s);};
            if(sample(ember?0x874c13u:0x96e72bu)>(ember?emberChance[density]:ashChance[density]))continue;
            const bool fragment=!ember&&sample(0x54713u)<.26f;
            const float life=(ember?1.8f:fragment?1.55f:1.12f)+.75f*sample(0x95117u+kind);
            const float clock=now+sample(0x1c74d35bu+kind)*life;
            const int cycle=int(std::floor(clock/life));
            const float age=clock-cycle*life;
            const float envelope=std::clamp(std::min(age,life-age)*3.6f,0.f,1.f);
            if(envelope<.04f)continue;
            const uint32_t own=hash32(seed^uint32_t(cycle)*0x9e3779b9u^uint32_t(kind)*0x2ba715u);
            auto vary=[&](uint32_t s) {return hashUnit(gx,gy,own^s);};
            const float x0=(gx+.08f+.84f*vary(0x18u))*cell;
            const float y0=(gy+.08f+.84f*vary(0x29u))*cell;
            const sector_t *origin=sectorAt(x0,y0);
            if(!origin||origin->ceilingpic!=skyflatnum)continue;
            const float floor=floorZ(origin),height=ceilZ(origin)-floor;
            if(height<16.f)continue;
            const float z0=floor+4.f+(height-8.f)*(.14f+.72f*vary(0x4bu));
            const float speed=(ember?14.f:fragment?21.f:34.f)+19.f*vary(0x6du);
            const float kick=(ember?68.f:fragment?45.f:88.f)*(.62f+.38f*vary(0x75u));
            const float vertical=(ember?4.f:fragment?-12.f:-7.f)+9.f*vary(0x5cu);
            const float phase=2.f*float(doomPi)*vary(0x2f1u);
            const float spin=(ember?4.1f:fragment?2.6f:5.3f)*(0.72f+.56f*vary(0xa21u));
            const float curl=ember?4.f:fragment?3.4f:2.2f;
            const float windAtBirth=wind.travel(now-age);
            const float sinStart=std::sin(phase),cosStart=std::cos(phase);
            auto position=[&](float t,float gustTravel) {
                const float along=speed*t+kick*(gustTravel-windAtBirth);
                const float across=curl*(std::sin(phase+spin*t)-sinStart);
                const float lift=(curl*.64f)*(std::cos(phase+spin*t)-cosStart);
                return inferno::Point{x0+wx*along-wy*across,y0+wy*along+wx*across,z0+vertical*t+lift};
            };
            const auto p=position(age,windNow);
            const float dx=p.x-camera.eye[0],dy=p.y-camera.eye[1],dz=p.z-camera.eye[2];
            const float distanceSq=dx*dx+dy*dy;
            if(distanceSq<nearLimit*nearLimit||distanceSq>inferno::reach*inferno::reach)continue;
            const float distance=std::sqrt(distanceSq);
            const int layer=inferno::layer(distance);
            if(budget[layer]<=0)continue;
            const float depth=dx*camera.forward[0]+dy*camera.forward[1]+dz*camera.forward[2];
            const float side=dx*camera.right[0]+dy*camera.right[1]+dz*camera.right[2];
            const float up=dx*camera.up[0]+dy*camera.up[1]+dz*camera.up[2];
            if(depth<8.f||std::abs(side)*camera.projection[0]>depth+5.f||
               std::abs(up)*camera.projection[1]>depth+5.f)continue;
            const sector_t *at=sectorAt(p.x,p.y);
            if(!at||at->ceilingpic!=skyflatnum||p.z<=floorZ(at)+2.f||p.z>=ceilZ(at)-2.f)continue;
            // Several short chords follow the curved path closely. Every grid
            // cell along each chord must be outdoors at the crossing height.
            inferno::Point previous{x0,y0,z0};
            const int segments=std::clamp(int(std::ceil(age*spin/1.65f)),1,9);
            bool exposed=true;
            for(int n=1;n<=segments&&exposed;++n) {
                const float t=age*n/segments;
                const auto next=n==segments?p:position(t,wind.travel(now-age+t));
                exposed=inferno::skyChord(previous,next,mapOrigin[0],mapOrigin[1],mapCell,skyCell);
                previous=next;
            }
            if(!exposed)continue;
            const float fade=envelope*std::clamp(std::min((distance-nearLimit)/37.f,
                (inferno::reach-distance)/86.f),0.f,1.f);
            const float hue=vary(0x7eu);
            const float flicker=.5f+.5f*std::sin(phase+age*(12.f+8.f*hue));
            const float heat=ember?std::clamp((flicker-.53f)*2.13f,0.f,1.f)*(.42f+.58f*hue):0.f;
            const float light=std::clamp(lighting(at),.24f,1.05f);
            const float ashShade=(.14f+.33f*hue)*(.66f+.34f*light);
            const std::array<float,3> color=ember?
                std::array<float,3>{.77f+.23f*heat,.14f+.66f*heat,.028f+.27f*heat}:
                std::array<float,3>{ashShade,ashShade*.98f,ashShade*.96f};
            // Modest distance compensation keeps the middle and far layers
            // visible at the engine's lowest internal render scales.
            const float sizeBias=1.f+.63f*std::clamp((depth-75.f)/300.f,0.f,1.f);
            const float size=((ember?.79f:fragment?1.36f:.78f)+
                vary(0xe15u)*(fragment?1.05f:.64f))*sizeBias;
            const float tumble=phase+age*spin;
            const float roll=fragment?tumble:windRoll+.65f*std::sin(tumble);
            const float width=size*(fragment?.40f+.6f*std::abs(std::cos(tumble)):ember?1.f:1.75f);
            const float alpha=fade*(ember?.46f+.46f*flicker:fragment?.54f+.23f*hue:.44f+.25f*hue);
            drawInfernoParticle(camera,p,std::min(width,.048f*depth),
                std::min(size*(fragment?.84f:.54f),.035f*depth),roll,.44f-hue,color,alpha);
            --budget[layer];
        }
    };
    visit(cx,cy);
    for(int ring=1;ring<=16;++ring)for(int i=-ring;i<ring;++i) {
        visit(cx+i,cy-ring);
        visit(cx+ring,cy+i);
        visit(cx-i,cy+ring);
        visit(cx-ring,cy-i);
    }
}
}

void buildEpisodeAtmosphere(const Uniforms &camera) {
    if(episodeAtmosphereNow==int(doom_episode::Profile::Starport)) {
        buildStarportAtmosphere(camera);return;
    }
    if(episodeAtmosphereNow==int(doom_episode::Profile::BurningCity)) {
        buildBurningCityAtmosphere(camera);return;
    }
    if(episodeAtmosphereNow==int(doom_episode::Profile::BloodHell)) {
        buildBloodHellAtmosphere(camera);return;
    }
    if(episodeAtmosphereNow==int(doom_episode::Profile::Deimos)) {
        buildDeimosAtmosphere(camera);return;
    }
    if(episodeAtmosphereNow!=int(doom_episode::Profile::Inferno)||
       camera.effects[2]!=0||levelSerial!=r_levelserial||seamCells.empty())return;
    buildInfernoAtmosphere(camera);
}

namespace {
constexpr std::array<float,3> hellfireRed{.91f,.12f,.025f};
constexpr std::array<float,3> hellfireOrange{1.f,.39f,.056f};
constexpr std::array<float,3> hellfireGold{1.f,.86f,.36f};

void drawGroundFire(const Uniforms &camera,float x,float y,float ground,float age,
                    float fade,std::uint32_t seed,float widthScale,float heightScale) {
    for(int i=0;i<6;++i) {
        const float phase=2.f*float(doomPi)*hashUnit(i,0,seed);
        const float px=x+12.f*widthScale*std::cos(phase);
        const float py=y+12.f*widthScale*std::sin(phase);
        const float flicker=.65f+.35f*std::sin(age*(9.f+i)+phase);
        const float height=(5.f+4.f*hashUnit(i,1,seed))*(.6f+.4f*fade)*heightScale;
        drawHellfireGlow(camera,{px,py,ground+.5f},8.f*widthScale,5.f*widthScale,
            phase,hellfireRed,.73f*fade,true,true);
        drawHellfireGlow(camera,{px,py,ground+height},4.f*widthScale,height,
            .3f*std::sin(age*7.f+phase),hellfireOrange,fade*flicker,false);
        drawHellfireGlow(camera,{px,py,ground+height*.55f},2.f*widthScale,height*.55f,
            0.f,hellfireGold,.75f*fade*flicker,true);
    }
}

void drawFireEmbers(const Uniforms &camera,float x,float y,float ground,float height,
                   float seconds,float fade,std::uint32_t seed,int count=doom_strike::fireEmberMotes,
                   float windDrift=0.f) {
    for(int n=0;n<count;++n) {
        const float offset=doom_strike::unit(seed+std::uint32_t(n)*0x7feb352du);
        const float t=std::fmod(seconds*(.29f+.045f*(n%4))+offset,1.f);
        const float a=6.2831853f*doom_strike::unit(seed^
            (std::uint32_t(n)*0x846ca68bu))+.55f*seconds;
        const float radius=2.5f+13.f*t;
        const std::array<float,3> ember=n%3==0?
            std::array<float,3>{1.f,.60f,.20f}:
            std::array<float,3>{.88f,.28f,.065f};
        pixelBlock(particleVertices,camera,x+radius*std::cos(a)+rainWind[0]*t*windDrift,
                   y+radius*std::sin(a)+rainWind[1]*t*windDrift,
                   ground+5.f+height*(.15f+.95f*t),.38f,.60f,ember,
                   false,nullptr,false,nullptr,.73f*fade*(1.f-t));
    }
}
}

void drawCorpseReactionPlume(const Uniforms &camera,float x,float y,float z,float seconds,
                             float fade,uint32_t seed,bool burning) {
    if(burning) {
        drawGroundFire(camera,x,y,z,seconds,fade,seed,.48f,.72f);
        drawFireEmbers(camera,x,y,z,6.f,seconds,fade*.5f,seed);
    }
    const std::array<float,3> tint=burning?std::array<float,3>{.31f,.26f,.23f}:
        std::array<float,3>{.42f,.48f,.30f};
    for(int i=0;i<4;++i) {
        const float age=std::fmod(seconds*(burning?.67f:.82f)+i*.25f+hashUnit(0,7,seed),1.f);
        const float angle=hashUnit(i,1,seed)*2.f*float(doomPi);
        const float drift=2.f+age*(burning?11.f:8.f);
        const float opacity=std::min(1.f,age*8.f)*(1.f-age)*(.23f+.37f*fade);
        fluidWeatherSmoke(camera,x+drift*std::cos(angle),y+drift*std::sin(angle),
            z+4.f+age*(burning?34.f:24.f),4.f+7.f*age,5.f+9.f*age,tint,
            opacity,(angle-float(doomPi))*.26f+age*.45f,burning?13:16);
    }
}

// D3.2: both vanilla dead-tree sprites, prioritized close thunder, and
// bounded embers. The 20% ignition decision remains deterministic, and
// a finished fire leaves a cached charcoal-colored tree sprite.
namespace {
void treeBoltSegment(const Uniforms &camera,lab::Vec a,lab::Vec b,float radius,
                     const std::array<float,3> &color,float alpha) {
    auto vertex=[&](lab::Vec p,float side) {
        Vertex v={p.x+side*radius*camera.right[0],p.y+side*radius*camera.right[1],
                  p.z,0,0,alpha,0};
        v.red=color[0];v.green=color[1];v.blue=color[2];
        return v;
    };
    quad(particleVertices,vertex(a,-1.f),vertex(a,1.f),vertex(b,1.f),vertex(b,-1.f));
}
}

void extendTreeStrikeSky(std::vector<float> &skyTop) {
    const int owner=localStrike.sector;
    if(weatherLevelSerial!=r_levelserial||!settings.stormMode||
       !(localStrike.corpse?corpseStrikeEnabled():settings.infernoTreeStrikes)||
       !settings.episodeLightning||!settings.stormBolts||
       owner<0||owner>=numsectors||sectors[owner].ceilingpic!=skyflatnum||
       !doom_strike::strikeVisual(leveltime-localStrike.born).main)return;
    // The renderer already raises sky-only planes above tall decorations.
    // Extend this one column if the ordinary plane would cut off the descent.
    float &top=skyTop[owner];
    top=std::max(top,std::min(top+64.f,localStrike.crownZ+58.f));
}

void buildInfernoTreeStrikes(const Uniforms &camera,const std::vector<float> &skyTop) {
    if((episodeLightningProfileNow!=int(doom_episode::Profile::Inferno)&&
        episodeLightningProfileNow!=int(doom_episode::Profile::BloodHell))||
       !(settings.infernoTreeStrikes||corpseStrikeEnabled())||!settings.episodeLightning||!settings.stormBolts||
       !settings.stormMode||camera.effects[2]!=0||levelSerial!=r_levelserial||
       weatherLevelSerial!=r_levelserial)return;
    if(localStrike.born>=0&&(localStrike.corpse?corpseStrikeEnabled():settings.infernoTreeStrikes)&&
       std::hypot(camera.eye[0]-localStrike.x,camera.eye[1]-localStrike.y)
        <=doom_strike::maxTargetDistance+100.f) {
        const int age=leveltime-localStrike.born;
        const auto visual=doom_strike::strikeVisual(age);
        const int contactAge=leveltime-localStrike.impactTic;
        const float fade=localStrike.impactProcessed?doom_strike::impactFade(contactAge):0.f;
        const float crown=localStrike.crownZ,ground=localStrike.ground;
        const int owner=localStrike.sector;
        const float origin=std::min(localStrike.skyZ,skyTop[owner]-.55f);
        const auto seed=localStrike.seed;
        const bool blood=episodeLightningProfileNow==int(doom_episode::Profile::BloodHell);
        const std::array<float,3> outer=blood?std::array<float,3>{.96f,.065f,.22f}:
                                              std::array<float,3>{.96f,.20f,.07f};
        const std::array<float,3> core=blood?std::array<float,3>{1.f,.63f,.72f}:
                                             std::array<float,3>{1.f,.83f,.63f};
        const float flashLimit=settings.stormStrongFlashes?1.f:.24f;
        // Match the sprite's horizontal basis only at contact. A small offset
        // toward the view avoids fighting the sprite for the same depth.
        const float contactX=localStrike.x+camera.right[0]*localStrike.crownOffset-camera.forward[0]*.30f;
        const float contactY=localStrike.y+camera.right[1]*localStrike.crownOffset-camera.forward[1]*.30f;
        constexpr int trunkSegments=8,skySegments=doom_strike::boltSegments-trunkSegments;
        if(visual.main>0.f&&origin>crown+.25f) {
            const float height=origin-crown;
            const float zigScale=std::min(1.f,height/84.f);
            auto boltNode=[&](int n) {
                const float u=float(n)/skySegments;
                float dx=doom_strike::lateral(n,skySegments,seed)*zigScale;
                float dy=doom_strike::lateral(n,skySegments,seed^0xb941d15fu)*zigScale;
                if(n>0&&n<skySegments&&preciseWeatherSector(localStrike.x+dx,localStrike.y+dy)!=&sectors[owner])
                    dx=dy=0.f;
                if(n==skySegments)return lab::Vec{contactX,contactY,crown};
                return lab::Vec{localStrike.x+dx,localStrike.y+dy,origin-height*u};
            };
            const float light=std::min(visual.main,flashLimit);
            const float reach=visual.descent*skySegments;
            lab::Vec a=boltNode(0);
            for(int i=0;i<skySegments&&float(i)<reach;++i) {
                lab::Vec b=boltNode(i+1);
                const float t=std::min(1.f,reach-i);
                b={stormInterpolate(a.x,b.x,t),stormInterpolate(a.y,b.y,t),stormInterpolate(a.z,b.z,t)};
                treeBoltSegment(camera,a,b,1.7f,outer,.54f*light);
                treeBoltSegment(camera,a,b,.66f,core,.94f*light);
                a=b;
            }
            for(int fork=0;fork<2;++fork) {
                const int from=skySegments*(fork+1)/4;
                if(reach<from)continue;
                const auto start=boltNode(from);
                a=start;
                for(int i=1;i<=doom_strike::branchSegments;++i) {
                    const float u=float(i)/doom_strike::branchSegments;
                    const float spread=(fork?1.f:-1.f)*u*22.f*zigScale;
                    const lab::Vec b={start.x+spread,start.y+u*8.f*zigScale,start.z-height*.19f*u};
                    if(preciseWeatherSector(b.x,b.y)!=&sectors[owner])break;
                    treeBoltSegment(camera,a,b,.55f,core,.73f*light*(1.f-.67f*u));
                    a=b;
                }
            }
        }
        if(!localStrike.corpse&&localStrike.impactProcessed&&visual.trunk>0.f) {
            lab::Vec a={contactX,contactY,crown};
            const float reach=visual.trunkProgress*trunkSegments;
            for(int i=0;i<trunkSegments&&float(i)<reach;++i) {
                const float u=float(i+1)/trunkSegments;
                const float dx=doom_strike::lateral(i+1,trunkSegments,seed^0xfa21u)*.38f;
                const lab::Vec b={
                    stormInterpolate(contactX,localStrike.x-camera.forward[0]*.55f,u)+camera.right[0]*dx,
                    stormInterpolate(contactY,localStrike.y-camera.forward[1]*.55f,u)+camera.right[1]*dx,
                    stormInterpolate(crown,ground+2.f,u)};
                const float t=std::min(1.f,reach-i);
                const lab::Vec tip={stormInterpolate(a.x,b.x,t),stormInterpolate(a.y,b.y,t),stormInterpolate(a.z,b.z,t)};
                treeBoltSegment(camera,a,tip,.52f,{1.f,.46f,.14f},
                                .82f*std::min(visual.trunk,flashLimit));
                a=b;
            }
        }
        if(fade>0.f) {
            const float impact=std::min(visual.impact,flashLimit);
            if(impact>0.f)
                pixelBlock(particleVertices,camera,contactX,contactY,crown,8.f,.75f,
                           core,false,nullptr,false,nullptr,.52f*impact);
            const float seconds=float(contactAge)/TICRATE;
            for(int n=0;n<doom_strike::emberCount;++n) {
                const float angle=6.28318530718f*doom_strike::unit(seed+std::uint32_t(n)*0x9e3779b9u);
                const float travel=seconds*(12.f+24.f*doom_strike::unit(seed^(std::uint32_t(n)*0x5a821b9du)));
                const float z=crown+seconds*(9.f+18.f*doom_strike::unit(seed+std::uint32_t(n)*0x3c6ef372u))
                    -22.f*seconds*seconds;
                const std::array<float,3> tint=n%3==0?std::array<float,3>{1.f,.56f,.13f}:
                                                       std::array<float,3>{.84f,.20f,.035f};
                pixelBlock(particleVertices,camera,contactX+std::cos(angle)*travel,
                    contactY+std::sin(angle)*travel,z,.62f,1.f,tint,false,nullptr,false,nullptr,
                    .72f*fade*flashLimit);
            }
        }
    }
    // Up to four independent fires. Billboards never affect actor health,
    // map geometry or sound; each fire expires after 24 simulation seconds.
    if(!settings.infernoTreeStrikes)return;
    for(const BurningTree &fire:treeFires) {
        if(!doom_strike::fireActive(fire.born,leveltime))continue;
        if(std::hypot(camera.eye[0]-fire.x,camera.eye[1]-fire.y)>
           doom_strike::maxTargetDistance+100.f)continue;
        const float seconds=float(leveltime-fire.born)/float(TICRATE);
        const float fade=doom_strike::fireFade(fire.born,leveltime);
        if(settings.stormPixelFire) {
            const auto visual=doom_pixel_fx::fireVisual(leveltime-fire.born,TICRATE);
            const float clock=seconds+renderFraction/TICRATE;
            const float section=std::max(4.f,fire.crownZ-fire.ground);
            const std::array<float,3> flame={1.f,.37f,.065f};
            if(visual.flame>0.f)for(int n=0;n<5;++n) {
                const float seed=doom_strike::unit(fire.seed+std::uint32_t(n)*0x42ca37u);
                const float t=std::fmod(clock*(1.4f+.2f*n)+seed,1.f);
                const float across=(seed-.5f)*9.f;
                const float z=fire.ground+std::min(20.f,section*.38f)*(0.46f+t*.75f);
                pixelBlock(particleVertices,camera,
                    fire.x+camera.right[0]*across-camera.forward[0]*.75f,
                    fire.y+camera.right[1]*across-camera.forward[1]*.75f,
                    z,1.4f,2.8f+(1.f-t)*2.4f,flame,false,nullptr,false,nullptr,
                    visual.flame*(1.f-t)*.82f);
            }
            drawFireEmbers(camera,fire.x,fire.y,fire.ground,std::min(fire.height,section),
                           clock,visual.ember,fire.seed,8,.10f);
            for(int n=0;n<3;++n) {
                const float t=std::fmod(clock*.55f+doom_strike::unit(fire.seed+n*0x10a4fu),1.f);
                const float z=fire.ground+std::min(12.f,section*.40f)+t*34.f;
                if(z>=skyTop[fire.sector]||visual.smoke<=0.f)continue;
                fluidWeatherSmoke(camera,fire.x+rainWind[0]*(t*.12f),
                    fire.y+rainWind[1]*(t*.12f),z,2.f+t*3.f,3.f+t*4.f,
                    {.17f,.14f,.13f},visual.smoke*(1.f-t)*.28f,t-.5f,16);
            }
            continue;
        }
        if(episodeLightningProfileNow==int(doom_episode::Profile::Inferno)) {
            if(fire.sector>=0&&fire.sector<numsectors) {
                const float headroom=ceilZ(&sectors[fire.sector])-fire.ground;
                if(headroom>4.f) {
                    const bool small=fire.type==MT_MISC40;
                    const float heightScale=std::min(fire.height*(small?1.6f:1.8f),
                        headroom*.90f)/18.f;
                    drawGroundFire(camera,fire.x,fire.y,fire.ground,seconds+renderFraction/TICRATE,
                        fade,fire.seed,small?1.30f:1.80f,heightScale);
                }
            }
        } else {
            const float flicker=.75f+.25f*std::sin(seconds*9.0f+
                6.2831853f*doom_strike::unit(fire.seed));
            for(int n=0;n<doom_strike::flameStrands;++n) {
                const float seedPhase=6.2831853f*doom_strike::unit(fire.seed+
                    std::uint32_t(n)*0x32c91u);
                const float phase=seedPhase+seconds*(2.2f+.15f*n);
                const float radius=3.5f+2.f*doom_strike::unit(fire.seed^
                    std::uint32_t(n)*0x3a1c15u);
                const float x=fire.x+radius*std::cos(phase);
                const float y=fire.y+radius*std::sin(phase);
                const float height=fire.height*(.30f+.55f*doom_strike::unit(
                    fire.seed+std::uint32_t(n)*0x76d45u));
                const float z=fire.ground+12.f+height*.52f+
                    3.4f*std::sin(seconds*6.8f+seedPhase);
                const std::array<float,3> red={.96f,.19f,.035f};
                const std::array<float,3> orange={1.f,.49f,.095f};
                pixelBlock(particleVertices,camera,x,y,z,3.f,height*.80f,
                           red,false,nullptr,false,nullptr,.46f*fade*flicker);
                pixelBlock(particleVertices,camera,x,y,z,1.45f,height*.57f,
                           orange,false,nullptr,false,nullptr,.72f*fade*flicker);
            }
        }
        for(int n=0;n<doom_strike::flameSparks;++n) {
            const float phase=6.2831853f*doom_strike::unit(fire.seed+
                std::uint32_t(n)*0x6ac17u);
            const float t=std::fmod(seconds*(.7f+.1f*n)+
                doom_strike::unit(fire.seed^std::uint32_t(n)*0x1649b5u),1.f);
            const float x=fire.x+(3.f+9.f*t)*std::cos(phase);
            const float y=fire.y+(3.f+9.f*t)*std::sin(phase);
            const float z=fire.ground+12.f+fire.height*(.3f+.9f*t);
            const std::array<float,3> gold={1.f,.66f,.19f};
            pixelBlock(particleVertices,camera,x,y,z,.57f,.90f,gold,
                       false,nullptr,false,nullptr,.65f*fade*(1.f-t));
        }
        drawFireEmbers(camera,fire.x,fire.y,fire.ground,fire.height,seconds,fade,fire.seed);
    }
}
namespace {
bool hellfireVisible(const Uniforms &camera) {
    return gamestate==GS_LEVEL&&camera.effects[2]==0&&r_levelserial==fallingHellfire.level&&
        (fallingHellfire.fall.start>=0||fallingHellfire.fires[0].start>=0||
         fallingHellfire.fires[1].start>=0)&&hellfire::enabled(episodeProfile(),settings.accelerated);
}
float hellfireTic() {return fallingHellfire.last+renderFraction;}
lab::Vec hellfirePosition(const hellfire::Site &site,float progress) {
    const float u=1.f-progress;
    const float height=std::min(260.f,site.ceiling-site.floor-32.f);
    return {site.x+site.driftX*u,site.y+site.driftY*u,site.floor+9.f+(height-9.f)*u};
}
float impactFlare(float age) {return std::max(0.f,1.f-age*6.f);}
}

void collectHellfireLights(const Uniforms &camera) {
    if(!hellfireVisible(camera))return;
    const auto &fall=fallingHellfire.fall;
    const float tic=hellfireTic();
    if(fall.start>=0) {
        const auto at=hellfirePosition(fall.site,std::clamp((tic-fall.start)/TICRATE,0.f,1.f));
        appendLight(at.x,at.y,at.z,82.f,.26f,hellfireOrange,nullptr,.75f);
    }
    for(const auto &fire:fallingHellfire.fires)if(fire.start>=0) {
        const float age=(tic-fire.start)/TICRATE;
        const float flare=impactFlare(age)*(settings.stormStrongFlashes?.62f:.24f);
        const float flicker=.16f+.04f*std::sin(age*13.f);
        const auto &site=fire.site;
        appendLight(site.x,site.y,site.floor+12.f,64.f+24.f*flare,
            flare+flicker*hellfire::fireFade(fire,tic,TICRATE),hellfireOrange,nullptr,.75f);
    }
}

void buildHellfire(const Uniforms &camera) {
    if(!hellfireVisible(camera))return;
    const float tic=hellfireTic();
    const auto &fall=fallingHellfire.fall;
    auto spark=[&](lab::Vec at,float width,float stretch,const std::array<float,3> &color,float alpha) {
        pixelBlock(particleVertices,camera,at.x,at.y,at.z,width,stretch,
                   color,false,nullptr,false,nullptr,alpha);
    };
    if(fall.start>=0) {
        const auto &site=fall.site;
        const float age=std::clamp((tic-fall.start)/TICRATE,0.f,1.f);
        const auto at=hellfirePosition(site,age);
        for(int i=0;i<16;++i) {
            const float lag=(i+1)*.024f;
            if(lag>age)break;
            auto ember=hellfirePosition(site,age-lag);
            const float phase=2.f*float(doomPi)*hashUnit(i,0,site.seed);
            ember.x+=std::cos(phase)*(2.f+28.f*lag);
            ember.y+=std::sin(phase)*(2.f+28.f*lag);
            spark(ember,1.7f,2.5f,i%3?hellfireGold:hellfireOrange,.94f*(1.f-2.f*lag));
        }
        drawHellfireGlow(camera,at,11.f,16.f,.24f,hellfireRed,.28f,true);
        for(int i=0;i<5;++i) {
            const float phase=2.f*float(doomPi)*hashUnit(i,2,site.seed)+age*(9.f+i);
            const lab::Vec tongue{at.x+5.f*std::cos(phase),at.y+5.f*std::sin(phase),
                at.z+3.f*i};
            drawHellfireGlow(camera,tongue,3.2f+i*.5f,8.f+i,-.48f*std::sin(phase),
                i%2?hellfireOrange:hellfireRed,.74f,false);
        }
        drawHellfireGlow(camera,at,4.5f,8.f,.38f,hellfireGold,.95f,true);
    }
    for(const auto &fire:fallingHellfire.fires) {
        if(fire.start<0)continue;
        const auto &site=fire.site;
        const float age=(tic-fire.start)/TICRATE;
        const float fade=hellfire::fireFade(fire,tic,TICRATE);
        drawFireEmbers(camera,site.x,site.y,site.floor,13.f,age,fade,site.seed);
        const float flare=impactFlare(age)*(settings.stormStrongFlashes?1.f:.5f);
        if(flare>0.f)drawHellfireGlow(camera,{site.x,site.y,site.floor+8.f},
            22.f,13.f,0.f,hellfireGold,.84f*flare,true);
        drawGroundFire(camera,site.x,site.y,site.floor,age,fade,site.seed,1.f,1.f);
        if(age<1.05f)for(int i=0;i<6;++i) {
            const float phase=2.f*float(doomPi)*hashUnit(i,0,site.seed);
            const float spread=4.f+age*7.f;
            fluidWeatherSmoke(camera,site.x+spread*std::cos(phase),
                site.y+spread*std::sin(phase),site.floor+6.f+age*(16.f+i),
                3.f+age*5.f,4.f+age*5.f,{.23f,.16f,.13f},
                .34f*(1.f-age/1.05f),phase,13);
        }
        if(age<.65f)for(int i=0;i<18;++i) {
            const float angle=2.f*float(doomPi)*hashUnit(i,3,site.seed);
            const float radius=age*(15.f+22.f*hashUnit(i,4,site.seed));
            const float z=site.floor+2.f+age*(28.f+25.f*hashUnit(i,5,site.seed)-40.f*age);
            spark({site.x+radius*std::cos(angle),site.y+radius*std::sin(angle),z},
                  1.25f,1.7f,i%2?hellfireOrange:hellfireGold,1.f-age/.65f);
        }
    }
}

void resetRainWeather() {
    rainNow=wetNow=glassWetNow=0;
    dynamicCloudNow=0.f;livingFront={};livingFrontActive=false;
    sunWeatherFactor=1.0f;
    soak.clear();paneInputs.clear();sillReserve.clear();openPanes.clear();paneGlassMode=-1;
    wetCells.clear();wetLevelSerial=~0u;
    weatherTic=-1;weatherLevelSerial=soakPaneSerial=~0u;
    windMotion={};rainWind[0]=rainWind[1]=0.f;resetStormSites();
    I_AmbienceRain(0);
}

void weatherShutdown() {
    resetHellfire();
    resetRainWeather();
    stormFlashNow=stormBoltNow=stormBoltAzimuthNow=stormBoltSeedNow=0;
    stormCurtainNow=stormHazeNow=0;
    deimosBlizzardNow=deimosGustNow=0;
    starportDustNow=starportGustNow=0;
    citySmokeNow=bloodHellMistNow=0;
    episodeAtmosphereNow=0;
    episodeLightningProfileNow=0;
    doom_storm::reset(stormState);localStrike=LocalStrike{};treeFires={};
    charredTrees={};charredCount=0;treeHistory={};historyCount=0;strikeOrder=0;
    treeCloseThunder={};
    storm_audio::stop();
}
} // namespace doom3d
