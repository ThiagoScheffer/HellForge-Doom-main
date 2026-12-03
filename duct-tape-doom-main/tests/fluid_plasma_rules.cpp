#include <array>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <vector>

extern "C" {
#include "doomstat.h"
#include "d_main.h"
#include "g_game.h"
#include "m_argv.h"
#include "p_local.h"
#include "p_acid.h"
#include "p_ammunition.h"
#include "p_boom.h"
#include "p_encounter.h"
#include "p_fluid_plasma.h"
#include "p_incendiary.h"
#include "r_state.h"
void A_FirePlasma(player_t *, pspdef_t *);
void A_FireBFG(player_t *, pspdef_t *);
void D_ProcessEvents(void);
void G_DoSaveGame(void);
void G_DoLoadGame(void);
extern mobj_t *tmthing;
}
#include "../platform/fluid_charge_rules.h"

using namespace doomcharge;
static_assert(cost(17)==0 && cost(18)==5 && cost(49)==15);
static_assert(affordableAge(4)==0 && affordableAge(5)==18 && affordableAge(15)==49);

namespace {
void check(bool value, const char *message) {
    if (value) return;
    std::fprintf(stderr,"Fluid Plasma: %s\n",message);
    std::exit(1);
}
player_t &player=players[0];
fp_presentation_t snapshot() {
    fp_presentation_t result{};
    check(P_FluidPlasmaPresentation(&player,&result)!=0,"plasma presentation available");
    return result;
}
void pureRules() {
    for (int cells=minCells;cells<=maxCells;++cells) {
        const int age=affordableAge(cells);
        check(cost(age)<=cells && (age==maxChargeTics || cost(age+1)>cells),"maximal affordable age");
    }
    Charge charge;
    Input input{true,true,true,false,true,true,15};
    tick(charge,input);
    check(charge.phase==Phase::Charging && charge.age==0,"press starts at zero");
    input.pressed=false;
    input.released=true;
    tick(charge,input);
    check(charge.phase==Phase::Idle && blocksPrimary(charge),"early release keeps primary latch");
    input.primaryHeld=false;
    tick(charge,input);
    check(!blocksPrimary(charge),"physical primary release clears latch");
    input.released=false;
    input.pressed=true;
    tick(charge,input);
    charge.selected=Profile::Ion;
    input.pressed=false;
    for (int i=0;i<80;++i) tick(charge,input);
    check(charge.age==maxChargeTics && charge.locked==Profile::Thermal,"full hold and locked profile");
    input.cells=10;
    tick(charge,input);
    check(charge.age==affordableAge(10),"cell loss clamps a live charge");
    input.released=true;
    input.held=false;
    tick(charge,input);
    check(charge.phase==Phase::ReleasePending,"affordable partial release");
    beginRecovery(charge);
    input.primaryHeld=true;
    for (int i=0;i<recoveryTics;++i) tick(charge,input);
    check(charge.phase==Phase::Idle && blocksPrimary(charge),"recovery finishes with primary held");
    input.primaryHeld=false;
    tick(charge,input);
    input.pressed=input.held=true;
    input.released=false;
    input.cells=4;
    tick(charge,input);
    check(!blocksPrimary(charge),"low reserve cannot start a charge");
}

void event(evtype_t type,int button=0) {
    event_t value{type,button,0,0};
    D_PostEvent(&value);
    D_ProcessEvents();
}
void advance(int tics) {
    for (int i=0;i<tics;++i) {
        P_FluidPlasmaTick(&player);
        if (!paused) P_MovePsprites(&player);
    }
}
void equip(weapontype_t weapon) {
    player.readyweapon=weapon;
    player.pendingweapon=wp_nochange;
    player.weaponowned[weapon]=true;
    auto &psp=player.psprites[ps_weapon];
    psp.state=&states[weaponinfo[weapon].readystate];
    psp.tics=psp.state->tics;
    player.cmd.buttons=0;
}
void beginCharge(int tics) {
    event(ev_mouse,0);
    event(ev_mouse,2);
    advance(tics+1);
}
int impacts;
bool thermalNestedMove;
wp_damage_kind_t lastKind=WP_OTHER;
void hit(const wp_damage_event_t *damage) {
    if (damage->kind!=WP_PLASMA_ION && damage->kind!=WP_PLASMA_THERMAL) return;
    fp_projectile_t shot{};
    check(damage->dischargeId && P_FluidPlasmaProjectile(damage->inflictor,&shot),"metadata at first collision");
    check(damage->weapon==wp_plasma && damage->projectileType==MT_PLASMA,"confirmed plasma event");
    ++impacts;
    lastKind=damage->kind;
    if (thermalNestedMove && damage->kind==WP_PLASMA_THERMAL) {
        // A hit can synchronously wake an actor and run its movement action.
        auto *target=damage->target;
        check(P_TryMove(target,target->x,target->y+24*FRACUNIT),"nested move on Thermal contact");
    }
}
mobj_t *findActor(mobjtype_t type,fixed_t x,fixed_t y) {
    for (auto *t=thinkercap.next;t!=&thinkercap;t=t->next) {
        if (t->function.acp1!=reinterpret_cast<actionf_p1>(P_MobjThinker)) continue;
        auto *actor=reinterpret_cast<mobj_t *>(t);
        if (actor->type==type && actor->x==x && actor->y==y) return actor;
    }
    return nullptr;
}
mobj_t *inFlight() {
    for (auto *t=thinkercap.next;t!=&thinkercap;t=t->next) {
        if (t->function.acp1!=reinterpret_cast<actionf_p1>(P_MobjThinker)) continue;
        auto *actor=reinterpret_cast<mobj_t *>(t);
        fp_projectile_t shot{};
        if ((actor->flags&MF_MISSILE) && P_FluidPlasmaProjectile(actor,&shot)) return actor;
    }
    return nullptr;
}
void save() {
    char description[]="FLUID PLASMA";
    G_SaveGame(6,description);
    G_DoSaveGame();
}
void load(char *file) {
    G_LoadGame(file);
    G_DoLoadGame();
    gameaction=ga_nothing;
}
std::vector<char> saveBytes() {
    std::ifstream stream("doomsav6.dsg",std::ios::binary);
    return {std::istreambuf_iterator<char>(stream),{}};
}
void loadBytes(const std::vector<char> &bytes) {
    char file[]="plasma-variant.dsg";
    std::ofstream stream(file,std::ios::binary);
    stream.write(bytes.data(),bytes.size());
    stream.close();
    load(file);
}
void integration() {
    R_BeforeTic=nullptr;
    p_fluid_plasma=p_fluid_plasma_assets=1;
    G_InitNew(sk_medium,1,1);
    check(P_FluidPlasmaEnabled() && !P_FluidAmmoEnabled(),"independent eligibility");
    p_fluid_ammunition=p_fluid_ammo_assets=1;
    equip(wp_shotgun);
    event(ev_mouse,2);
    P_FluidAmmoTick(&player);
    check(P_FluidAmmoSwitching(&player) && !P_FluidPlasmaOwnsAlt(&player),"shotgun owns alternate");
    equip(wp_plasma);
    player.ammo[am_cell]=60;
    event(ev_mouse,2);
    advance(1);
    check(snapshot().phase==FP_IDLE,"held alternate cannot start on weapon switch");

    event(ev_mouse,0);event(ev_mouse,2);event(ev_mouse,0);
    advance(1);
    check(snapshot().phase==FP_IDLE && player.ammo[am_cell]==60,"same-tic tap");
    beginCharge(minChargeTics);
    paused=true;
    advance(40);
    check(snapshot().age==minChargeTics,"paused charge");
    paused=false;
    event(ev_ammo_input_block,1);event(ev_mouse,0);
    advance(1);
    check(snapshot().phase==FP_IDLE && player.ammo[am_cell]==60,"focus cancellation");
    beginCharge(minChargeTics);
    event(ev_mouse,3);
    menuactive=true;
    event(ev_mouse,1);
    menuactive=false;
    player.cmd.buttons=BT_ATTACK;
    advance(1);
    check(snapshot().phase==FP_IDLE && player.ammo[am_cell]==60,"menu release cancels and latches same-tic primary");
    event(ev_mouse,0);
    player.cmd.buttons=0;
    advance(1);
    beginCharge(minChargeTics);
    player.pendingweapon=wp_pistol;
    advance(1);
    event(ev_mouse,0);
    check(player.ammo[am_cell]==60,"weapon change costs zero cells");
    equip(wp_plasma);
    event(ev_plasma_profile);
    advance(1);
    check(snapshot().selectedProfile==FP_ION,"native profile event selects Ion");

    const auto x=player.mo->x,y=player.mo->y;
    auto *ionTarget=P_SpawnMobj(x+24*FRACUNIT,y,ONFLOORZ,MT_POSSESSED);
    ionTarget->health=900;
    player.mo->angle=0;
    P_WeakpointImpact=hit;
    beginCharge(minChargeTics);
    event(ev_plasma_profile);
    advance(1);
    check(snapshot().activeProfile==FP_ION,"charge ignores mode request");
    player.cmd.buttons=BT_ATTACK;
    event(ev_mouse,0);
    advance(1);
    check(impacts==1 && lastKind==WP_PLASMA_ION && P_FluidIonStunned(ionTarget),"immediate native impact applies Ion");
    check(snapshot().phase==FP_RECOVERY && player.ammo[am_cell]==60-cost(minChargeTics+1),"one charge cost");
    const int ionCells=player.ammo[am_cell];
    advance(recoveryTics+1);
    check(impacts==1 && player.ammo[am_cell]==ionCells,"held primary cannot fire through recovery");
    player.cmd.buttons=0;
    advance(1);

    P_CombatConfigure(1,0);
    P_CombatConfigureDot(1);
    event(ev_plasma_profile);advance(1);
    auto *thermalTarget=P_SpawnMobj(x,y+24*FRACUNIT,ONFLOORZ,MT_TROOP);
    thermalTarget->health=900;
    player.mo->angle=ANG90;
    beginCharge(maxChargeTics);
    event(ev_mouse,0);advance(1);
    check(lastKind==WP_PLASMA_THERMAL && impacts==2 && P_CombatDotKind(thermalTarget)==COMBAT_THERMAL,
        "one Thermal impact starts the existing elemental stream");
    check(player.ammo[am_cell]==ionCells-maxCells,"full charge debits 15 cells");
    auto *crossing=inFlight();
    check(crossing!=nullptr,"Thermal continues through the first target");
    if (thermalNestedMove) {
        check(thermalTarget->y==y+48*FRACUNIT,"nested move completes");
        check(tmthing==crossing,"projectile retains its collision state after a nested move");
        std::puts("PASS Thermal plasma through a target that moves during contact");
        std::exit(0);
    }
    P_RemoveMobj(crossing);
    advance(recoveryTics+1);

    check(P_TeleportMove(player.mo,x,y-96*FRACUNIT),"clear firing position");
    player.mo->angle=ANG180;
    beginCharge(minChargeTics);
    event(ev_mouse,0);advance(1);
    check(inFlight()!=nullptr && impacts==2,"one in-flight charged projectile");
    advance(recoveryTics+1);
    event(ev_plasma_profile);advance(1);
    beginCharge(minChargeTics);
    const auto cells=player.ammo[am_cell];
    P_FluidAmmoGive(&player,12);
    auto director=ED_DefaultConfig();
    director.enabled=director.monsters=1;director.seed=404;
    ED_Configure(&director);
    const size_t directorBytes=ED_Save(nullptr);
    P_AcidConfigure(1);
    P_IncendiaryConfigure(1);
    auto *barrel=P_SpawnMobj(x,y+48*FRACUNIT,ONFLOORZ,MT_BARREL);
    P_AcidBarrelDamaged(barrel,player.mo,barrel->health,barrel->health-1);
    auto *oil=P_SpawnMobj(x,y+64*FRACUNIT,ONFLOORZ,MT_MISC77);
    P_IncendiaryDamage(oil,player.mo,player.mo,1);
    sectors[0].floor_xoffs=3*FRACUNIT;
    save();
    auto bytes=saveBytes();
    check(bytes.size()>P_FluidPlasmaSave(nullptr)+P_FluidAmmoSave(nullptr),"saved native trailers");
    char saved[]="doomsav6.dsg";
    load(saved);
    auto *ion=findActor(MT_POSSESSED,x+24*FRACUNIT,y);
    auto *thermal=findActor(MT_TROOP,x,y+24*FRACUNIT);
    fp_projectile_t shot{};
    auto *projectile=inFlight();
    check(snapshot().phase==FP_IDLE && snapshot().selectedProfile==FP_ION && player.ammo[am_cell]==cells,
        "load preserves selection and cells, discards unfinished charge");
    check(projectile && projectile->target==player.mo && P_FluidPlasmaProjectile(projectile,&shot) &&
        shot.profile==FP_THERMAL && shot.chargeAge==minChargeTics,"in-flight identity and owner restore");
    check(ion && P_FluidIonStunned(ion) && thermal && P_CombatDotKind(thermal)==COMBAT_THERMAL,
        "both actor statuses restore");
    check(P_FluidAmmoReserve(&player)==12 && P_AcidPoolCount()>0 && P_IncendiaryPoolCount()>0 &&
        sectors[0].floor_xoffs==3*FRACUNIT && ED_Save(nullptr)==directorBytes,"other native trailers restore");
    event(ev_mouse,2);advance(1);
    check(snapshot().phase==FP_IDLE,"holding alternate across load cannot start another charge");
    event(ev_mouse,0);

    const int remaining=P_FluidIonRemaining(ion);
    const auto savedLevelTime=leveltime;
    ++leveltime;
    P_CombatConfirmed(ion,player.mo,COMBAT_ION,1,-1);
    check(P_FluidIonRemaining(ion)==remaining-1,"Ion cannot extend an active stun");
    leveltime=savedLevelTime+remaining;
    check(!P_FluidIonStunned(ion),"Ion expires at its native tic deadline");
    P_CombatConfirmed(ion,player.mo,COMBAT_ION,1,-1);
    check(!P_FluidIonStunned(ion),"Ion recovery immunity rejects an immediate repeat");
    auto *boss=P_SpawnMobj(x+120*FRACUNIT,y,ONFLOORZ,MT_CYBORG);
    P_CombatConfirmed(boss,player.mo,COMBAT_ION,1,-1);
    check(!P_FluidIonStunned(boss),"protected boss stays active");
    P_CombatConfigureDot(0);
    P_CombatConfirmed(thermal,player.mo,COMBAT_THERMAL,1,-1);
    check(!P_CombatDotKind(thermal) && P_CombatVisualKind(thermal)==COMBAT_THERMAL,
        "Thermal cosmetic effect works with gameplay DoT off");
    P_CombatConfigureDot(1);

    const auto fpSize=P_FluidPlasmaSave(nullptr);
    auto bad=bytes;
    bad[bad.size()-fpSize+7]=char(255);
    loadBytes(bad);
    check(snapshot().selectedProfile==FP_THERMAL && P_FluidAmmoReserve(&player)==12,"invalid profile cannot hide FA01");
    bad=bytes;bad[bad.size()-fpSize+4]=char(9);
    loadBytes(bad);
    check(snapshot().selectedProfile==FP_THERMAL && P_FluidAmmoReserve(&player)==12,"unsupported FP01 version");
    bad=bytes;bad.pop_back();
    loadBytes(bad);
    check(snapshot().selectedProfile==FP_THERMAL && P_FluidAmmoReserve(&player)==12,"truncated FP01");
    const std::array<char,4> wpMarker{'W','P','0','1'};
    const auto marker=std::find_end(bytes.begin(),bytes.end(),wpMarker.begin(),wpMarker.end());
    check(marker!=bytes.end() && marker-bytes.begin()>=8,"WP01 trailer found");
    const auto markerOffset=static_cast<size_t>(marker-bytes.begin());
    auto word=[&](size_t offset) {
        uint32_t value=0;
        for (int i=0;i<4;++i) value|=uint32_t(static_cast<unsigned char>(bytes.at(offset+i)))<<(8*i);
        return value;
    };
    const auto wpStart=markerOffset+4-word(markerOffset-4);
    check(word(wpStart)==9,"WP01 v9 used for plasma sidecars");
    bad=bytes;
    for (unsigned i=0;i<word(wpStart+4);++i) {
        const auto record=wpStart+8+i*256;
        if (word(record+4)==WP_PLASMA_THERMAL) bad.at(record+244)=0;
    }
    loadBytes(bad);
    check(!inFlight() && P_FluidAmmoReserve(&player)==12,"invalid charge age discards projectile metadata");
    bad=bytes;bad.at(wpStart)=char(99);
    loadBytes(bad);
    check(!inFlight() && P_FluidAmmoReserve(&player)==12,"unsupported WP01 version preserves outer trailers");

    bytes.resize(bytes.size()-fpSize);
    loadBytes(bytes);
    check(snapshot().selectedProfile==FP_THERMAL && P_FluidAmmoReserve(&player)==12,"FA01-only trailer");
    bytes.resize(bytes.size()-P_FluidAmmoSave(nullptr));
    loadBytes(bytes);
    check(!P_FluidAmmoReserve(&player),"legacy save without player trailers");

    p_fluid_plasma=0;
    check(!P_FluidIonStunned(findActor(MT_POSSESSED,x+24*FRACUNIT,y)),"disablement removes Ion authority");
    player.mo->angle=ANG180;
    player.ammo[am_cell]=60;
    const int before=player.ammo[am_cell];
    A_FirePlasma(&player,&player.psprites[ps_weapon]);
    check(player.ammo[am_cell]==before-1,"ordinary plasma uses one cell");
    equip(wp_bfg);
    A_FireBFG(&player,&player.psprites[ps_weapon]);
    check(player.ammo[am_cell]==before-1-40,"BFG retains native cost");
    std::puts("PASS Fluid Plasma native input, immediate impact, elemental status and save compatibility");
    std::exit(0);
}
}

int main(int argc,char **argv) {
    pureRules();
    if (argc==1) return 0;
    thermalNestedMove=argc==4 && std::strcmp(argv[3],"--thermal-nested-move")==0;
    if (argc!=3 && !thermalNestedMove) return 2;
    char app[]="fluid-plasma-test",fluid[]="-fluidweapons",pack[]="test-pack";
    char iwad[]="-iwad",file[]="-file",warp[]="-warp",one[]="1",checkMap[]="-checkbigmap";
    char noMusic[]="-nomusic",noSound[]="-nosound",config[]="-config",cfg[]="plasma-test.cfg";
    char *args[]={app,iwad,argv[1],file,argv[2],warp,one,checkMap,noMusic,noSound,config,cfg,fluid,pack};
    myargc=sizeof(args)/sizeof(args[0]);
    myargv=args;
    R_BeforeTic=integration;
    D_DoomMain();
    return 1;
}
