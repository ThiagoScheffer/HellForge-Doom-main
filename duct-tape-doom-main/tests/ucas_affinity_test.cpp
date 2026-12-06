// Focused regression using the actual engine resolver, with isolated game globals.
#include <cassert>
#include <cstdio>
#include "p_abyssal.h"
#include "p_ucas_rules.h"
#include "p_ucas_energy_rules.h"
extern "C" {
#include "p_local.h"
#include "doomstat.h"
#include "p_weakpoints.h"
#include "p_weapon_categories.h"
#include "m_random.h"
boolean netgame=false,deathmatch=false,demoplayback=false,demorecording=false;
int lan_session=0,arcade_active=0,leveltime=0;
static unsigned moduleId=0;
static int abyssal=0;
static abyssal_definition_t elite{};
unsigned P_WcfActive(const player_t*){return moduleId;}
int P_AbyssalId(const mobj_t*){return abyssal;}
const abyssal_definition_t* P_AbyssalDefinition(int id){return id?&elite:nullptr;}
int P_Random(){return 0;}
}
state_t states[NUMSTATES];
static int noAnatomy(const mobj_t*){return 0;}
static int anatomy(const mobj_t*){return 1;}
int main(){
    using namespace ucas;
    int count=0;for(int t=0;t<NUMMOBJTYPES;++t)if(combat(t)){++count;for(int a=0;a<Count;++a)assert(affinity(t,Attack(a))>=100);}
    assert(count==18);assert(module(3)==Unknown);assert(module(9)==Srsg);
    for(int a=1;a<=42;++a){assert(UcasNullPower(1,a)>=60&&UcasNullPower(1,a)<=240);assert(UcasNullCost(1,a)>=8&&UcasNullCost(1,a)<=20);}
    assert(UcasNullPower(1,1)==60&&UcasNullPower(1,42)==240);
    assert(UcasNullRadius(1,240)==192&&UcasNullPull(1,240)==4.0&&UcasNullRadial(1,240)==60.0);
    assert(UcasNullPower(0,70)==150&&UcasNullRadius(0,150)==128&&UcasNullPull(0,150)==1.0);
    assert(UcasNullAbsorb(1,35,48)&&!UcasNullAbsorb(0,35,48));
    assert(penetration(4,0)==100&&penetration(4,2)==50&&!penetration(4,3));
    assert(penetration(2,5)==35&&!penetration(2,6));
    assert(birdshot(300,64)==300&&birdshot(300,128)==250&&birdshot(300,320)==100);
    player_t player{};mobj_t source{},target{};mobjinfo_t info{};source.player=&player;target.info=&info;target.flags=MF_SHOOTABLE;target.health=300;
    p_wp_vulnerabilities=1;P_WeakpointTargetAllowed=noAnatomy;
    auto hit=[&](int type,wp_damage_kind_t kind,int damage,wp_region_t region=WP_UNKNOWN,int confidence=0,int distance=0){
        target.type=mobjtype_t(type);wp_damage_event_t e{};e.source=&source;e.target=&target;e.kind=kind;e.baseDamage=damage;e.impact.region=region;e.impact.confidence=confidence;e.affinityDistance=distance;
        P_WeakpointResolve(&e);assert(e.resolved);int result=e.finalDamage;P_WeakpointResolve(&e);assert(e.finalDamage==result);return result;};
    assert(hit(MT_SKULL,WP_PLASMA_DIRECT,20)==300);
    assert(hit(MT_BABY,WP_PLASMA_DIRECT,20)==60);
    assert(hit(MT_SERGEANT,WP_CHAINSAW,20)==40);
    assert(hit(MT_TROOP,WP_ARCWIRE_CONTACT,60)==150);
    assert(hit(MT_BABY,WP_ARCWIRE_CONTACT,60)==180);
    assert(hit(MT_HEAD,WP_NULLPOINT_DIRECT,60)==105);
    assert(hit(MT_HEAD,WP_NULLPOINT_RADIAL,60)==75);
    moduleId=6;P_WeakpointBeginShot(&source,wp_chaingun);
    assert(hit(MT_UNDEAD,WP_BULLET,105,WP_HEAD,100)==105);
    moduleId=4; // Switching selection cannot reclassify an in-progress shot.
    assert(P_UcasShotModule(&source)==6);
    P_WeakpointTargetAllowed=anatomy;
    assert(hit(MT_UNDEAD,WP_BULLET,105,WP_HEAD,100)==300);
    assert(hit(MT_UNDEAD,WP_BULLET,105,WP_HEAD,99)==105);
    assert(hit(MT_CYBORG,WP_BULLET,105,WP_HEAD,100)==210);
    abyssal=ABYSSAL_HELL_REVENANT;elite.rarity=ABYSSAL_LEGENDARY;target.health=3000;
    assert(hit(MT_UNDEAD,WP_BULLET,105,WP_HEAD,100)<target.health);
    assert(hit(MT_UNDEAD,WP_NULLPOINT_DIRECT,240)==480);
    assert(hit(MT_UNDEAD,WP_ARCWIRE_CONTACT,60)==150);
    moduleId=2;P_WeakpointBeginShot(&source,wp_chaingun);assert(hit(MT_UNDEAD,WP_BULLET,100)==250);
    abyssal=0;moduleId=9;P_WeakpointBeginSrsgShot(&source,0,0);
    assert(hit(MT_TROOP,WP_SHOTGUN_PELLET,10,WP_BODY,0,64)==30);
    assert(hit(MT_TROOP,WP_SHOTGUN_PELLET,10,WP_BODY,0,320)==10);
    P_WeakpointBeginSrsgShot(&source,1,1);
    assert(hit(MT_TROOP,WP_SHOTGUN_PELLET,30)==45);
    assert(hit(MT_BABY,WP_SHOTGUN_PELLET,30)==30);
    P_WeakpointTargetAllowed=noAnatomy;netgame=true;assert(!P_UcasEnabled());assert(hit(MT_SKULL,WP_PLASMA_DIRECT,20)==20);
    netgame=false;p_wp_vulnerabilities=0;assert(!P_UcasEnabled());assert(hit(MT_TROOP,WP_ARCWIRE_CONTACT,60)==60);
    std::puts("UCAS actual damage resolver and balance rules: PASS");
}
