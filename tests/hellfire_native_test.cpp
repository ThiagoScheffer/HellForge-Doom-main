/* Execute the real native ammunition/status implementation with isolated engine services. */
extern "C" {
#include "p_ammunition.h"
#include "p_abyssal.h"
#include "p_weakpoints.h"
#include "doomstat.h"
#include "p_local.h"
#include "d_event.h"
}
#include <cassert>
#include <cstring>
#include <cstdio>
#include <vector>
extern "C" {
GameMode_t gamemode=commercial; gamestate_t gamestate=GS_LEVEL;
int arcade_active=0,consoleplayer=0,gameepisode=1,gamemap=7,lan_session=0,leveltime=0,r_photoactive=0;
boolean automapactive=false,deathmatch=false,demoplayback=false,demorecording=false,menuactive=false,netgame=false,paused=false;
player_t players[MAXPLAYERS]={}; state_t states[NUMSTATES]={}; weaponinfo_t weaponinfo[NUMWEAPONS]={}; thinker_t thinkercap={};
int P_FluidWeaponsEnabled(){return 1;}
int P_HudAmmoNotice(const char*,unsigned,int){return 1;}
static const mobj_t *resistant=nullptr;
int P_AbyssalId(const mobj_t *a){return a==resistant?ABYSSAL_GHOUL:0;}
void P_MobjThinker(mobj_t*){}
static int hits=0,periodicHits=0,visuals=0;static mobj_t *lastSource=nullptr;
void P_DamageMobjHellfire(mobj_t *a,mobj_t *source,int damage,int periodic){++hits;periodicHits+=periodic;lastSource=source;a->health-=damage;if(a->health<=0)a->flags=(a->flags|MF_CORPSE)&~MF_SHOOTABLE;}
void (*P_CombatVisual)(mobj_t*,int)=+[](mobj_t*,int kind){assert(kind==17);++visuals;};
}
static void add(mobj_t &a,int type,int hp){a={};a.type=(mobjtype_t)type;a.health=hp;a.flags=MF_COUNTKILL|MF_SHOOTABLE;a.thinker.function.acp1=(actionf_p1)P_MobjThinker;a.thinker.next=&thinkercap;a.thinker.prev=thinkercap.prev;thinkercap.prev->next=&a.thinker;thinkercap.prev=&a.thinker;}
static player_t &p=players[0];
static void weapon(weapontype_t w){P_FluidAmmoCancel(&p);p.readyweapon=w;p.psprites[ps_weapon].state=&states[weaponinfo[w].readystate];}
static void request(){P_FluidAmmoInput(0,1);P_FluidAmmoInput(1,1);P_FluidAmmoTick(&p);}
static void ticks(int n){while(n--){++leveltime;P_FluidAmmoTick(&p);}}
static void completeSwitch(int duration){request();assert(P_FluidAmmoSwitching(&p));ticks(duration);assert(!P_FluidAmmoSwitching(&p));}
static void discharge(mobj_t &source,mobj_t &target,int repeats=1){P_HellfireBegin(&source);for(int i=0;i<repeats;++i)assert(P_HellfireTraceHit(&source,&target,100));P_HellfireEnd();}
static void advance(int n){while(n--){++leveltime;P_HellfireTick();}}
int main(){
    thinkercap.next=thinkercap.prev=&thinkercap; p_fluid_ammunition=p_fluid_ammo_assets=1;
    p.health=100;p.pendingweapon=wp_nochange;p.weaponowned[wp_shotgun]=p.weaponowned[wp_supershotgun]=true;
    weaponinfo[wp_shotgun].readystate=S_SGUN;weaponinfo[wp_supershotgun].readystate=S_DSGUN;
    mobj_t source{},flesh{},metal{},boss{},dead{},second{};add(source,MT_PLAYER,100);source.player=&p;p.mo=&source;
    add(flesh,MT_TROOP,1000);add(metal,MT_BABY,1000);add(boss,MT_VILE,1000);add(dead,MT_TROOP,20);add(second,MT_TROOP,1000);resistant=&boss;
    assert(P_FluidAmmoSave(nullptr)==7+MAXPLAYERS*2);
    assert(P_HellfireGive(&p,100)==12&&P_HellfireReserve(&p)==12);
    assert(P_FluidAmmoGive(&p,100)==30);p.backpack=true;
    assert(P_HellfireGive(&p,100)==12&&P_HellfireReserve(&p)==24);assert(P_FluidAmmoGive(&p,100)==30);
    weapon(wp_shotgun);completeSwitch(FA_SWITCH_DURATION);assert(P_FluidAmmoUsingSlug(&p));assert(P_FluidAmmoConsume(&p));assert(P_FluidAmmoReserve(&p)==59);
    weapon(wp_supershotgun);assert(P_FluidAmmoSelected(&p)==FA_BUCKSHOT);assert(P_FluidAmmoSuperAvailable(&p));
    request();ticks(FA_SSG_SWITCH_COMMIT-1);assert(P_FluidAmmoSelected(&p)==FA_BUCKSHOT&&!P_HellfireConsume(&p));
    ticks(1);assert(P_FluidAmmoSelected(&p)==FA_HELLFIRE&&P_FluidAmmoBlocksAttack(&p));
    p.cmd.buttons=BT_ATTACK;ticks(FA_SSG_SWITCH_DURATION-FA_SSG_SWITCH_COMMIT);assert(P_FluidAmmoBlocksAttack(&p));assert(!P_HellfireConsume(&p));
    p.cmd.buttons=0;ticks(1);assert(P_HellfireConsume(&p));assert(P_HellfireReserve(&p)==22);assert(p.ammo[am_shell]==0);
    fa_hud_t hud{};assert(P_FluidAmmoGetHud(&p,&hud)&&hud.selected==FA_HELLFIRE&&hud.reserve==22&&hud.maximum==24);
    request();ticks(5);P_FluidAmmoCancel(&p);assert(P_FluidAmmoSelected(&p)==FA_HELLFIRE);
    weapon(wp_shotgun);assert(P_FluidAmmoSelected(&p)==FA_SLUG);weapon(wp_supershotgun);assert(P_FluidAmmoSelected(&p)==FA_HELLFIRE);
    assert(P_HellfireTraceHit(&source,&flesh,36)==0);discharge(source,flesh,7);assert(hits==1&&flesh.health==900);assert(P_HellfireBlind(&flesh));
    advance(35);assert(flesh.health==864&&periodicHits==1&&lastSource==&source);discharge(source,flesh);assert(flesh.health==764);
    advance(35);assert(P_HellfireBlind(&flesh)&&flesh.health==728);advance(35);assert(!P_HellfireBlind(&flesh));
    discharge(source,metal);assert(P_HellfireBlind(&metal));advance(35);assert(!P_HellfireBlind(&metal));
    discharge(source,boss);assert(boss.health==975&&!P_HellfireRemaining(&boss)&&!P_HellfireBlind(&boss));
    discharge(source,dead);assert(dead.health<=0&&P_HellfireCharred(&dead));P_HellfireForget(&dead);assert(!P_HellfireCharred(&dead));
    discharge(source,second);assert(P_HellfireBlind(&second));
    const int remaining=P_HellfireRemaining(&second);std::vector<unsigned char> save(P_FluidAmmoSave(nullptr));assert(P_FluidAmmoSave(save.data())==save.size());assert(!memcmp(save.data(),"FA01",4)&&!memcmp(save.data()+save.size()-4,"FA02",4));
    P_FluidAmmoReset();assert(P_HellfireReserve(&p)==0&&!P_HellfireBlind(&second));assert(P_FluidAmmoLoad(save.data(),save.size())==save.size());assert(P_HellfireReserve(&p)==22&&P_FluidAmmoReserve(&p)==59&&P_HellfireBlind(&second)&&P_HellfireRemaining(&second)==remaining);
    P_HellfireForget(&source);advance(35);assert(lastSource==nullptr);
    auto malformed=save;malformed[7+MAXPLAYERS*2+4]=255;assert(P_FluidAmmoLoad(malformed.data(),malformed.size())==malformed.size());assert(P_HellfireReserve(&p)==0&&P_FluidAmmoReserve(&p)==59&&!P_HellfireBlind(&second));
    assert(P_FluidAmmoLoad(save.data(),7+MAXPLAYERS*2)==7+MAXPLAYERS*2);assert(P_FluidAmmoReserve(&p)==59&&P_HellfireReserve(&p)==0);
    p_hellfire_chance=25; mobj_t box{};box.sprite=SPR_SBOX;box.spawnpoint.type=2046;int bonus=0;for(int i=0;i<2000;++i){box.spawnpoint.x=i;int a=P_HellfireBoxBonus(&box);assert(a==0||a==4);assert(P_HellfireBoxBonus(&box)==a);bonus+=a!=0;}assert(bonus>400&&bonus<600);box.flags=MF_DROPPED;assert(!P_HellfireBoxBonus(&box));
    mobj_t fan[6]{};for(auto &a:fan)add(a,MT_TROOP,1000);
    P_HellfireBegin(&source);for(int i=0;i<5;++i){assert(P_HellfireTraceHit(&source,&fan[i],100));assert(fan[i].health==900);assert(P_HellfireTraceHit(&source,&fan[i],100));assert(fan[i].health==900);}
    assert(P_HellfireTraceHit(&source,&fan[5],100)&&fan[5].health==1000);P_HellfireEnd();
    for(int i=0;i<5;++i)assert(P_HellfireBlind(&fan[i]));puts("PASS: five distinct Hellfire victims and one thermal application per victim per discharge");
    mobj_t mancubus{};add(mancubus,MT_FATSO,600);
    assert(!P_HellfireTraceActive(&source));P_HellfireBegin(&source);assert(P_HellfireTraceActive(&source));
    for(int i=0;i<FA_HELLFIRE_PELLETS;++i)assert(P_HellfireTraceHit(&source,&mancubus,FA_HELLFIRE_DAMAGE));
    P_HellfireEnd();assert(mancubus.health==280&&!P_HellfireTraceActive(&source));
    // FA02 must accept the stronger persisted damage, with no format bump.
    std::vector<unsigned char> stronger(P_FluidAmmoSave(nullptr));P_FluidAmmoSave(stronger.data());
    P_FluidAmmoReset();assert(P_FluidAmmoLoad(stronger.data(),stronger.size())==stronger.size());
    assert(P_HellfireBurning(&mancubus));advance(TICRATE);assert(mancubus.health==244);
    P_HellfireBegin(&source);assert(P_HellfireTraceHit(&source,&mancubus,FA_HELLFIRE_DAMAGE));P_HellfireEnd();
    assert(mancubus.health<=0&&P_HellfireCharred(&mancubus));
    puts("PASS: stock 600 HP Mancubus dies in two confirmed discharges; 36 HP/second burn and stronger FA02 restoration");
    netgame=true;assert(!P_HellfireEnabled()&&!P_HellfireGive(&p,5));netgame=false;gamemode=registered;assert(!P_HellfireEnabled());gamemode=commercial;
    assert(visuals>0);puts("PASS: native ammunition, switch/commit/release, reserve isolation, thermal status, FA01/FA02, box bonus and compatibility");
}
