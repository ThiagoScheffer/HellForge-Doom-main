// Focused regression: real notification and health-loss code, engine fixture adapters.
#include <cassert>
#include "../linuxdoom-1.10/p_weakpoints.cpp"
extern "C" {
boolean netgame=false,demoplayback=false,demorecording=false;
int totalkills=1,leveltime=1;
GameMode_t gamemode=registered;
int gameepisode=1,gamemap=1;
thinker_t thinkercap{};
player_t players[MAXPLAYERS]{};
state_t states[NUMSTATES]{};
mobj_t **blocklinks=nullptr;
int bmapwidth=0,bmapheight=0;
fixed_t bmaporgx=0,bmaporgy=0;
int p_fluid_plasma_fx=0;
void P_MobjThinker(mobj_t*){assert(false);}
boolean P_BlockThingsIterator(int,int,boolean(*)(mobj_t*)){assert(false);return false;}
boolean P_CheckSight(mobj_t*,mobj_t*){assert(false);return false;}
int P_Random(void){assert(false);return 0;}
int P_FluidPlasmaEnabled(void){return 0;}
int P_AbyssalDeflect(mobj_t*,int){assert(false);return 0;}
void P_DamageMobjWeakpoint(const wp_damage_event_t*){assert(false);}
}
static const mobj_t *customActor=nullptr;
static int customId=0;
static const abyssal_definition_t defs[]={
 {1,ABYSSAL_RARE,MT_SKULL,200,0,0,0,0,"DARK LOST SOUL"},
 {2,ABYSSAL_LEGENDARY,MT_VILE,2800,0,0,0,0,"GHOUL"},
 {3,ABYSSAL_COMMON,MT_SKULL,200,0,0,0,0,"BLOODY LOST SOUL"},
 {4,ABYSSAL_LEGENDARY,MT_UNDEAD,1200,0,0,0,0,"HELL REVENANT"},
 {5,ABYSSAL_RARE,MT_SHOTGUY,240,0,0,0,0,"DEMON MARINE"},
#include "../monsters/abaddon/definition.h"
#include "../monsters/azazel/definition.h"
};
extern "C" int P_AbyssalId(const mobj_t *a){return a==customActor?customId:0;}
extern "C" const abyssal_definition_t *P_AbyssalDefinition(int id){for(const auto &d:defs)if(d.id==id)return &d;return nullptr;}
static void expect(const char *text,int kind,unsigned color,int priority){
    combat_notice_t notices[3]{};assert(P_HudNotices(notices)==1);
    assert(std::strcmp(notices[0].text,text)==0);assert(notices[0].kind==kind);
    assert(notices[0].color==color&&notices[0].priority==priority&&notices[0].expires==88);
}
int main(){
    thinkercap.next=thinkercap.prev=&thinkercap;
    P_HudConfigure(1);mobj_t victim{},source{};player_t player{};mobjinfo_t info{};
    source.player=&player;victim.info=&info;info.spawnhealth=400;victim.type=MT_HEAD;
    customActor=&victim;
    for(const auto &d:defs){customId=d.id;victim.type=(mobjtype_t)d.baseType;P_SessionReset();
        P_CombatMessage(HUD_CRITICAL_BLEED,&victim,1);char expected[96];std::snprintf(expected,sizeof expected,"CRITICAL BLEEDING - %s",d.name);expect(expected,HUD_CRITICAL_BLEED,0xFFFFD75Au,1);}
    customId=0;
    for(auto type:{MT_POSSESSED,MT_SHOTGUY,MT_CHAINGUY,MT_WOLFSS,MT_TROOP,MT_SERGEANT,MT_SHADOWS,MT_HEAD,MT_BRUISER,MT_KNIGHT,MT_UNDEAD,MT_FATSO,MT_PAIN,MT_BABY,MT_SPIDER,MT_CYBORG,MT_SKULL,MT_VILE}){
        victim.type=type;assert(std::strcmp(combatName(&victim),"MONSTER")!=0);}
    victim.type=MT_HEAD;customId=999;assert(std::strcmp(combatName(&victim),"CACODEMON")==0);customId=0;
    assert(std::strcmp(combatName(nullptr),"MONSTER")==0);
    victim.type=MT_SHOTGUY;P_SessionReset();P_CombatMessage(HUD_CRITICAL_BLEED,&victim,3);expect("CRITICAL BLEEDING - SHOTGUN GUY",HUD_CRITICAL_BLEED,0xFFFFD75Au,1);
    victim.type=MT_HEAD;P_SessionReset();P_WeakpointRecordHealthLoss(&victim,&source,101,100);expect("CRITICAL HIT - CACODEMON",HUD_SEVERE_CRITICAL,0xFFFF4444u,3);
    customId=ABYSSAL_ABADDON;P_SessionReset();P_WeakpointRecordHealthLoss(&victim,&source,101,100);expect("CRITICAL HIT - ABADDON",HUD_SEVERE_CRITICAL,0xFFFF4444u,3);
    // Deferred pellet notification uses the captured label, not a later actor lookup.
    P_SessionReset();P_WeakpointBeginShot(&source,wp_shotgun);P_WeakpointRecordHealthLoss(&victim,&source,101,100);assert(severeCount==1);
    combat_notice_t out[3];assert(P_HudNotices(out)==0);customId=0;victim.type=MT_TROOP;
    P_WeakpointEndShot();expect("CRITICAL HIT - ABADDON",HUD_SEVERE_CRITICAL,0xFFFF4444u,3);
    // Later fatal pellets suppress the queued notification, as before.
    P_SessionReset();victim.type=MT_HEAD;P_WeakpointBeginShot(&source,wp_shotgun);P_WeakpointRecordHealthLoss(&victim,&source,101,100);
    P_WeakpointRecordHealthLoss(&victim,&source,100,0);P_WeakpointEndShot();assert(P_HudNotices(out)==0);
    P_SessionReset();shotId=0;severeCount=0;victim.type=MT_BRUISER;customId=ABYSSAL_AZAZEL;
    info.spawnhealth=1000;P_WeakpointRecordHealthLoss(&victim,&source,251,250);expect("CRITICAL HIT - AZAZEL",HUD_SEVERE_CRITICAL,0xFFFF4444u,3);
    P_SessionReset();P_HudConfigure(0);P_CombatMessage(HUD_CRITICAL_BLEED,&victim,2);P_WeakpointRecordHealthLoss(&victim,&source,251,250);assert(P_HudNotices(out)==0);
    std::puts("combat notice names: passed");
}
