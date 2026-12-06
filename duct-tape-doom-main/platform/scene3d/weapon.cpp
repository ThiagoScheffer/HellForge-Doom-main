#include "../../assets/keyhands/images.h"
/* The relit weapon: its light probe of the surroundings, draws, and the
   crosshair. */
#include "internal.h"
#include "../nullpoint_light.h"
#include "../weapon_transform.h"
#include "../weapon_switch.h"
#include "../mod_textures.h"
#include "../fluid_weapons.h"
#include "../fluid_gloves.h"
#include "../mod_soundbank.h"
extern "C" int I_StartNamedSound(const char*,int,int,int,int);
extern "C" {
#include "d_items.h"
int P_FluidShotDamage(void);
#include "p_fluid.h"
#include "p_ammunition.h"
#include "i_sound.h"
}

#include "../../weapons/presentation.h"
namespace doom3d {
static doomfluid::Weapons fluidAnimation;
static doomweapon::WeaponSwitch fluidSwitch;
static std::unique_ptr<doommod::TextureBank> fluidTextures;
static std::map<std::string,int> fluidImageKeys;
static bool fluidAlt=false,fluidReload=false;
static int fluidAmbientHandle=0;
static std::string fluidAmbientName;
void fluidWeaponAux(int alt,int reload){fluidAlt=alt!=0;fluidReload=reload!=0;}
static bool fluidEnabled() {return P_FluidWeaponsEnabled()!=0;}
#include "weapon_categories.inc"
static int playFluidSound(const std::string&event,int volume=127) {
    std::string sound="MRIntW/HQ/"+event;
    if(!ModSounds_Has(sound.c_str()))sound="MRIntW/"+event;
    if(event=="ShotgunPumpDown"&&!ModSounds_Has("MRIntW/HQ/ShotgunPumpDown"))sound="MRIntW/ShotgunPump";
    if(event=="PistolReload2"&&!ModSounds_Has(sound.c_str()))sound="MRIntW/PistolReload";
    if(ModSounds_Has(sound.c_str()))return I_StartNamedSound(sound.c_str(),event=="FistSwing"?38:volume,128,128,64);
    return 0;
}
static void loadFluidTextures() {
    if(fluidTextures)return;
    int arg=M_CheckParm((char*)"-fluidweapons");
    if(!arg||arg+1>=myargc)throw std::runtime_error("Missing Fluid Weapons PK3");

    auto palette=(const byte*)W_CacheLumpName((char*)"PLAYPAL",PU_CACHE);
    auto bank=std::make_unique<doommod::TextureBank>(palette,[](const std::string&name){
        if(name.size()>8)return std::vector<uint8_t>{};
        int lump=W_CheckNumForName((char*)name.c_str());if(lump<0)return std::vector<uint8_t>{};
        auto p=(const byte*)W_CacheLumpNum(lump,PU_CACHE);
        return std::vector<uint8_t>(p,p+W_LumpLength(lump));
    });
    bank->addArchive(myargv[arg+1]);
    fluidTextures=std::move(bank);
}
static void initializeFluidTextures() {
    if(!fluidEnabled())return;
    try {loadFluidTextures();}
    catch(const std::exception &e){I_Error((char*)"Fluid Weapons resources: %s",e.what());}
}
bool fluidAmmoAssetsAvailable() {
    static int available=-1;
    if(available<0){
        available=0;
        if(M_CheckParm((char*)"-fluidweapons")){
            try {
                loadFluidTextures();
                for(const char *frame:{"SH1GA0","SH1GB0","SH1GC0","SH1GE0","SH1GF0",
                                      "SH1GG0","SH1GH0","SHTCA0","MRD1I0","MRD1J0"})
                    if(fluidTextures->image(frame).pixels.empty())return false;
                available=1;
            } catch(const std::exception &) {return false;}
        }
    }
    return available!=0;
}
bool fluidHellfireAssetsAvailable(){
    static const bool available=[](){if(!M_CheckParm((char*)"-fluidweapons"))return false;try{loadFluidTextures();return doomfluid::hellfireAssetsPresent([](const char *frame){return !fluidTextures->image(frame).pixels.empty();});}catch(const std::exception &){return false;}}();return available;
}
bool fluidPlasmaAssetsAvailable() {
    static const bool available=[] {
        if (!M_CheckParm((char*)"-fluidweapons")) return false;
        try {
            loadFluidTextures();
            for (const char *frame:{"PL1GA0","PLSOA0","PL1FB0","PL1FC0","PLSRA0"})
                if (fluidTextures->image(frame).pixels.empty()) return false;
            return true;
        } catch(const std::exception &) {
            return false;
        }
    }();
    return available;
}
static doomfluid::PlasmaPresentation plasmaWeaponPresentation(const fp_presentation_t &snapshot) {
    return {snapshot.activeProfile,snapshot.age,snapshot.recovery,snapshot.phase!=FP_IDLE,
        snapshot.phase==FP_CHARGING,snapshot.serial};
}
void updateFluidPlasmaPresentation(const player_t *player) {
    static unsigned chargeSerial=0;
    static bool full=false;
    fp_presentation_t snapshot{};
    if (!player || player!=&players[displayplayer] || !P_FluidPlasmaPresentation(player,&snapshot)) {
        fluidAnimation.plasmaCharge({});
        chargeSerial=0;
        full=false;
        return;
    }
    fluidAnimation.plasmaCharge(plasmaWeaponPresentation(snapshot));
    if (snapshot.phase==FP_CHARGING && snapshot.serial!=chargeSerial) {
        chargeSerial=snapshot.serial;
        full=false;
#ifndef HELLFORGE_NATIVE_AUDIO
        if (p_fluid_plasma_sound) playFluidSound("PlasmaChargeStart",72);
#endif
    }
    if (snapshot.phase==FP_CHARGING && snapshot.age==snapshot.maximumAge && !full) {
        full=true;
#ifndef HELLFORGE_NATIVE_AUDIO
        if (p_fluid_plasma_sound) playFluidSound("PlasmaChargeReady",84);
#endif
    }
}
void updateFluidAmmoPresentation(const player_t *player) {
    if(player!=&players[displayplayer])return;
    if(P_WcfActive(player)==9){
        fluidAnimation.ammunition({});
        fa_transition_t t{};
        if(P_FluidAmmoGetTransition(player,&t)&&t.switching&&p_fluid_ammo_sound&&R_WcfWeaponSound){
            if(t.age==1)R_WcfWeaponSound("wcf/srsg/reload1");
            if(t.age==t.duration/2)R_WcfWeaponSound("wcf/srsg/reload2");
        }
        return;
    }
    fa_transition_t transition{};
    doomfluid::AmmoPresentation presentation{};
    if(player->health>0&&P_FluidAmmoGetTransition(player,&transition)){
        presentation={transition.selected,transition.pending,transition.age,transition.duration,
                      transition.serial,true,transition.switching!=0};
    }
    fluidAnimation.ammunition(presentation);
    if(presentation.switching){
        for(const auto &sound:fluidAnimation.takeSounds()){
            if(p_fluid_ammo_sound)playFluidSound(sound);
            else if(sound=="ShotgunPumpDown")I_StartNamedSound("MRIntW/ShotgunPump",127,128,128,64);
        }
    }
}
void fluidWeaponShot(mobj_t*origin,int weapon,int flash) {
    queueWeaponKick(origin,weapon,flash);
    muzzleFlash(origin,weapon,flash);
    if(origin&&origin->player&&weapon==wp_supershotgun&&P_FluidAmmoSelected(origin->player)==FA_HELLFIRE)hellfireDischarge(origin);
    if(fluidEnabled())fluidIndoorSmoke(origin,weapon);
    // The module's artwork has a single centered muzzle; reuse the existing
    // cosmetic puff path instead of running the host's layered animation.
    const auto*module=origin&&origin->player?P_WcfDefinition(P_WcfActive(origin->player)):nullptr;
    if(fluidEnabled()&&module&&module->firingSmoke&&origin==players[displayplayer].mo)
        fluidFiringSmoke(origin->player,weapon,0.f,0.f,.5f,60.f,0.f);
    if(weapon==wp_missile)fluidRocketLaunch(origin);
    if(fluidEnabled()&&origin==players[displayplayer].mo&&!P_WcfActive(origin->player)){
        float strength=.5f;int damage=P_FluidShotDamage();
        if(weapon==wp_pistol||weapon==wp_chaingun)strength=(damage-5)/10.f;
        else if(weapon==wp_shotgun)strength=(damage-35)/65.f;
        else if(weapon==wp_supershotgun)strength=(damage-145)/110.f;
        fp_presentation_t plasma{};
        if (weapon==wp_plasma && P_FluidPlasmaPresentation(origin->player,&plasma) && plasma.phase==FP_RECOVERY) {
            strength=std::min(1.f,.65f+.35f*plasma.chargePercent/100.f);
            fluidAnimation.plasmaCharge(plasmaWeaponPresentation(plasma));
#ifndef HELLFORGE_NATIVE_AUDIO
            if (p_fluid_plasma_sound) playFluidSound("PlasmaChargeRelease",92);
#endif
        }
        fluidAnimation.shot(weapon,strength,P_FluidAmmoSelected(origin->player));
        if(weapon==wp_pistol)fluidAnimation.ammoEmpty(players[displayplayer].ammo[am_clip]==0);
    }
}
void fluidWeaponAttack(player_t*player) {
    if(fluidEnabled()&&player==&players[displayplayer]&&!P_WcfActive(player)){
        fluidAnimation.punchDirection(player->cmd.angleturn,player->cmd.sidemove);
        fluidAnimation.attack((int)player->readyweapon);
    }
}
void fluidSawHit(player_t*player,mobj_t*victim){
    if(fluidEnabled()&&player==&players[displayplayer]&&P_BiologicalEffectsAllowed(victim))fluidAnimation.sawHit(victim->type==MT_HEAD?1:(victim->type==MT_BRUISER||victim->type==MT_KNIGHT)?2:0);
}
static std::array<doomweapon::Motion,NUMPSPRITES> weaponMotion;
static std::array<bool,NUMPSPRITES> weaponWasActive={};
static int weaponPlayer=-1,weaponType=-1,weaponVariant=-1;
void resetWeaponPositions() {
    if(fluidAmbientHandle)I_StopSound(fluidAmbientHandle);
    fluidAmbientHandle=0;fluidAmbientName.clear();
    for(auto &motion:weaponMotion)motion.reset();
    weaponWasActive.fill(false);weaponPlayer=weaponType=weaponVariant=-1;
    fluidAnimation.reset((int)players[displayplayer].readyweapon);
    fluidSwitch.reset();
}
void snapshotWeaponPositions() {
    const player_t &player=players[displayplayer];
    const int variant=(int)P_WcfActive(&player);
    bool changed=weaponPlayer!=displayplayer||weaponType!=(int)player.readyweapon||weaponVariant!=variant;
    if(changed){
        // Player/level resets discard heat; a normal weapon switch preserves it.
        if(weaponPlayer==displayplayer&&weaponType>=0){
            for(auto &motion:weaponMotion)motion.reset();weaponWasActive.fill(false);
            if(weaponType==(int)player.readyweapon&&weaponVariant!=variant)fluidAnimation.switchWeapon(-1);
            fluidAnimation.switchWeapon((int)player.readyweapon);fluidSwitch.reset();
        }else resetWeaponPositions();
    }
    weaponPlayer=displayplayer;weaponType=(int)player.readyweapon;weaponVariant=variant;
    if(variant){
        if(fluidAmbientHandle)I_StopSound(fluidAmbientHandle);
        fluidAmbientHandle=0;fluidAmbientName.clear();
    }
    if(fluidEnabled()&&!variant) {
        if(changed){
            static const char*select[]={"FistSelect","PistolSelect","ShotgunSelect","ChaingunSelect","RocketSelect","PlasmaSelect","BFGSelect","SawUp","SSGSelect"};
            // The chainsaw's raise sound is already emitted by the Doom state.
            if(weaponType>=0&&weaponType<NUMWEAPONS&&weaponType!=wp_chainsaw)playFluidSound(select[weaponType]);
        }
        bool ready=player.health>0&&player.pendingweapon==wp_nochange&&player.psprites[ps_weapon].state==&states[weaponinfo[weaponType].readystate];
        fluidAnimation.effects(settings.fluidFiringSmoke,settings.fluidReloadSmoke,settings.fluidHotSmoke,
            settings.fluidSawSmoke,settings.fluidSawBlood,settings.fluidIdleGestures);
        fluidAnimation.barrelSmokeDuration(settings.fluidSmokeDuration);
        const bool ownsAlt=P_FluidAmmoOwnsAlt(&player)||P_FluidPlasmaOwnsAlt(&player);
        fp_presentation_t plasma{};
        const bool hasPlasma=P_FluidPlasmaPresentation(&player,&plasma)!=0;
        const bool plasmaBusy=hasPlasma&&plasma.phase!=FP_IDLE;
        // Also synchronize after weapon resets/switches; duplicate snapshots
        // never advance the cosmetic clock or restart the same charge.
        fluidAnimation.plasmaCharge(hasPlasma?plasmaWeaponPresentation(plasma):doomfluid::PlasmaPresentation{});
        fluidAnimation.input(!ownsAlt&&fluidAlt,fluidReload&&!plasmaBusy,ready&&!plasmaBusy);
        fluidAnimation.movement(player.cmd.angleturn,tourpitch,units(player.bob),units(player.mo->momz),player.mo->z>player.mo->floorz,player.cmd.forwardmove||player.cmd.sidemove,leveltime);
        fluidAnimation.tick(weaponType);
        const auto state=player.psprites[ps_weapon].state;
        int switchPhase=state==&states[weaponinfo[weaponType].upstate]?1:
                        state==&states[weaponinfo[weaponType].downstate]?2:0;
        bool wasSwitching=fluidSwitch.active();
        auto switchEnd=wasSwitching&&weaponType==wp_chaingun?fluidSwitch.layers(1,settings.fluidBareHands):std::vector<doomfluid::Layer>{};
        fluidSwitch.tick(weaponType,switchPhase,player.health<=0||
            (!switchPhase&&(state!=&states[weaponinfo[weaponType].readystate]||(!ownsAlt&&fluidAlt)||fluidReload)));
        if(wasSwitching&&!fluidSwitch.active())fluidAnimation.adoptSwitchPose(switchEnd);
        if(!fluidSwitch.active()&&player.health>0)
            for(const auto&e:fluidAnimation.barrelEmitters())fluidBarrelSmoke(&players[displayplayer],e.stream,e.x,e.y,e.scale,e.alpha,e.speed,e.fire);
        for(const auto&e:fluidAnimation.takeFireSmoke())fluidFiringSmoke(&players[displayplayer],e.weapon,e.x,e.y,e.power,e.rotation,e.offset);
        for(const auto&event:fluidAnimation.takeSounds())playFluidSound(event);
        std::string ambient=player.health>0?fluidAnimation.ambientSound():"";
        int ambientVolume=int(40*fluidAnimation.ambientLevel());
        if(ambientVolume<1||player.pendingweapon!=wp_nochange)ambient.clear();
        if(ambient!=fluidAmbientName){if(fluidAmbientHandle)I_StopSound(fluidAmbientHandle);fluidAmbientHandle=0;fluidAmbientName=ambient;}
        if(!ambient.empty()){
            if(!I_SoundIsPlaying(fluidAmbientHandle))fluidAmbientHandle=playFluidSound(ambient,ambientVolume);
            I_UpdateSoundParams(fluidAmbientHandle,ambientVolume,128,int(64+64*fluidAnimation.ambientLevel()));
        }
    }
    for(int i=0;i<NUMPSPRITES;++i) {
        const auto &psp=player.psprites[i];
        if(!psp.state) {weaponMotion[i].reset();weaponWasActive[i]=false;continue;}
        doomweapon::Transform now;now.x=units(psp.sx);now.y=units(psp.sy);
        weaponMotion[i].set(now,false);weaponMotion[i].beforeTick();weaponWasActive[i]=true;
    }
}
// Weapon frames to relight (weapon_lighting.h), keyed below the WAD lumps:
// the de-lit artwork with its normals in B/A, two transparent columns, then
// its gloss in R and any emissive mask in G.
static Image &relitWeaponImage(int key,const Image &source,const std::vector<byte> &emission={}) {
    auto found=images.find(key); if(found!=images.end()) return found->second;
    int w=source.width,h=source.height,stride=2*w+2;
    const byte *palette=(const byte*)W_CacheLumpName((char*)"PLAYPAL",PU_CACHE);
    auto maps=doom_weapon_delight(w,h,source.pixels.data(),palette);
    std::vector<byte> packed((size_t)stride*h*4,0);
    for(int y=0;y<h;++y)for(int x=0;x<w;++x) {
        size_t i=(size_t)y*w+x;byte *art=&packed[((size_t)y*stride+x)*4];
        art[0]=maps.pixels[2*i];art[1]=maps.pixels[2*i+1];art[2]=maps.normals[2*i];art[3]=maps.normals[2*i+1];
        byte *detail=&packed[((size_t)y*stride+w+2+x)*4];
        detail[0]=maps.gloss[i];
        if(!emission.empty()&&emission[i]) {
            art[0]=source.pixels[2*i];
            detail[1]=emission[i];
        }
    }
    Image image;image.pixels=std::move(maps.pixels);image.opaque=false;
    image.emission=emission;
    image.width=w;image.height=h;image.left=source.left;image.top=source.top;
    image.texture=gpuCreateTexture(GpuFormat::RGBA8,stride,h,packed.data(),stride*4);
    if(!image.texture) I_Error((char*)"Could not allocate a GPU texture");
    return images.emplace(key,std::move(image)).first->second;
}
static Image &pickupHandImage(int card,bool relit){
    int key=-4100000-card;
    auto found=images.find(key);
    if(found==images.end()){
        SDL_Surface *png=SDL_LoadPNG_IO(SDL_IOFromConstMem(keyhandData[card],keyhandSize[card]),true);
        SDL_Surface *rgba=png?SDL_ConvertSurface(png,SDL_PIXELFORMAT_RGBA32):nullptr;SDL_DestroySurface(png);
        if(!rgba)I_Error("Cannot decode key pickup hand");
        // Sample at weapon-sprite resolution, then use the game's palette and lighting.
        const int h=140,w=int(h*float(rgba->w)/rgba->h);
        std::vector<byte> pixels(w*h*2);const byte *pal=(const byte*)W_CacheLumpName((char*)"PLAYPAL",PU_CACHE);
        for(int y=0;y<h;++y)for(int x=0;x<w;++x){
            int sx=std::clamp(int((x+.5f)*rgba->w/w),5,rgba->w-1),sy=std::min(rgba->h-1,int((y+.5f)*rgba->h/h));
            const byte *c=(const byte*)rgba->pixels+sy*rgba->pitch+sx*4;int best=0,dist=INT_MAX;
            for(int n=0;n<256;++n){int d=0;for(int k=0;k<3;++k){int v=int(c[k])-pal[n*3+k];d+=v*v;}if(d<dist){dist=d;best=n;}}
            pixels[(y*w+x)*2]=byte(best);pixels[(y*w+x)*2+1]=c[3];
        }
        SDL_DestroySurface(rgba);found=images.emplace(key,upload(w,h,pixels.data())).first;
    }
    return relit?relitWeaponImage(key-100,found->second):found->second;
}
static Image &weaponImage(int lump,bool relit) {
    const int key=relit?INT_MIN/2-lump:INT_MIN/2+lump;
    auto found=images.find(key);if(found!=images.end())return found->second;
    Image &source=lumpImage(lump,false);
    std::vector<byte> emission;
    if(source.width==170&&source.height==84&&std::memcmp(lumpinfo[lump].name,"BFGGA0",7)==0) {
        emission.resize((size_t)source.width*source.height);
        auto markStrip=[&](int row,int left,int right) {
            for(int x=left;x<right;++x) {
                const size_t i=(size_t)row*source.width+x;
                const byte index=source.pixels[2*i];
                if(source.pixels[2*i+1]&&((index>=176&&index<=190)||index==45))emission[i]=255;
            }
        };
        markStrip(17,73,97);
        for(int row:{24,25,28}) {
            markStrip(row,60,68);
            markStrip(row,102,110);
        }
        if(std::none_of(emission.begin(),emission.end(),[](byte value){return value!=0;}))emission.clear();
    }
    if(relit)return relitWeaponImage(key,source,emission);
    if(emission.empty())return source;
    return images.emplace(key,upload(source.width,source.height,source.pixels.data(),source.left,source.top,
        emission.data())).first->second;
}
static Image &fluidImage(const std::string&name,bool relit,int bloodTint=-1,bool slugArtwork=false,bool hellfireArtwork=false) try {
    static std::array<float,7> gloveSettings{};
    std::array<float,7> current={(float)settings.fluidGloves,settings.fluidGloveRed,settings.fluidGloveGreen,settings.fluidGloveBlue,settings.fluidShadeRed,settings.fluidShadeGreen,settings.fluidShadeBlue};
    if(current!=gloveSettings) {
        // Free previous colored GPU frames; color changes cannot grow the cache.
        for(const auto&entry:fluidImageKeys){images.erase(entry.second);images.erase(entry.second-100000);}
        gloveSettings=current;
    }
    const bool slug=slugArtwork&&name=="SHTCA0"&&p_fluid_ammo_artwork&&P_FluidAmmoEnabled();
    const bool hellfire=hellfireArtwork&&name=="SHTCA0"&&p_fluid_ammo_artwork&&P_HellfireEnabled();
    const std::string cacheName=name+(bloodTint>=0?"#"+std::to_string(bloodTint):"")+(slug?"#slug":hellfire?"#hellfire":"");
    auto found=fluidImageKeys.find(cacheName);
    int key=found==fluidImageKeys.end()?fluidImageKeys.emplace(cacheName,-2000000-(int)fluidImageKeys.size()).first->second:found->second;
    auto cached=images.find(key);
    if(cached==images.end()) {
        const auto&source=fluidTextures->image(name);
        auto pixels=source.pixels;
        if(slug){
            const auto *palette=(const byte*)W_CacheLumpName((char*)"PLAYPAL",PU_CACHE);
            const byte *table=V_BlueAmmoTranslation();
            for(size_t p=0;p<pixels.size();p+=2){
                // Only the red casing on the standalone round is tinted.
                const byte *rgb=palette+3*pixels[p];
                if(rgb[1]==rgb[2] && rgb[0]>rgb[1]*2)pixels[p]=table[pixels[p]];
            }
        }
        if(hellfire){
            const auto *palette=(const byte*)W_CacheLumpName((char*)"PLAYPAL",PU_CACHE);
            for(size_t p=0;p<pixels.size();p+=2){const byte *rgb=palette+3*pixels[p];if(rgb[1]==rgb[2]&&rgb[0]>rgb[1]*2){int best=0,dist=1000000;for(int j=0;j<256;++j){int dr=int(palette[j*3])-rgb[0],dg=int(palette[j*3+1])-rgb[0]/2,db=int(palette[j*3+2])-rgb[0]/8;int d=dr*dr+dg*dg+db*db;if(d<dist){dist=d;best=j;}}pixels[p]=byte(best);}}
        }
        int translation=doomfluid::spriteTranslation(name);
        bool pistolPalette=translation==2;
        if(translation) {
            auto table=doomfluid::gloveTranslation((const byte*)W_CacheLumpName((char*)"PLAYPAL",PU_CACHE),settings.fluidGloves,pistolPalette,
                {settings.fluidShadeRed,settings.fluidShadeGreen,settings.fluidShadeBlue},
                {settings.fluidGloveRed,settings.fluidGloveGreen,settings.fluidGloveBlue});
            for(size_t p=0;p<pixels.size();p+=2)pixels[p]=table[pixels[p]];
        }
        // The source blood overlays are grayscale masks with MRIntWBldRed applied.
        if(name.size()==6 && name.rfind("SA",0)==0 && name[2]>='B' && name[2]<='F' && (name[3]>='1'&&name[3]<='4')) {
            const byte *pal=(const byte*)W_CacheLumpName((char*)"PLAYPAL",PU_CACHE);
            std::array<byte,256> table{};
            for(int i=0;i<256;++i){
                float luminance=pal[i*3]*.3f+pal[i*3+1]*.59f+pal[i*3+2]*.11f;
                const std::array<float,3> tint=bloodTint==1?std::array<float,3>{.1f,.1f,1.1f}:bloodTint==2?std::array<float,3>{.16f,1.f,.29f}:std::array<float,3>{.5f,0,0};
                float best=1e9f;int match=0;
                for(int j=0;j<256;++j){float d=0;for(int k=0;k<3;++k){float delta=pal[j*3+k]-std::min(255.f,luminance*tint[k]);d+=delta*delta;}if(d<best){best=d;match=j;}}
                table[i]=byte(match);
            }
            for(size_t p=0;p<pixels.size();p+=2)pixels[p]=table[pixels[p]];
        }
        int left=0,top=0,right=source.width,bottom=source.height;
        if(!fluidTextures->noTrim(name)){
            left=source.width;top=source.height;right=bottom=0;
            for(int y=0;y<source.height;++y)for(int x=0;x<source.width;++x)if(pixels[(y*source.width+x)*2+1]){
                left=std::min(left,x);top=std::min(top,y);right=std::max(right,x+1);bottom=std::max(bottom,y+1);
            }
            if(right<=left||bottom<=top){left=top=0;right=source.width;bottom=source.height;}
        }
        int width=right-left,height=bottom-top;
        std::vector<byte> cropped(width*height*2);
        for(int y=0;y<height;++y)std::copy_n(pixels.data()+((y+top)*source.width+left)*2,width*2,cropped.data()+y*width*2);
        cached=images.emplace(key,upload(width,height,cropped.data(),source.left-left,source.top-top)).first;
    }
    return relit?relitWeaponImage(key-100000,cached->second):cached->second;
} catch(const std::exception&e) {
    I_Error((char*)"Fluid Weapons image %s: %s",name.c_str(),e.what());
    std::abort();
}
// What the relit weapon sees around it, in the view's frame: ahead, behind,
// right, left, up and down (rgb, w unused). Five rays a direction walk the
// bake map from the eye; each hit shows its surface's average color under
// its sector and baked light, plus its glow, as world.frag draws it. Eased
// over about a tenth of a second so single rays changing what they hit don't
// flicker. The shader lights the weapon with it as an ambient cube, and its
// glossy and grazing edges mirror it, so a bright wall ahead creeps over the
// weapon's outline even when no light reaches the player.
float weaponProbe[24]={};
static std::array<float,18> weaponProbeTarget={};
static uint64_t weaponProbeTime=0;static unsigned weaponProbeSerial=~0u;
static void updateWeaponProbe(const Uniforms &camera,sector_t *sector) {
    // A moving-sector job may be writing both atlas layers. Retain the last
    // complete probe rather than reading its partial CPU results.
    if(relightInFlight())return;
    uint64_t now=SDL_GetTicksNS();
    bool fresh=weaponProbeSerial!=r_levelserial;
    weaponProbeSerial=r_levelserial;
    if(bakeMap.sectors.size()!=(size_t)numsectors)return;
    const float *axes[3]={camera.forward,camera.right,camera.up};
    float eye[3]={camera.eye[0],camera.eye[1],camera.eye[2]};
    const BakeSector &own=bakeMap.sectors[sector-sectors];
    eye[2]=std::clamp(eye[2],own.floor+1,std::max(own.floor+1,own.ceiling-1));
    bool glow=settings.emissive;
    const float skyProbeLevel=atmosphericSkyLevel();
    auto lit=[&](const std::array<float,3> &albedo,const Image *image,int at,const uint8_t *baked,const uint8_t *glass,const uint8_t *bounce,const uint8_t *solarBounce,float cloud,float out[3]) {
        float level=lighting(&sectors[at]),shown[3]={};
        if(baked&&bakedLightsActive) {for(int c=0;c<3;++c)shown[c]=baked[c]/255.0f*2;fillHeadroom(shown,level);}
        if(glass&&bakedLightsActive&&camera.sun[3]>0) {
            float transmitted[3];
            for(int c=0;c<3;++c)transmitted[c]=solarTransmissionEnergy(glass[c],camera.sun[c],camera.sun[3],cloud);
            fillHeadroom(transmitted,level);
            for(int c=0;c<3;++c)shown[c]+=transmitted[c];
        }
        // Reuse the same ray hit and sample the existing bounce regions.
        // No new probe rays or changing the weapon reflection texture layout.
        if(camera.bake[1]>0)for(int c=0;c<3;++c) {
            if(bounce)shown[c]+=decodeSolarTransmission(bounce[c])*camera.bake[1];
            if(solarBounce)shown[c]+=celestialBounceEnergy(solarBounce[c],camera.sun[c],camera.sun[3],cloud)*camera.bake[1]*solarBounceControlGain(camera.bake[3]);
        }
        const float diffuse=bounce?atmosphericSurfaceFill(unpackSkyVisibility(bounce[3]),sectors[at].ceilingpic==skyflatnum):0.f;
        float cover=glow&&image&&image->emissionWeight>0?image->emissionCoverage:0;
        for(int c=0;c<3;++c)out[c]=albedo[c]*(level+shown[c]+liveSkylight.tint[c]*diffuse)*(1-cover)+(cover>0?image->emissionColor[c]*cover*0.9f:0);
    };
    auto radiance=[&](const BakeHit &hit,float out[3]) {
        if(hit.kind==BakeHit::thing) {lit({0.4f,0.4f,0.4f},nullptr,hit.sector,nullptr,nullptr,nullptr,nullptr,1.0f,out);return;}
        if(hit.kind==BakeHit::wall) {
            const line_t &line=lines[hit.line];
            int side=line.frontsector==&sectors[hit.sector]?0:1;
            if(line.sidenum[side]<0) side^=1;
            const side_t &facing=sides[line.sidenum[side]];
            short texture=hit.part==1?facing.toptexture:hit.part==2?facing.bottomtexture:facing.midtexture;
            Image *image=texture>0?&wallImage(texturetranslation[texture]):nullptr;
            const uint8_t *baked=nullptr,*glass=nullptr,*bounce=nullptr,*solarBounce=nullptr;
            const BakeStrip &strip=bakeStrips.size()>(size_t)hit.line*2+side?bakeStrips[(size_t)hit.line*2+side]:BakeStrip{};
            if(!wallBakeCells.empty()&&strip.x>=0) {
                float along=(hit.x-strip.ax)*strip.dx+(hit.y-strip.ay)*strip.dy;
                int column=std::clamp((int)std::floor(along*strip.scale),0,strip.width-1);
                int row=std::clamp((int)std::floor((hit.z-strip.low)*strip.scale),0,strip.height-1);
                const size_t offset=4*((size_t)(strip.y+row)*atlasStride+strip.x+column);
                baked=&wallBakeCells[offset];
                if(solarGlassLayerActive)glass=&wallSolarGlassCells[offset];
                bounce=&wallBakeCells[offset+4*atlasWidth];
                if(camera.bake[1]>0) {
                    if(!wallSolarGlassCells.empty()&&camera.sun[3]>0)solarBounce=&wallSolarGlassCells[offset+4*atlasWidth];
                }
            }
            lit(image?averageColor(*image):std::array<float,3>{0.5f,0.5f,0.5f},image,hit.sector,baked,glass,bounce,solarBounce,(glass||solarBounce)?sunCloudTransmissionAt(hit.x,hit.y,hit.z):1.0f,out);
            return;
        }
        bool ceiling=hit.kind==BakeHit::ceiling;
        int pic=ceiling?sectors[hit.sector].ceilingpic:sectors[hit.sector].floorpic;
        Image &image=lumpImage(firstflat+flattranslation[pic],true);
        const uint8_t *baked=nullptr,*glass=nullptr,*bounce=nullptr,*solarBounce=nullptr;
        if(!flatLightCells.empty()) {
            int cx=std::clamp((int)std::floor((hit.x-mapOrigin[0])/mapCell),0,mapWidth-1);
            int cy=std::clamp((int)std::floor((hit.y-mapOrigin[1])/mapCell),0,mapHeight-1);
            const size_t cell=(size_t)cy*mapWidth+cx;
            baked=flatCell(ceiling?ceilingLight:floorLight,cell);
            const size_t cells=(size_t)mapWidth*mapHeight;
            const size_t offset=4*(cell+(ceiling?cells:0));
            if(solarGlassLayerActive)glass=&flatSolarGlassCells[offset];
            bounce=flatCell(ceiling?ceilingBounce:floorBounce,cell);
            if(camera.bake[1]>0) {
                if(!flatSolarGlassCells.empty()&&camera.sun[3]>0)solarBounce=&flatSolarGlassCells[offset+8*cells];
            }
        }
        lit(averageColor(image),&image,hit.sector,baked,glass,bounce,solarBounce,(glass||solarBounce)?sunCloudTransmissionAt(hit.x,hit.y,hit.z):1.0f,out);
    };
    std::array<float,18> target={};
    for(int axis=0;axis<6;++axis) {
        float sign=axis&1?-1.0f:1.0f;const float *main=axes[axis/2],*a=axes[(axis/2+1)%3],*b=axes[(axis/2+2)%3];
        // The axis and four rays tilted 35 degrees around it.
        static const float tilt[5][2]={{0,0},{0.7f,0},{-0.7f,0},{0,0.7f},{0,-0.7f}};
        for(const auto &t:tilt) {
            float direction[3],length=0,out[3]={};
            for(int c=0;c<3;++c){direction[c]=main[c]*sign+a[c]*t[0]+b[c]*t[1];length+=direction[c]*direction[c];}
            length=std::sqrt(length);for(float &c:direction)c/=length;
            BakeHit hit;
            if(traceRay(bakeMap,(int)(sector-sectors),eye[0],eye[1],eye[2],direction,2048,SkyCeiling::escape,&hit)||hit.kind==BakeHit::none) {
                // Open sky above, or nothing within reach: the sky's light, or the room's.
                float level=lighting(sector);
                for(int c=0;c<3;++c)out[c]=direction[2]>0.3f&&skyProbeLevel>0?camera.fx[c+1]*skyProbeLevel:0.5f*level;
            } else radiance(hit,out);
            for(int c=0;c<3;++c)target[axis*3+c]+=out[c]/5;
        }
    }
    float seconds=fresh||!weaponProbeTime?1.0f:std::min(0.1f,(now-weaponProbeTime)/1e9f);
    weaponProbeTime=now;float blend=1-std::exp(-seconds/0.1f);
    for(int i=0;i<18;++i) {
        weaponProbeTarget[i]+=(target[i]-weaponProbeTarget[i])*blend;
        weaponProbe[(i/3)*4+i%3]=weaponProbeTarget[i];
    }
}
std::vector<SpriteDraw> weaponDraws(const Uniforms &camera) {
    std::vector<SpriteDraw> draws;
    player_t *player=&players[displayplayer];
    const int invisibility=player->powers[pw_invisibility];
    const bool invisible=invisibility>4*32||(invisibility&8);
    const unsigned variant=P_WcfActive(player);
    if(wcfScopeViewAllowed())if(auto*optic=wcfImage(variant,"SNPSA0")){
        // The original lens is designed for Doom pixel aspect. Preserve its center,
        // extend only opaque wings; no additional world pass or projection state.
        const float h=float(viewheight),w=std::max(h,h*1.2f*camera.projection[1]/camera.projection[0]);
        const float center=std::min(h,w),left=(320.f-w)*.5f,mid=(320.f-center)*.5f;
        std::vector<Vertex> scope;
        auto slice=[&](float x,float width,float u0,float u1){if(width>0)screenQuad(scope,x/160.f-1.f,1.f-viewwindowy/100.f,width/160.f,h/100.f,u0,0,u1,optic->height,1.f,MODE_SCREEN|MODE_SPRITE);};
        slice(left,mid-left,0,270);slice(mid,center,270,510);slice(mid+center,mid-left,510,780);
        draws.push_back({optic,std::move(scope),false});return draws;
    }
    Image *alternative=variant?wcfImage(variant,P_WcfSprite(player)):nullptr;
    if(!alternative)initializeFluidTextures();
    auto fluid=fluidEnabled()&&!alternative?fluidAnimation.layers(renderFraction,settings.fluidBareHands):std::vector<doomfluid::Layer>{};
    if(!alternative&&fluidEnabled()&&fluidSwitch.active()){
        fluid=fluidSwitch.layers(renderFraction,settings.fluidBareHands);
        // Invisible control frames must not fall back to vanilla artwork.
        if(fluid.empty())return {};
    }
    if(!alternative&&fluidEnabled()&&player->health>0&&!fluidSwitch.active()){
        auto smoke=fluidAnimation.smokeLayers(renderFraction);fluid.insert(fluid.end(),smoke.begin(),smoke.end());
    }
    if(settings.weaponLighting&&camera.effects[2]==0&&player->mo)updateWeaponProbe(camera,player->mo->subsector->sector);
    for(int i=0;i<(alternative?1:fluid.empty()?NUMPSPRITES:(int)fluid.size());++i) {
        bool modded=!fluid.empty();
        auto psp=player->psprites[modded?0:i];if(!psp.state)continue;
        // A modded weapon can exist in an IWAD without its vanilla sprites
        // (for example the SSG in Doom I). Only consult those for vanilla art.
        spriteframe_t sf{};
        if(!modded&&!alternative)sf=sprites[psp.state->sprite].spriteframes[psp.state->frame&FF_FRAMEMASK];
        bool bright=alternative?false:modded?fluid[i].bright:psp.state->frame&FF_FULLBRIGHT;
        // MODE_RELIT on the screen: the weapon relit per pixel from its own
        // normals, its painted light taken out.
        // Fluid sprites already contain the intended material shading. Preserve it;
        // the normal sprite path still applies sector and dynamic world light.
        bool relit=settings.weaponLighting&&!bright&&!modded&&!alternative;
        int lump=firstspritelump+sf.lump[0];
        Image &baseImage=alternative?*alternative:modded?fluidImage(fluid[i].sprite,relit,fluid[i].bloodTint,fluid[i].slugArtwork,fluid[i].hellfireArtwork):weaponImage(lump,relit);
        int energyKey=modded&&fluid[i].plasmaProfile>=0?-600000-fluid[i].sprite[4]:0;
        Image &image=energyKey?plasmaEnergyImage(baseImage,fluid[i].plasmaProfile,energyKey):baseImage;
        doomweapon::Transform position;position.x=units(psp.sx);position.y=units(psp.sy);
        // Opt-in while the Fluid Weapons runtime is being ported. Only the
        // visual position changes; state timing, firing and ammo stay in C.
        if(alternative||modded||M_CheckParm((char*)"-weaponinterpolation")) {
            const int baseSprite=modded?0:i;
            bool continuous=weaponWasActive[baseSprite]&&weaponPlayer==displayplayer&&weaponType==(int)player->readyweapon&&weaponVariant==(int)variant&&tickTime;
            weaponMotion[baseSprite].set(position,continuous);
            position=weaponMotion[baseSprite].sample(renderFraction);
        }
        if(modded){position.x=0;if(position.y>=32&&position.y<49)position.y=32;}
        float x=position.x-image.left,y=viewwindowy+viewheight/2.0f-100+position.y-image.top;
        std::vector<Vertex> weapon;
        bool flipped=alternative?false:modded?fluid[i].flipX:sf.flip[0];
        float u0=flipped?image.width:0,u1=flipped?0:image.width;
        float light=bright?1.0f:sunLightAt(camera.eye[0],camera.eye[1],camera.eye[2],player->mo->subsector->sector,
                flowLightAt(camera.eye[0],camera.eye[1],player->mo->subsector->sector,
                seamLightAt(camera.eye[0],camera.eye[1],player->mo->subsector->sector,lighting(player->mo->subsector->sector))));
        screenQuad(weapon,x/160-1,1-y/100,image.width/160.0f,image.height/100.0f,u0,0,u1,image.height,light,
            MODE_SCREEN|MODE_SPRITE|(invisible?MODE_FUZZ:0u)|(relit?MODE_RELIT|(flipped?MODE_FLIPPED:0u):0u)|
            (image.emission.empty()?0u:MODE_WEAPON_EMISSION)|
            ((!modded||(!fluid[i].additive&&fluid[i].sprite!="NSHSA0"))?MODE_EQUIPMENT_WEAPON:0u));
        // In the stock renderer only the actual flash layer is eligible.
        // The mod's bright additive layers are authored flash/charge art;
        // reflected muzzle highlights and the generated soft quad stay out.
        const bool opticalFlash=modded?(fluid[i].bright&&fluid[i].additive):(i==ps_flash&&bright);
        if(!invisible&&opticalFlash&&settings.opticalGlow&&settings.emissive&&
           settings.opticalGlowIntensity>0.f&&camera.effects[2]==0&&prepareOpticalSpriteMask(image))
            for(auto &v:weapon)v.mode|=MODE_OPTICAL_GLOW_SOURCE;
        if(modded) {
            const auto&source=fluidTextures->image(fluid[i].sprite);
            auto transform=fluid[i].transform;
            float w=image.width/source.scaleX,h=image.height/source.scaleY;
            const bool chargeArc=fluid[i].plasmaChargeEnergy>=0.f;
            if(chargeArc){
                // PL1FB/C share the original PLSOA canvas, but are trimmed
                // independently. Transform around the original muzzle pivot.
                transform.pivotX=(transform.pivotX*source.width-(source.left-image.left))/source.scaleX;
                transform.pivotY=(transform.pivotY*source.height-(source.top-image.top))/source.scaleY;
            }else{
                transform.pivotX*=w;transform.pivotY*=h;
            }
            transform.x+=position.x-image.left/source.scaleX;
            transform.y+=viewwindowy+viewheight/2.f-100+position.y-image.top/source.scaleY;
            if(!fluid[i].addWeapon){transform.x-=position.x;transform.y-=position.y;}
            // PSPF_MIRROR changes the rectangle's position; PSPF_FLIP changes
            // artwork, pivot and rotation independently.
            if(fluid[i].mirror)transform.x=320-transform.x-w;
            if(flipped){transform.pivotX=w-transform.pivotX;transform.rotation=-transform.rotation;}
            for(auto&v:weapon) {
                float localX=(v.x+1)*160-x,localY=(1-v.y)*100-y;
                auto point=doomweapon::point(transform,localX/source.scaleX,localY/source.scaleY);
                v.x=point[0]/160-1;v.y=1-point[1]/100;
                v.sunU=-2;v.sunV=fluid[i].alpha;
            }
            if(chargeArc&&!invisible){
                // One cached Soft Glow quad, behind the flash and physical
                // muzzle. Convert the shared 85x80 canvas anchor into the
                // trimmed flash's local space before the exact same transform.
                const float energy=fluid[i].plasmaChargeEnergy;
                const float width=(36.f+12.f*energy)/source.scaleX;
                const float height=(24.f+8.f*energy)/source.scaleY;
                const float cx=(42.5f-(source.left-image.left))/source.scaleX;
                const float cy=(19.f-(source.top-image.top))/source.scaleY;
                Image &glow=fluidPlasmaChargeGlowImage(fluid[i].plasmaProfile);
                std::vector<Vertex> vertices;
                screenQuad(vertices,0,0,1,1,0,0,glow.width,glow.height,1.f,MODE_SCREEN|MODE_SPRITE);
                for(auto &v:vertices){
                    const auto point=doomweapon::point(transform,
                        cx+width*(v.u/glow.width-.5f),cy+height*(v.v/glow.height-.5f));
                    v.x=point[0]/160-1;v.y=1-point[1]/100;
                    v.sunU=-2;v.sunV=.15f+.40f*energy;
                }
                draws.push_back({&glow,std::move(vertices),true});
            }
        }
        // The weapon takes a restrained, capped share of the light around the
        // eye so nearby lamps tint it without washing out the artwork.
        if(!bright) {
            StaticSample statics;
            auto baked=bakedLightAt(camera.eye[0],camera.eye[1],camera.eye[2],player->mo->subsector->sector,&statics);
            for(float &c:baked)c=std::min(0.5f,c*0.4f);
            unsigned tint=packedLampTint(statics,light);
            for(auto &vertex:weapon) {vertex.red=baked[0];vertex.green=baked[1];vertex.blue=baked[2];vertex.lampTint=tint;}
            if(relit) {
                // Lights that reach the weapon, which the shader places about
                // ten units ahead of the eye; the flashlight only tints it.
                // With bake-only lights the static light's direction comes
                // packed as for sprites.
                float low[3],high[3];unsigned mask[2]={},packedStatics=0;
                for(int c=0;c<3;++c) {
                    float at=camera.eye[c]+camera.forward[c]*10-camera.up[c]*5;
                    low[c]=at-12;high[c]=at+12;
                }
                for(unsigned n=0;n<flashes.count;++n) {
                    const auto &light=flashes.lights[n];
                    if(!fogOnly[n]&&!doom_flash_handheld(&light)&&doom_flash_reaches_bounds(&light,low,high))mask[n/32]|=1u<<(n%32);
                }
                float towards=std::sqrt(statics.towards[0]*statics.towards[0]+statics.towards[1]*statics.towards[1]+statics.towards[2]*statics.towards[2]);
                if(bakeOnlyActive&&statics.amount>0&&towards>1e-6f) {
                    for(int c=0;c<3;++c)packedStatics|=(unsigned)std::lround((statics.towards[c]/towards*0.5f+0.5f)*255)<<(8*c);
                    packedStatics|=(unsigned)std::lround(std::clamp(towards/statics.amount,0.0f,1.0f)*255)<<24;
                }
                for(auto &vertex:weapon) {std::copy(mask,mask+2,vertex.lightMask);vertex.statics=packedStatics;}
            }
        }
        draws.push_back({&image,std::move(weapon),!invisible&&modded&&fluid[i].additive});
    }
    // The pickup hand is a real weapon layer, before HUD and post-processing.
    for(auto &draw:draws)for(auto &v:draw.vertices)v.y-=.85f*keyWeaponDrop;
    if(keyHandVisible>0&&keyHandIndex>=0&&keyHandIndex<6&&player->mo){
        bool relit=false; // Preserve painted shading, matching Fluid weapon sprites.
        Image &image=pickupHandImage(keyHandIndex,relit);
        std::vector<Vertex> hand;
        float h=1.05f,w=h*image.width/image.height*.625f;
        float light=sunLightAt(camera.eye[0],camera.eye[1],camera.eye[2],player->mo->subsector->sector,
            flowLightAt(camera.eye[0],camera.eye[1],player->mo->subsector->sector,
            seamLightAt(camera.eye[0],camera.eye[1],player->mo->subsector->sector,lighting(player->mo->subsector->sector))));
        screenQuad(hand,.08f-w*.5f,1-(viewwindowy+viewheight)/100.f+h*keyHandVisible,w,h,0,0,image.width,image.height,light,
            MODE_SCREEN|MODE_SPRITE|MODE_EQUIPMENT_WEAPON|(invisible?MODE_FUZZ:0u)|(relit?MODE_RELIT:0u));
        StaticSample statics;auto baked=bakedLightAt(camera.eye[0],camera.eye[1],camera.eye[2],player->mo->subsector->sector,&statics);
        unsigned tint=packedLampTint(statics,light);unsigned mask[2]={};
        float low[3],high[3];for(int c=0;c<3;++c){float at=camera.eye[c]+camera.forward[c]*10-camera.up[c]*5;low[c]=at-12;high[c]=at+12;}
        for(unsigned n=0;n<flashes.count;++n)if(!fogOnly[n]&&!doom_flash_handheld(&flashes.lights[n])&&doom_flash_reaches_bounds(&flashes.lights[n],low,high))mask[n/32]|=1u<<(n%32);
        for(auto &v:hand){v.red=std::min(.5f,baked[0]*.4f);v.green=std::min(.5f,baked[1]*.4f);v.blue=std::min(.5f,baked[2]*.4f);v.lampTint=tint;std::copy(mask,mask+2,v.lightMask);}
        draws.push_back({&image,std::move(hand),false});
    }
    // Tilt the complete held weapon (including flashes and pickup hands) about
    // the bottom of the view. HUD and crosshair remain upright.
    if(std::abs(cornerPeekRoll)>.0001f){
        float c=std::cos(cornerPeekRoll*.4f),s=std::sin(cornerPeekRoll*.4f);
        float bottom=1-(viewwindowy+viewheight)/100.f;
        for(auto &draw:draws)for(auto &v:draw.vertices){
            float x=v.x*1.6f,y=v.y-bottom;
            v.x=(x*c+y*s)/1.6f;v.y=bottom-x*s+y*c;
        }
    }
    return draws;
}
std::vector<Vertex> crosshairVertices(float worldW,float worldH) {
    std::vector<Vertex> cross;
    if(!worldPending||menuactive||wcfScopeViewAllowed())return cross;
    float px=2/worldW,py=2/worldH;
    if(settings.crosshair) {
    screenQuad(cross,-7*px,py,5*px,2*py,0,0,1,1);screenQuad(cross,2*px,py,5*px,2*py,0,0,1,1);
    screenQuad(cross,-px,7*py,2*px,5*py,0,0,1,1);screenQuad(cross,-px,-2*py,2*px,5*py,0,0,1,1);
    }
    for(auto &v:cross){v.x+=cornerPeekAim[0];v.y+=cornerPeekAim[1]+kineticAimY;v.red=.85f;v.green=1;v.blue=.85f;v.light=.8f;}
    if((settings.headshotFeedback&1)&&headshotLevel==r_levelserial&&headshotUntil>gameSeconds()) {
        size_t start=cross.size();
        const char *rows[]={"1010111","1010100","1110111","1010001","1010111"};
        for(int y=0;y<5;++y)for(int x=0;x<7;++x)if(rows[y][x]=='1')
            screenQuad(cross,(12+x)*px,(-10-y)*py,px,py,0,0,1,1);
        for(size_t i=start;i<cross.size();++i){cross[i].red=1;cross[i].green=.65f;cross[i].blue=.18f;}
    }
    return cross;
}
} // namespace doom3d





