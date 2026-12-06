// Isolated native integration test. The actual WCF, ammo and bleeding objects
// are linked, while external platform/session services use minimal fixtures.
#include <cassert>
#include <cstdio>
#include <cstring>
#include <vector>
#include "../platform/bolo_cut_art.h"
extern "C" {
#include "doomstat.h"
#include "p_local.h"
#include "p_ammunition.h"
#include "p_weapon_categories.h"
#include "p_bolo_rules.h"
#include "p_abyssal.h"
#include "p_wcf_energy.h"
#include "d_event.h"
player_t players[MAXPLAYERS]{};
GameMode_t gamemode=commercial;
gamestate_t gamestate=GS_LEVEL;
boolean netgame=false,deathmatch=false,demoplayback=false,demorecording=false,menuactive=false,paused=false,automapactive=false;
int lan_session=0,arcade_active=0,r_photoactive=0,consoleplayer=0,gameepisode=1,gamemap=1,leveltime=0;
thinker_t thinkercap{};
state_t states[NUMSTATES]{};
int P_FluidWeaponsEnabled(void){return 1;}
void P_MobjThinker(mobj_t*){}
int P_AbyssalId(const mobj_t*){return 0;}
// End-of-discharge fixture has no world actors, plasma or sight queries.
// Fail rather than simulate unexpected gameplay calls.
int totalkills=0,bmapwidth=0,bmapheight=0,p_fluid_plasma_fx=0;
fixed_t bmaporgx=0,bmaporgy=0;
mobj_t **blocklinks=nullptr;
boolean P_BlockThingsIterator(int,int,boolean(*)(mobj_t*)){assert(false);return false;}
boolean P_CheckSight(mobj_t*,mobj_t*){assert(false);return false;}
int P_Random(void){assert(false);return 0;}
int P_FluidPlasmaEnabled(void){return 0;}
int P_AbyssalDeflect(mobj_t*,int){assert(false);return 0;}
void P_DamageMobjWeakpoint(const wp_damage_event_t*){assert(false);}

}
static int reload1Count=0,reload2Count=0;
static int cue(const char *sound){if(!std::strcmp(sound,"wcf/srsg/reload1"))++reload1Count;if(!std::strcmp(sound,"wcf/srsg/reload2"))++reload2Count;return 1;}
static void ready(player_t &p,weapontype_t w){p.readyweapon=w;p.pendingweapon=wp_nochange;p.psprites[ps_weapon].state=&states[weaponinfo[w].readystate];p.psprites[ps_weapon].tics=1;}
static void cycle(player_t &p){p.cmd.buttons=BT_CHANGE|(wp_shotgun<<BT_WEAPONSHIFT);assert(P_WcfSelectionTick(&p));auto next=p.pendingweapon;assert(next!=wp_nochange);P_FluidAmmoTick(&p);P_WcfCommit(&p);ready(p,next);p.cmd.buttons=0;P_WcfSelectionTick(&p);}
static void toggle(player_t &p,int duration){P_FluidAmmoInput(0,1);P_FluidAmmoInput(1,1);P_FluidAmmoTick(&p);assert(P_FluidAmmoBlocksAttack(&p));for(int i=0;i<duration;i++)P_FluidAmmoTick(&p);P_FluidAmmoInput(0,1);assert(!P_FluidAmmoBlocksAttack(&p));}
static wp_damage_event_t shot(mobj_t &source,mobj_t &target,int type,int bolo,int bleed){target={};target.type=(mobjtype_t)type;target.flags=MF_SHOOTABLE|MF_COUNTKILL;target.health=90;P_WeakpointBeginSrsgShot(&source,bolo,bleed);wp_damage_event_t e{};e.source=&source;e.target=&target;e.eligible=1;e.dischargeId=P_WeakpointDischarge(&source);return e;}
int main(){
    static_assert(BOLO_TRACE_COUNT==2&&BOLO_TRACE_DAMAGE_0+BOLO_TRACE_DAMAGE_1==BOLO_BASE_DAMAGE);
    static_assert(BOLO_TRACE_DAMAGE_0>0&&BOLO_TRACE_DAMAGE_1>0);
    using namespace doom_bolo_cut;
    static_assert(sample(0,0)!=Empty&&sample(99,99)==Empty);
    int core=0,visible=0;for(auto a:wallAlpha){core+=a==245;visible+=a>0;}
    assert(core>=10&&visible>core&&visible<int(wallAlpha.size()));
    thinkercap.next=thinkercap.prev=&thinkercap;
    auto &p=players[0];p.health=100;p.playerstate=PST_LIVE;
    p.weaponowned[wp_shotgun]=p.weaponowned[wp_supershotgun]=p.weaponowned[wp_pistol]=true;
    p.maxammo[am_shell]=50;p.ammo[am_shell]=30;
    P_WcfReset();P_FluidAmmoReset();P_WcfConfigure(1,(1u<<5)|(1u<<6)|(1u<<9));p_fluid_ammunition=p_fluid_ammo_assets=1;
    auto *d=P_WcfDefinition(9);assert(d&&d->host==wp_shotgun&&d->pickupActor==MT_SHOTGUN&&d->pickupMapType==2001);
    assert(P_WcfAcquire(&p,wp_shotgun,9,1));
    ready(p,wp_shotgun);cycle(p);assert(p.readyweapon==wp_shotgun&&P_WcfActive(&p)==9);
    assert(P_FluidAmmoSelected(&p)==FA_BIRDSHOT);assert(P_BoloGive(&p,99)==12);assert(P_BoloGive(&p,1)==0);
    p.backpack=true;assert(P_BoloGive(&p,99)==12&&P_BoloReserve(&p)==24);p.backpack=false;
    assert(P_HellfireGive(&p,6)==6);assert(P_FluidAmmoGive(&p,7)==7);
    int birdTicks=P_WcfStateTics(&p,S_SGUN7,5);assert(birdTicks==8);
    toggle(p,BOLO_SWITCH_DURATION);assert(P_FluidAmmoSelected(&p)==FA_BOLO&&P_WcfStateTics(&p,S_SGUN7,5)==2*birdTicks);
    assert(P_BoloConsume(&p)&&P_BoloReserve(&p)==11&&p.ammo[am_shell]==30);
    assert(!P_HellfireConsume(&p));fa_hud_t hud{};assert(P_FluidAmmoGetHud(&p,&hud)&&hud.selected==FA_BOLO&&hud.reserve==11&&hud.alternateReserve==30);
    cycle(p);assert(p.readyweapon==wp_supershotgun&&P_WcfActive(&p)==0);toggle(p,FA_SSG_SWITCH_DURATION);assert(P_FluidAmmoSelected(&p)==FA_HELLFIRE&&!P_BoloConsume(&p));cycle(p);assert(p.readyweapon==wp_shotgun&&P_FluidAmmoSelected(&p)==FA_BUCKSHOT);toggle(p,FA_SWITCH_DURATION);assert(P_FluidAmmoSelected(&p)==FA_SLUG);cycle(p);assert(P_WcfActive(&p)==9&&P_FluidAmmoSelected(&p)==FA_BOLO);
    // The relocated animation uses only native SG states and preserves timing and reload cues.
    R_WcfWeaponSound=cue;
    int boloTics=0;for(int st=S_SGUN1;st<=S_SGUN9;++st)boloTics+=P_WcfStateTics(&p,st,99);
    assert(boloTics==62);
    for(auto st:{S_SGUN5,S_SGUN8}){p.psprites[ps_weapon].state=&states[st];for(int t=P_WcfStateTics(&p,st,99)-1;t>=0;--t){p.psprites[ps_weapon].tics=t;P_WcfTickSound(&p);}}
    assert(reload1Count==1&&reload2Count==1);R_WcfWeaponSound=nullptr;ready(p,wp_shotgun);
    // Independently selected modes and reserves survive current and legacy saves.
    auto bytes=P_FluidAmmoSave(nullptr);std::vector<unsigned char> data(bytes);assert(P_FluidAmmoSave(data.data())==bytes);
    P_FluidAmmoReset();assert(P_BoloReserve(&p)==0);assert(P_FluidAmmoLoad(data.data(),data.size())==bytes);assert(P_BoloReserve(&p)==11&&P_HellfireReserve(&p)==6&&P_FluidAmmoReserve(&p)==7&&P_FluidAmmoSelected(&p)==FA_BOLO);
    auto legacy=data;legacy.resize(legacy.size()-(7+MAXPLAYERS*2));assert(P_FluidAmmoLoad(legacy.data(),legacy.size())==legacy.size());assert(P_BoloReserve(&p)==0&&P_FluidAmmoSelected(&p)==FA_BIRDSHOT&&P_HellfireReserve(&p)==6);
    assert(P_FluidAmmoLoad(data.data(),data.size())==bytes);
    auto bad=data;bad.back()=255;assert(P_FluidAmmoLoad(bad.data(),bad.size())==bytes);assert(P_BoloReserve(&p)==0&&P_HellfireReserve(&p)==6);
    assert(P_FluidAmmoLoad(data.data(),data.size()-2)==data.size()-2&&P_BoloReserve(&p)==0&&P_HellfireReserve(&p)==6);
    P_FluidAmmoLoad(data.data(),data.size());
    // Cancellation before commit on a same-host module switch.
    P_FluidAmmoInput(0,1);P_FluidAmmoInput(1,1);P_FluidAmmoTick(&p);assert(P_FluidAmmoSwitching(&p));cycle(p);assert(P_WcfActive(&p)==0&&P_FluidAmmoSelected(&p)==FA_HELLFIRE&&!P_FluidAmmoSwitching(&p));cycle(p);assert(P_FluidAmmoSelected(&p)==FA_SLUG);cycle(p);assert(P_FluidAmmoSelected(&p)==FA_BOLO);P_FluidAmmoInput(0,1);
    p.ammo[am_shell]=0;assert(P_FluidAmmoShotgunAvailable(&p)&&P_FluidAmmoSelectedAvailable(&p)&&P_FluidAmmoSuperAvailable(&p));p_bolo_enabled=0;assert(P_FluidAmmoSelected(&p)==FA_BIRDSHOT&&!P_FluidAmmoShotgunAvailable(&p)&&P_FluidAmmoSuperAvailable(&p));p.ammo[am_shell]=1;assert(!P_FluidAmmoSelectedAvailable(&p)&&!P_FluidAmmoShotgunAvailable(&p));p.ammo[am_shell]=2;assert(P_FluidAmmoSelectedAvailable(&p)&&P_FluidAmmoShotgunAvailable(&p));p_bolo_enabled=1;
    // All supported Doom 1 modes: conversion only from map-placed SG, not SSG or monster drops.
    for(auto mode:{shareware,registered,retail,commercial}){
        gamemode=mode;assert(P_WcfModuleAvailable(9)&&P_BoloEnabled());
        mobj_t pickup{};pickup.type=MT_SHOTGUN;pickup.spawnpoint.type=2001;pickup.flags=MF_SPECIAL;
        P_WcfPickupChance(100);assert(P_WcfPickupVariant(&pickup)==9);
        P_WcfPickupChance(0);assert(P_WcfPickupVariant(&pickup)==0);
        P_WcfPickupChance(25);int converted=0;
        for(int i=0;i<1000;++i){pickup.spawnpoint.x=i;auto id=P_WcfPickupVariant(&pickup);assert(id==0||id==9);assert(P_WcfPickupVariant(&pickup)==id);converted+=id==9;}
        assert(converted>180&&converted<320);
        P_WcfPickupChance(100);pickup.flags|=MF_DROPPED;assert(P_WcfPickupVariant(&pickup)==0);
        pickup.flags=MF_SPECIAL;pickup.type=MT_SUPERSHOTGUN;pickup.spawnpoint.type=82;assert(P_WcfPickupVariant(&pickup)==0);
        if(mode!=commercial){assert(!P_HellfireEnabled());cycle(p);assert(p.readyweapon==wp_shotgun&&P_WcfActive(&p)==0);cycle(p);assert(P_WcfActive(&p)==9);toggle(p,BOLO_SWITCH_DURATION);assert(P_FluidAmmoSelected(&p)==FA_BIRDSHOT);toggle(p,BOLO_SWITCH_DURATION);assert(P_FluidAmmoSelected(&p)==FA_BOLO);}
    }
    gamemode=commercial;P_WcfPickupChance(25);
    // Current WV01 roundtrip, and old v3 module-only SSG carrier migration.
    auto wbytes=P_WcfSave(nullptr);std::vector<unsigned char> wsave(wbytes);P_WcfSave(wsave.data());assert(wsave[4]==4);
    assert(P_WcfLoad(wsave.data(),wbytes)==wbytes&&P_WcfActive(&p)==9);
    auto old=wsave;old[4]=3;old[7+4+wp_shotgun]=0;old[7+4+wp_supershotgun]=9;
    old[7+4+NUMWEAPONS+2]=(1u<<wp_supershotgun)&255;old[7+4+NUMWEAPONS+3]=(1u<<wp_supershotgun)>>8;
    p.weaponowned[wp_shotgun]=false;ready(p,wp_supershotgun);
    assert(P_WcfLoad(old.data(),old.size())==old.size());assert(p.readyweapon==wp_shotgun&&P_WcfActive(&p)==9&&p.weaponowned[wp_shotgun]&&!p.weaponowned[wp_supershotgun]);
    // Conversion-only SG cannot be cycled to stock without acquiring it independently.
    gamemode=retail;p.cmd.buttons=BT_CHANGE|(wp_shotgun<<BT_WEAPONSHIFT);assert(P_WcfSelectionTick(&p)&&p.pendingweapon==wp_nochange);p.cmd.buttons=0;P_WcfSelectionTick(&p);gamemode=commercial;
    // A converted-only SG does not unlock stock SG; a later original pickup does.
    assert(P_WcfAcquire(&p,wp_shotgun,0,1));p.weaponowned[wp_supershotgun]=true;
    // Pickup hashing, caps and compatibility fallback.
    mobj_t box{};box.sprite=SPR_SBOX;box.spawnpoint.type=2049;box.spawnpoint.x=64;p_bolo_chance=0;assert(!P_BoloBoxBonus(&box));p_bolo_chance=25;int sum=0;for(int i=0;i<1000;i++){box.spawnpoint.x=i;int a=P_BoloBoxBonus(&box);assert(a==P_BoloBoxBonus(&box));assert(a==0||a==4);sum+=a;}assert(sum>0);box.flags=MF_DROPPED;assert(!P_BoloBoxBonus(&box));netgame=true;assert(!P_BoloEnabled()&&!P_WcfActive(&p));netgame=false;
    // Real module selection for both pistol variants.
    assert(P_WcfAcquire(&p,wp_pistol,5,1));p.weaponowned[wp_chaingun]=true;assert(P_WcfAcquire(&p,wp_chaingun,6,1));ready(p,wp_pistol);
    auto pistolCycle=[&](){p.cmd.buttons=BT_CHANGE|(wp_pistol<<BT_WEAPONSHIFT);assert(P_WcfSelectionTick(&p));P_WcfCommit(&p);ready(p,wp_pistol);p.cmd.buttons=0;P_WcfSelectionTick(&p);};
    pistolCycle();assert(P_WcfActive(&p)==5&&!P_WcfSemiAuto(&p));p.psprites[ps_weapon].state=&states[S_PISTOL2];p.psprites[ps_weapon].tics=2;auto a=P_WcfSprite(&p);P_WcfShot(&p);assert(std::strcmp(a,P_WcfSprite(&p))!=0);P_WcfShot(&p);assert(!std::strcmp(a,P_WcfSprite(&p)));ready(p,wp_chaingun);p.cmd.buttons=BT_CHANGE|(wp_chaingun<<BT_WEAPONSHIFT);assert(P_WcfSelectionTick(&p));P_WcfCommit(&p);ready(p,wp_chaingun);p.cmd.buttons=0;P_WcfSelectionTick(&p);assert(P_WcfActive(&p)==6&&P_WcfSemiAuto(&p));
    // Source-confirmed hit application; no extra stack or effect on misses.
    p_wp_bleeding=1;leveltime=1;mobj_t source{};source.player=&p;p.mo=&source;
    mobj_t imp{},baron{},spectre{},mechanical{},human{},disabled{},bloodless{};
    auto e=shot(source,imp,MT_TROOP,1,1);assert(P_WeakpointBoloTraceActive(&source)&&!P_WeakpointBoloTraceActive(&imp)&&!P_WeakpointBoloTraceActive(nullptr));P_WeakpointBoloHit(&e,90,90);assert(P_WeakpointBleedTier(&imp)==0);P_WeakpointBoloHit(&e,100,90);assert(P_WeakpointBleedTier(&imp)==3);
    e=shot(source,baron,MT_BRUISER,1,1);P_WeakpointBoloHit(&e,100,90);assert(P_WeakpointBleedTier(&baron)==2);P_WeakpointBoloHit(&e,100,90);assert(P_WeakpointBleedTier(&baron)==2);
    mobj_t second{};second.type=MT_TROOP;second.flags=MF_SHOOTABLE|MF_COUNTKILL;second.health=90;
    auto e2=e;e2.target=&second;P_WeakpointBoloHit(&e2,100,90);assert(P_WeakpointBleedTier(&second)==3);P_WeakpointBeginSrsgShot(&source,1,1);e.dischargeId=P_WeakpointDischarge(&source);P_WeakpointBoloHit(&e,100,90);assert(P_WeakpointBleedTier(&baron)==3);
    e=shot(source,spectre,MT_SHADOWS,1,1);P_WeakpointBoloHit(&e,100,90);assert(!P_WeakpointBleedTier(&spectre));e=shot(source,mechanical,MT_CYBORG,1,1);P_WeakpointBoloHit(&e,100,90);assert(!P_WeakpointBleedTier(&mechanical));
    e=shot(source,human,MT_POSSESSED,1,1);P_WeakpointBoloHit(&e,100,90);assert(P_WeakpointBleedTier(&human)==3);e=shot(source,disabled,MT_TROOP,1,0);P_WeakpointBoloHit(&e,100,90);assert(!P_WeakpointBleedTier(&disabled));e=shot(source,bloodless,MT_TROOP,1,1);bloodless.flags|=MF_NOBLOOD;P_WeakpointBoloHit(&e,100,90);assert(!P_WeakpointBleedTier(&bloodless));
    assert(P_WeakpointBoloTraceActive(&source));
    P_WeakpointBeginSrsgShot(&source,1,0);assert(P_WeakpointBoloTraceActive(&source));
    P_WeakpointBeginSrsgShot(&source,0,1);assert(!P_WeakpointBoloTraceActive(&source));
    P_WeakpointBeginSrsgShot(&source,1,1);P_WeakpointEndShot();assert(!P_WeakpointBoloTraceActive(&source));
    p_wp_bleeding=0;assert(!P_WeakpointBleedTier(&human));
    std::puts("SRSG native integration assertions passed");
}
