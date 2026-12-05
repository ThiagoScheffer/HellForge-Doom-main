/* Actual encounter modules and save readers, with test-owned native actor
 * list and no full map simulation. */
#include <stdio.h>
#include <math.h>
#include "i_system.h"
#include "z_zone.h"
#include "m_random.h"
#include "doomdef.h"
#include "p_local.h"
#include "p_ammunition.h"
#include "am_map.h"
#include "p_encounter.h"
#include "p_solid.h"
#include "p_fluid.h"
#include "p_fluid_plasma.h"
#include "p_acid.h"
#include "p_hazard.h"
#include "p_incendiary.h"
#include "m_arcade.h"
#include "p_digwall.h"
#include "sounds.h"
#include "st_stuff.h"
#include "hu_stuff.h"
#include "s_sound.h"
#include "doomstat.h"
#include "r_state.h"
#include "i_lan.h"
#include "p_arena.h"
#include "p_abyssal.inc"
#include <assert.h>
player_t players[MAXPLAYERS]; int consoleplayer,gameepisode=1,gamemap=1,lan_session,arcade_active;
boolean netgame,deathmatch,demoplayback,demorecording;
thinker_t thinkercap;
state_t states[NUMSTATES];
static mobj_t marine,ghoul,revenant,dark,prey,player;
static int missiles,sight=1,unseen;
void P_MobjThinker(mobj_t *a){(void)a;}
boolean P_CheckSight(mobj_t *a,mobj_t*b){(void)a;(void)b;return sight;}
boolean P_Unseen(mobj_t *a){(void)a;return unseen;}
mobj_t *P_SpawnMissile(mobj_t *a,mobj_t *b,mobjtype_t type){assert(a==&marine&&b==&player&&type==MT_ARACHPLAZ);missiles++;return NULL;}
static void add(mobj_t*a,mobjtype_t type,int health){memset(a,0,sizeof *a);a->type=type;a->health=health;a->flags=MF_SHOOTABLE|MF_COUNTKILL;a->thinker.function.acp1=(actionf_p1)P_MobjThinker;a->thinker.next=&thinkercap;a->thinker.prev=thinkercap.prev;thinkercap.prev->next=&a->thinker;thinkercap.prev=&a->thinker;}
static void init(void){thinkercap.next=thinkercap.prev=&thinkercap;add(&marine,MT_SHOTGUY,240);add(&ghoul,MT_VILE,2800);add(&revenant,MT_UNDEAD,1200);add(&dark,MT_SKULL,200);add(&prey,MT_SKULL,100);add(&player,MT_PLAYER,100);players[0].mo=&player;marine.target=&player;marine.state=&states[S_SPOS_ATK2];}
int main(void){unsigned char bytes[8192];size_t n;
 const int hp[]={0,200,2800,200,1200,240};for(int id=1;id<=5;id++)assert(P_AbyssalDefinition(id)->health==hp[id]);
 assert(P_AbyssalDefinition(ABYSSAL_GHOUL)->rarity==ABYSSAL_LEGENDARY&&P_AbyssalDefinition(ABYSSAL_HELL_REVENANT)->rarity==ABYSSAL_LEGENDARY);
 P_AbyssalConfigure(1,5,2,7);P_AbyssalReset();assert(ghPolicy.health==400&&hxHell.health==400&&hxMarine.health==240);
 P_AbyssalGhoulConfigure(1,10,900,56,12,25);P_AbyssalHellConfigure(1,30,900,1,384,125);P_AbyssalMarineConfigure(1,8,2,900,15);P_AbyssalReset();assert(ghPolicy.health==600&&hxHell.health==600&&hxMarine.health==400);
 P_AbyssalGhoulConfigure(1,10,400,56,12,25);P_AbyssalHellConfigure(1,30,400,1,384,125);P_AbyssalMarineConfigure(1,8,2,240,15);P_AbyssalReset();init();
 gh.actor=&ghoul;gh.decided=gh.awakened=1;gh.maxHealth=2800;hx.actor=&revenant;hx.spent=1;hx.maxHealth=1200;hxMarines[0].actor=&marine;hxMarineUsed=1;abRelease[0].id=ABYSSAL_DARK_LOST_SOUL;abRelease[0].actor=&dark;abRelease[0].prey=&prey;abRelease[0].feed=1;abRelease[0].feedHealth=200;abReservations=1;
 assert(P_AbyssalMaxHealth(&ghoul)==2800&&P_AbyssalMaxHealth(&revenant)==1200&&P_AbyssalMaxHealth(&marine)==240&&P_AbyssalMaxHealth(&dark)==200);
 assert(P_AbyssalMovePercent(&marine)==125&&P_AbyssalMovePercent(&prey)==100);assert(P_AbyssalStateTics(&marine,S_SPOS_ATK1,10)==8&&P_AbyssalStateTics(&marine,S_SPOS_ATK2,8)==10&&P_AbyssalStateTics(&marine,S_SPOS_ATK3,8)==8);assert(P_AbyssalStateTics(&prey,S_SPOS_ATK1,10)==10);
 sight=0;assert(P_AbyssalMarineAttack(&marine)==1&&missiles==0);sight=1;unseen=1;assert(P_AbyssalMarineAttack(&marine)==1&&missiles==0);unseen=0;
 assert(P_AbyssalMarineAttack(&marine)==1&&missiles==1&&marine.threshold==BASETHRESHOLD*2&&hxMarines[0].burst==2&&hxMarines[0].next==3&&hxMarines[0].cooldown==28);assert(!P_AbyssalMarineCanAttack(&marine));
 puts("Abyssal: five health defaults, native clamps, Marine-only movement and attack timing, sight and unseen checks, burst initialization and target persistence PASS");
 n=P_AbyssalSave(bytes);assert(n==P_AbyssalSave(NULL)&&n<sizeof bytes);marine.health=123;ghoul.health=1777;revenant.health=937;dark.health=200;
 assert(P_AbyssalLoad(bytes,n)==n);assert(P_AbyssalId(&marine)==ABYSSAL_DEMON_MARINE&&P_AbyssalId(&ghoul)==ABYSSAL_GHOUL&&P_AbyssalId(&revenant)==ABYSSAL_HELL_REVENANT&&P_AbyssalId(&dark)==ABYSSAL_DARK_LOST_SOUL);assert(ghPolicy.health==400&&hxHell.health==400&&hxMarine.health==240&&abRelease[0].feedHealth==200);assert(marine.health==123&&ghoul.health==1777&&revenant.health==937);assert(hxMarines[0].next==3&&hxMarines[0].cooldown==28);
 puts("Abyssal: AB01/AB02/AB04 new-range save round trip, active 200-HP feeding record, current health unchanged PASS");
 ghPolicy.health=200;gh.maxHealth=1400;hxHell.health=200;hx.maxHealth=600;hxMarine.health=120;hxMarines[0].next=4;hxMarines[0].cooldown=53;abRelease[0].feedHealth=125;ghoul.health=900;revenant.health=400;marine.health=80;dark.health=125;
 n=P_AbyssalSave(bytes);assert(P_AbyssalLoad(bytes,n)==n);assert(P_AbyssalId(&marine)==ABYSSAL_DEMON_MARINE&&P_AbyssalId(&ghoul)==ABYSSAL_GHOUL&&P_AbyssalId(&revenant)==ABYSSAL_HELL_REVENANT);assert(ghPolicy.health==200&&hxHell.health==200&&hxMarine.health==120);assert(hxMarines[0].next==3&&hxMarines[0].cooldown==28);assert(marine.health==80&&ghoul.health==900&&revenant.health==400&&dark.health==125);
 puts("Abyssal: legacy health and live actor HP preserved, legacy 4/53-tic timers accepted and bounded to 3/28 PASS");return 0;
}
