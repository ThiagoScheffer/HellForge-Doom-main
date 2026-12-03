/* Exercises the actual native registry with isolated engine services. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "doomdef.h"
#include "p_local.h"
#include "doomstat.h"
#include "i_lan.h"
#include "m_arcade.h"
#include "p_fluid.h"
#include "p_abyssal.h"
#include "p_arena.h"
#include "p_hazard.h"
#include "p_encounter.h"
#include "sounds.h"
#include "s_sound.h"
#include "r_state.h"
boolean netgame,deathmatch,demoplayback,demorecording;
int lan_session,arcade_active,gameepisode=1,gamemap=1;
thinker_t thinkercap;
fixed_t bmaporgx,bmaporgy;
int bmapwidth=8,bmapheight=8;
static mobj_t *cells[64];mobj_t **blocklinks=cells;
state_t states[NUMSTATES];mobjinfo_t mobjinfo[NUMMOBJTYPES];
#include "../linuxdoom-1.10/p_abyssal.inc"
player_t players[MAXPLAYERS];int consoleplayer;
fixed_t tmfloorz,tmceilingz;
void (*R_GoreForget)(const mobj_t*,int);
static mobj_t actors[128];static int used,blocked,visible=1,damageCalls;
static subsector_t sub;static sector_t sector;
void P_MobjThinker(mobj_t *a){(void)a;}
void P_FluidRemove(mobj_t *a){(void)a;}
boolean P_TryMove(mobj_t *a,fixed_t x,fixed_t y){(void)a;(void)x;(void)y;return !blocked;}
boolean P_CheckSight(mobj_t *a,mobj_t *b){(void)a;(void)b;return visible;}
boolean P_SetMobjState(mobj_t *a,statenum_t s){a->state=&states[s];return true;}
mobj_t *P_SpawnMobj(fixed_t x,fixed_t y,fixed_t z,mobjtype_t type){
    assert(used<128);mobj_t *a=&actors[used++];memset(a,0,sizeof(*a));a->x=x;a->y=y;a->z=z;a->type=type;a->info=&mobjinfo[type];a->flags=a->info->flags;a->health=a->info->spawnhealth;a->height=a->info->height;a->radius=a->info->radius;a->ceilingz=128*FRACUNIT;a->subsector=&sub;a->state=&states[a->info->spawnstate];a->thinker.function.acp1=(actionf_p1)P_MobjThinker;
    a->thinker.prev=thinkercap.prev;a->thinker.next=&thinkercap;thinkercap.prev->next=&a->thinker;thinkercap.prev=&a->thinker;
    a->bnext=cells[0];cells[0]=a;return a;
}
mobj_t *P_SpawnMissile(mobj_t *a,mobj_t *v,mobjtype_t type){(void)v;mobj_t *shot=P_SpawnMobj(a->x,a->y,a->z,type);shot->target=a;assert(P_AbyssalRegisterBloodShot(a,shot));return shot;}
void P_RemoveMobj(mobj_t *a){P_AbyssalForget(a);a->thinker.function.acv=(actionf_v)-1;}
void P_DamageMobj(mobj_t *a,mobj_t *inf,mobj_t *source,int damage){(void)inf;(void)source;a->health-=damage;if(a->health<=0){P_AbyssalDied(a);a->flags=(a->flags&~MF_SHOOTABLE)|MF_CORPSE;}}
void P_DamageMobjAbyssal(mobj_t *a,mobj_t *s,int damage){++damageCalls;P_DamageMobj(a,s,s,damage);}
subsector_t *R_PointInSubsector(fixed_t x,fixed_t y){(void)x;(void)y;return &sub;}
boolean P_CheckPosition(mobj_t *a,fixed_t x,fixed_t y){(void)a;(void)x;(void)y;tmfloorz=sector.floorheight;tmceilingz=sector.ceilingheight;return !blocked;}
void S_StartSound(void *origin,int sound){(void)origin;(void)sound;}
void P_WeakpointForget(mobj_t *a){(void)a;}
void ED_OriginalRevived(mobj_t *a){(void)a;}
static mobj_t *acidCorpse;
int P_HazardAcidCorpse(const mobj_t *a){return a==acidCorpse;}
static void tick(unsigned n){while(n--)P_AbyssalTick();}
static void reset(int on){used=blocked=damageCalls=0;visible=1;acidCorpse=NULL;memset(players,0,sizeof(players));sector.floorheight=0;sector.ceilingheight=128*FRACUNIT;memset(cells,0,sizeof(cells));thinkercap.next=thinkercap.prev=&thinkercap;sub.sector=&sector;
    mobjinfo[MT_SKULL].flags=MF_SOLID|MF_SHOOTABLE|MF_FLOAT|MF_NOGRAVITY;mobjinfo[MT_SKULL].height=56*FRACUNIT;mobjinfo[MT_SKULL].radius=16*FRACUNIT;mobjinfo[MT_SKULL].spawnhealth=100;mobjinfo[MT_SKULL].spawnstate=S_SKULL_STND;mobjinfo[MT_SKULL].seestate=S_SKULL_RUN1;
    mobjinfo[MT_UNDEAD]=mobjinfo[MT_SKULL];mobjinfo[MT_UNDEAD].flags=MF_SOLID|MF_SHOOTABLE|MF_COUNTKILL;
    P_AbyssalBloodyConfigure(0,20,4,150,192);P_AbyssalGhoulConfigure(0,10,200,56,12,25);P_AbyssalConfigure(on,5,2,7);P_AbyssalReset();}
static void forceRoll(void){for(uint32_t i=1;;++i){abRandom=i;if(abRoll()%100<5){abRandom=i;return;}}}
static mobj_t *corpse(void){mobj_t *a=P_SpawnMobj(0,0,0,MT_UNDEAD);a->health=0;forceRoll();P_AbyssalDied(a);a->flags=MF_CORPSE;return a;}
static mobj_t *soul(void){mobj_t *c=corpse();assert(P_AbyssalEmerging(c)==58);tick(57);assert(P_AbyssalEmerging(c)==1);tick(1);assert(P_AbyssalEmerging(c)==0);mobj_t *a=&actors[used-1];assert(P_AbyssalId(a)==1&&a->health==125);return a;}
static int visits;static void visit(const mobj_t *a,int kind,int t,void *u){assert(a&&kind>=1&&kind<=4&&t>=0);(void)u;++visits;}
static int darkSoulTests(void){unsigned char buf[AB02_BYTES];const abyssal_definition_t *def=P_AbyssalDefinition(1);assert(def&&def->rarity==ABYSSAL_RARE&&def->chance==5&&def->health==125&&!P_AbyssalDefinition(999));
    reset(0);uint32_t rng=abRandom;mobj_t *c=P_SpawnMobj(0,0,0,MT_UNDEAD);P_AbyssalDied(c);assert(!abReservations&&abRandom==rng&&!P_AbyssalSave(NULL));P_AbyssalConfigure(1,5,2,7);assert(!abEnabled());P_AbyssalReset();assert(abEnabled());
    reset(1);c=corpse();blocked=1;tick(58);assert(!abReservations&&!P_AbyssalEmerging(c));blocked=0;c=corpse();c->health=100;tick(1);assert(!abReservations);
    reset(1);mobj_t *a=soul();assert(P_AbyssalDeflect(a,1)&&!P_AbyssalImmune(a,0));assert(!P_AbyssalImmune(&actors[0],1));visits=0;P_AbyssalVisitVisuals(visit,NULL);assert(visits==2);
    mobj_t *b=P_SpawnMobj(8*FRACUNIT,0,8*FRACUNIT,MT_SKULL);visible=0;tick(1);assert(a->target!=b);visible=1;tick(18);assert(a->target==b);a->health=90;assert(P_AbyssalContact(a,b));assert(P_AbyssalHolding(a));tick(27);assert(b->health==100);tick(1);assert(b->health<=0&&a->health==115&&!P_AbyssalHolding(a));
    mobj_t *v=P_SpawnMobj(0,0,8*FRACUNIT,MT_UNDEAD);P_AbyssalIgnite(a,v);assert(P_AbyssalBurning(v)==140);tick(35);assert(v->health==97&&damageCalls==1);P_AbyssalIgnite(a,v);tick(140);assert(v->health==85&&damageCalls==5&&!P_AbyssalBurning(v));v->z=100*FRACUNIT;P_AbyssalIgnite(a,v);assert(!P_AbyssalBurning(v));v->z=8*FRACUNIT;P_AbyssalIgnite(a,v);assert(P_AbyssalBurning(v));
    c=corpse();assert(P_AbyssalEmerging(c)==58);assert(P_AbyssalSave(buf)==sizeof(buf));assert(P_AbyssalLoad(buf,sizeof(buf))==sizeof(buf));assert(P_AbyssalId(a)==1&&P_AbyssalBurning(v)==140&&P_AbyssalEmerging(c)==58);assert(P_AbyssalLoad(buf,sizeof(buf)-1)==0);assert(!P_AbyssalId(a));assert(P_AbyssalLoad(buf,sizeof(buf))==sizeof(buf));buf[0]=2;assert(P_AbyssalLoad(buf,sizeof(buf))==sizeof(buf)&&!P_AbyssalId(a));
    reset(1);a=soul();c=corpse();assert(P_AbyssalEmerging(c));mobj_t *d=corpse();assert(!P_AbyssalEmerging(d));tick(58);assert(abActive()==2&&abReservations==2);P_DamageMobj(a,NULL,NULL,200);P_AbyssalForget(a);c=corpse();assert(P_AbyssalEmerging(c));tick(58);assert(abReservations==3);d=corpse();assert(!P_AbyssalEmerging(d));
    reset(1);a=soul();c=&actors[0];c->health=100;c->flags=MF_SHOOTABLE|MF_COUNTKILL;c->health=0;forceRoll();P_AbyssalDied(c);c->flags=MF_CORPSE;assert(abReservations==1&&!P_AbyssalEmerging(c));
    P_AbyssalConfigure(1,999,99,0);assert(abPolicy.abilities==7);P_AbyssalReset();assert(abPolicy.chance==20&&abPolicy.limit==3&&abPolicy.abilities==0);forceRoll();c=corpse();tick(58);a=&actors[used-1];assert(P_AbyssalId(a)&&!P_AbyssalImmune(a,1));b=P_SpawnMobj(0,0,8*FRACUNIT,MT_SKULL);assert(!P_AbyssalContact(a,b));P_AbyssalIgnite(a,b);assert(!P_AbyssalBurning(b));
    reset(1);a=soul();b=P_SpawnMobj(0,0,8*FRACUNIT,MT_SKULL);assert(P_AbyssalContact(a,b));--a->health;tick(1);assert(!P_AbyssalHolding(a)&&b->health==100);P_AbyssalForget(b);assert(a->target!=b);netgame=true;P_AbyssalReset();assert(!abEnabled());netgame=false;
    puts("PASS: registry, map latch, blocked/revived emergence, rarity limits, immunity/deflection, bounded prey search, feeding/healing/interruption, burn refresh/height/timers, save restoration/corruption, disabled/network fallback");return 0;}

static void ghFixture(unsigned abilities){
    reset(1);
    P_AbyssalConfigure(1,0,2,7); /* DarkLostSoul disabled; master remains on. */
    P_AbyssalGhoulConfigure(1,1000,200,abilities,12,25);
    P_AbyssalReset();
    mobjinfo[MT_VILE]=mobjinfo[MT_UNDEAD];mobjinfo[MT_VILE].spawnhealth=700;
    mobjinfo[MT_VILE].height=56*FRACUNIT;mobjinfo[MT_VILE].radius=20*FRACUNIT;
    mobjinfo[MT_VILE].spawnstate=S_VILE_STND;mobjinfo[MT_VILE].seestate=S_VILE_RUN1;
    mobjinfo[MT_BRUISER]=mobjinfo[MT_VILE];mobjinfo[MT_BRUISER].spawnhealth=1000;
    mobjinfo[MT_BRUISER].height=64*FRACUNIT;mobjinfo[MT_BRUISER].radius=24*FRACUNIT;
    mobjinfo[MT_BRUISER].spawnstate=S_BOSS_STND;mobjinfo[MT_BRUISER].seestate=S_BOSS_RUN1;
    mobjinfo[MT_TROOP]=mobjinfo[MT_UNDEAD];mobjinfo[MT_TROOP].spawnhealth=60;
    mobjinfo[MT_TROOP].spawnstate=S_TROO_STND;mobjinfo[MT_TROOP].seestate=S_TROO_RUN1;
    mobjinfo[MT_TROOP].raisestate=S_TROO_RAISE1;
    mobjinfo[MT_PLAYER]=mobjinfo[MT_UNDEAD];mobjinfo[MT_PLAYER].flags=MF_SOLID|MF_SHOOTABLE;
    mobjinfo[MT_TFOG].spawnstate=S_TFOG;mobjinfo[MT_FIRE].spawnstate=S_FIRE1;
    for(int type=MT_MISC70;type<=MT_MISC78;++type){mobjinfo[type].radius=16*FRACUNIT;mobjinfo[type].height=32*FRACUNIT;mobjinfo[type].spawnhealth=1000;}
    players[0].mo=P_SpawnMobj(0,0,0,MT_PLAYER);players[0].mo->player=&players[0];
}
static mobj_t *ghAwaken(void){
    mobj_t *c=P_SpawnMobj(0,0,0,MT_MISC73);P_AbyssalMapReady();assert(gh.decoration==c&&gh.decided);
    visible=0;tick(1);assert(!gh.wake);visible=1;tick(1);assert(gh.wake==GH_WAKE);tick(GH_WAKE);
    assert(gh.actor&&P_AbyssalId(gh.actor)==ABYSSAL_GHOUL&&gh.actor->health==1400);
    assert(!P_AbyssalImmune(gh.actor,1)&&P_AbyssalMaxHealth(gh.actor)==1400);
    return gh.actor;
}
static mobj_t *ghCorpse(int x){mobj_t *c=P_SpawnMobj(x*FRACUNIT,0,0,MT_TROOP);c->health=0;c->height/=4;c->flags=(c->flags&~(MF_SHOOTABLE|MF_SOLID))|MF_CORPSE;c->tics=-1;return c;}
static void ghAttempt(void){gh.search=0;gh.actor->state=&states[S_VILE_RUN1];P_AbyssalGhoulChase(gh.actor);tick(1);}
static void ghRoundTrip(void){unsigned char buf[AB02_BYTES];assert(P_AbyssalSave(NULL)==sizeof buf);assert(P_AbyssalSave(buf)==sizeof buf);assert(P_AbyssalLoad(buf,sizeof buf)==sizeof buf);assert(ghPolicy.enabled);}
static int pitchVisits;static void pitchVisit(int32_t x,int32_t y,int32_t z,int age,unsigned angle,void *data){(void)x;(void)y;(void)z;(void)angle;(void)data;assert(age>=0&&age<GH_PITCH_LIFE);++pitchVisits;}
static void ghoulTests(void){
    const abyssal_definition_t *d=P_AbyssalDefinition(2);assert(d&&d->rarity==ABYSSAL_LEGENDARY&&d->baseType==MT_VILE&&d->health==1400);
    /* No eligible decorations: map roll is latched and never repeats. */
    ghFixture(56);P_AbyssalMapReady();assert(gh.decided&&!gh.decoration);P_SpawnMobj(0,0,0,MT_MISC70);P_AbyssalMapReady();assert(!gh.decoration);
    /* All four native decoration types. */
    const int decorations[]={MT_MISC73,MT_MISC78,MT_MISC74,MT_MISC70};
    for(int i=0;i<4;++i){ghFixture(56);mobj_t *c=P_SpawnMobj(0,0,0,decorations[i]);P_AbyssalMapReady();assert(gh.decoration==c);tick(1);tick(17);unsigned remaining=gh.wake;ghRoundTrip();assert(gh.wake==remaining&&gh.decoration==c);tick(remaining);assert(gh.actor&&gh.actor->health==1400);}
    ghFixture(56);mobj_t *c=P_SpawnMobj(0,0,0,MT_MISC74);P_AbyssalMapReady();tick(1);blocked=1;tick(GH_WAKE);assert(gh.awakened&&!gh.actor);blocked=0;tick(100);assert(!gh.actor);
    ghFixture(56);c=P_SpawnMobj(0,0,0,MT_MISC78);P_AbyssalMapReady();tick(1);P_RemoveMobj(c);tick(GH_WAKE);assert(!gh.actor&&!gh.wake&&!gh.decoration);
    /* Independent creature policy, effective health multiplier and save migration. */
    ghFixture(56);mobjinfo[MT_VILE].spawnhealth=810;c=P_SpawnMobj(0,0,0,MT_MISC73);P_AbyssalMapReady();tick(1+GH_WAKE);assert(gh.actor&&gh.actor->health==1620&&P_AbyssalMaxHealth(gh.actor)==1620);assert(!P_AbyssalImmune(gh.actor,1));
    ghRoundTrip();assert(gh.actor->health==1620&&P_AbyssalMaxHealth(gh.actor)==1620);
    ghFixture(56);mobj_t *a=ghAwaken();assert(abPolicy.chance==0&&P_AbyssalAbilities(a)==56);
    /* Triple ritual: valid targets only, exactly one synchronized completion. */
    mobj_t *b[5];for(int i=0;i<5;++i)b[i]=ghCorpse(64+i*5);acidCorpse=b[4];
    gh.raiseCooldown=0;ghAttempt();assert(gh.cast==GH_CAST_RAISE&&gh.remaining==GH_RITUAL&&P_AbyssalHolding(a));
    assert(gh.selected[0]&&gh.selected[1]&&gh.selected[2]&&gh.selected[0]!=acidCorpse&&gh.selected[1]!=acidCorpse&&gh.selected[2]!=acidCorpse);
    --a->health;tick(1);assert(!gh.cast&&gh.raiseCooldown==ghPolicy.raiseDelay&&gh.rituals==0);for(int i=0;i<5;++i)assert(b[i]->health==0);
    tick(ghPolicy.raiseDelay);ghAttempt();assert(gh.cast==GH_CAST_RAISE);tick(20);unsigned remaining=gh.remaining;mobj_t *selected[3]={gh.selected[0],gh.selected[1],gh.selected[2]};ghRoundTrip();assert(gh.remaining==remaining&&gh.selected[0]==selected[0]&&gh.selected[1]==selected[1]&&gh.selected[2]==selected[2]);
    tick(remaining-1);for(int i=0;i<3;++i)assert(selected[i]->health==0);tick(1);assert(gh.rituals==1&&gh.raiseCount==3&&!gh.cast);
    for(int i=0;i<3;++i){assert(selected[i]->health==60);selected[i]->health=0;selected[i]->height/=4;selected[i]->flags=(selected[i]->flags&~(MF_SHOOTABLE|MF_SOLID))|MF_CORPSE;selected[i]->tics=-1;assert(ghAlreadyRaised(selected[i]));}
    assert(!ghRaiseCandidate(a,selected[0]));assert(!P_AbyssalCanRaise(acidCorpse));
    /* Completion revalidates every target; one blocked target cannot force an invalid raise. */
    gh.raiseCooldown=0;ghAttempt();assert(gh.cast==GH_CAST_RAISE);blocked=1;tick(GH_RITUAL);blocked=0;assert(gh.rituals==1&&gh.raiseCount==3);
    /* Raise limit and three-at-once behavior with fresh eligible corpses. */
    acidCorpse=NULL;
    for(int ritual=1;ritual<4;++ritual){for(int i=0;i<3;++i)ghCorpse(64+i*5);gh.raiseCooldown=0;ghAttempt();assert(gh.cast==GH_CAST_RAISE);tick(GH_RITUAL);assert(gh.rituals==(unsigned)ritual+1&&gh.raiseCount==(unsigned)(ritual+1)*3);}
    ghCorpse(64);gh.raiseCooldown=0;gh.summonCooldown=100;ghAttempt();assert(!gh.cast&&gh.rituals==4&&gh.raiseCount==12);
    ghRoundTrip();assert(gh.raiseCount==12&&gh.rituals==4);
    /* Portal: no actor before completion; save/reload and blocked completion. */
    ghFixture(ABYSSAL_PORTAL_SUMMONING|ABYSSAL_PITCH_TRAIL);a=ghAwaken();gh.summonCooldown=0;ghAttempt();assert(gh.cast==GH_CAST_SUMMON&&gh.portal&&P_AbyssalVisualProfile(gh.portal)==3);tick(11);remaining=gh.remaining;ghRoundTrip();assert(gh.cast==GH_CAST_SUMMON&&gh.remaining==remaining);tick(remaining-1);assert(!gh.summons);tick(1);assert(gh.summons==1&&ghLiveSummons()==1&&P_AbyssalSummoned(gh.summoned[0]));
    mobj_t *summon=gh.summoned[0];assert(summon->health==1000&&summon->target==a->target);ghRoundTrip();assert(P_AbyssalSummoned(summon));
    P_RemoveMobj(gh.portal);gh.summonCooldown=0;ghAttempt();assert(gh.cast==GH_CAST_SUMMON);blocked=1;tick(GH_PORTAL);blocked=0;assert(gh.summons==1);P_RemoveMobj(gh.portal);
    gh.summonCooldown=0;ghAttempt();tick(GH_PORTAL);assert(gh.summons==2&&ghLiveSummons()==2);P_RemoveMobj(gh.portal);
    gh.summonCooldown=0;ghAttempt();assert(!gh.cast);P_DamageMobj(summon,a,a,1000);assert(P_AbyssalSummoned(summon)&&!P_AbyssalCanRaise(summon));
    gh.summonCooldown=0;ghAttempt();tick(GH_PORTAL);assert(gh.summons==3&&ghLiveSummons()==2);P_RemoveMobj(gh.portal);
    P_DamageMobj(gh.summoned[1],a,a,1000);gh.summonCooldown=0;ghAttempt();assert(!gh.cast&&gh.summons==3);ghRoundTrip();assert(gh.summons==3&&P_AbyssalSummoned(summon));
    /* Removal, cancellation and independent visual identities. */
    ghFixture(56);a=ghAwaken();mobj_t *f=P_SpawnMobj(a->x,a->y,a->z,MT_FIRE);P_AbyssalGhoulFire(a,f);assert(P_AbyssalVisualProfile(f)==2);P_RemoveMobj(f);assert(!P_AbyssalVisualProfile(f));
    gh.summonCooldown=0;ghAttempt();assert(gh.cast==GH_CAST_SUMMON);--a->health;tick(1);assert(!gh.cast&&!gh.portal&&!gh.summons);
    gh.summonCooldown=0;ghAttempt();assert(gh.cast==GH_CAST_SUMMON);P_DamageMobj(a,NULL,NULL,2000);tick(1);assert(!gh.cast&&!gh.portal&&P_AbyssalId(a)==2&&!gh.summons);
    /* Grounded traces, no standing/teleport/airborne deposits. */
    ghFixture(ABYSSAL_PITCH_TRAIL);a=ghAwaken();tick(1);assert(!ghPitchNext);tick(100);assert(!ghPitchNext);a->x+=28*FRACUNIT;tick(1);assert(ghPitchNext==1);pitchVisits=0;P_AbyssalVisitPitch(pitchVisit,NULL);assert(pitchVisits==1);
    a->x+=100*FRACUNIT;tick(1);assert(ghPitchNext==1);a->z=FRACUNIT;a->x+=28*FRACUNIT;tick(1);assert(ghPitchNext==1);a->z=0;tick(1);a->x+=28*FRACUNIT;tick(1);assert(ghPitchNext==2);tick(GH_PITCH_LIFE);pitchVisits=0;P_AbyssalVisitPitch(pitchVisit,NULL);assert(!pitchVisits);
    /* AB01 migration, malformed AB02 references and map-latched disabled state. */
    reset(1);mobj_t *soulActor=soul();unsigned char old[AB_BYTES];assert(abSaveLegacy(old)==sizeof old);P_AbyssalGhoulConfigure(1,1000,200,56,12,25);assert(P_AbyssalLoad(old,sizeof old)==sizeof old);assert(P_AbyssalId(soulActor)==1&&!ghPolicy.enabled&&gh.decided);
    ghFixture(56);a=ghAwaken();unsigned char save[AB02_BYTES];assert(P_AbyssalSave(save)==sizeof save);save[AB_BYTES+9*4]=255;assert(P_AbyssalLoad(save,sizeof save)==sizeof save);assert(!ghPolicy.enabled&&!P_AbyssalId(a));
    ghFixture(0);a=ghAwaken();assert(!P_AbyssalAbilities(a));gh.raiseCooldown=gh.summonCooldown=0;ghCorpse(64);ghAttempt();assert(!gh.cast);P_AbyssalGhoulConfigure(0,1000,200,56,12,25);assert(ghPolicy.enabled);netgame=true;P_AbyssalReset();assert(!ghEnabled());netgame=false;
    puts("PASS: Ghoul map latch and four decorations, clearance, cancel/remove, effective health, independent policy, triple raise, ritual limits, interrupted/revalidated casting, portal caps, summon identity, pitch trail, AB01 migration and AB02 round trips/corruption");
}
static void blFixture(unsigned abilities){
    reset(1);P_AbyssalBloodyConfigure(1,100,4,150,abilities);P_AbyssalReset();
    mobjinfo[MT_FATSO]=mobjinfo[MT_UNDEAD];mobjinfo[MT_FATSO].spawnhealth=600;
    mobjinfo[MT_PLAYER]=mobjinfo[MT_UNDEAD];mobjinfo[MT_PLAYER].flags=MF_SOLID|MF_SHOOTABLE;
    mobjinfo[MT_HEADSHOT].flags=MF_MISSILE|MF_NOGRAVITY|MF_NOBLOCKMAP;mobjinfo[MT_HEADSHOT].height=8*FRACUNIT;mobjinfo[MT_HEADSHOT].radius=6*FRACUNIT;mobjinfo[MT_HEADSHOT].spawnstate=S_RBALL1;mobjinfo[MT_HEADSHOT].deathstate=S_RBALLX1;
    players[0].mo=P_SpawnMobj(128*FRACUNIT,0,0,MT_PLAYER);players[0].mo->player=&players[0];
}
static mobj_t *blCorpse(void){mobj_t *a=P_SpawnMobj(0,0,0,MT_FATSO);a->health=0;P_AbyssalDied(a);a->flags=MF_CORPSE;return a;}
static mobj_t *blSoul(void){P_AbyssalNight(1);blCorpse();tick(BL_DELAY);mobj_t *a=&actors[used-1];assert(P_AbyssalId(a)==3&&a->health==100);return a;}
static void blTests(void){
    const abyssal_definition_t *d=P_AbyssalDefinition(3);assert(d&&d->rarity==ABYSSAL_COMMON&&d->health==100);
    blFixture(192);blCorpse();assert(!blReservations);P_AbyssalNight(1);mobj_t *c=blCorpse();assert(blReservations==1&&blRelease[0].pending==70);tick(69);P_AbyssalNight(0);tick(1);assert(!blReservations);
    P_AbyssalNight(1);c=blCorpse();c->health=600;tick(1);assert(!blReservations);c=blCorpse();blocked=1;tick(70);assert(!blReservations);blocked=0;
    mobj_t *a=blSoul();P_AbyssalNight(0);tick(100);assert(P_AbyssalId(a)==3&&P_AbyssalMovePercent(a)==150&&!P_AbyssalImmune(a,1));mobj_t *ordinary=P_SpawnMobj(0,0,0,MT_SKULL);assert(P_AbyssalMovePercent(ordinary)==100);
    a->target=players[0].mo;assert(P_AbyssalBloodAttack(a));mobj_t *shot=&actors[used-1];assert(P_AbyssalBloodProjectile(shot)&&!P_AbyssalBloodAttack(a));
    unsigned char save[AB03_BYTES];assert(P_AbyssalSave(save)==sizeof save);assert(P_AbyssalLoad(save,sizeof save)==sizeof save);assert(P_AbyssalBloodProjectile(shot)&&P_AbyssalId(a)==3);
    P_RemoveMobj(a);assert(P_AbyssalBloodProjectile(shot)&&!shot->target);mobj_t *v=players[0].mo;int hp=v->health;assert(P_AbyssalBloodHit(shot,v));int hit=hp-v->health;assert(hit>=8&&hit<=16&&P_AbyssalCorrupted(v)==105&&P_AbyssalCorruptionSerial(v));assert(P_AbyssalBloodHit(shot,v)&&v->health==hp-hit);
    tick(35);assert(v->health==hp-hit-2&&P_AbyssalCorrupted(v)==70);assert(P_AbyssalSave(save)==sizeof save);assert(P_AbyssalLoad(save,sizeof save)==sizeof save&&P_AbyssalCorrupted(v)==70);tick(70);assert(v->health==hp-hit-6&&!P_AbyssalCorrupted(v));
    P_AbyssalBloodImpact(shot);P_AbyssalBloodImpact(shot);assert(blDepositNext==1);tick(BL_DEPOSIT_LIFE);assert(!blDeposits[0].used);
    blFixture(192);P_AbyssalEnvironment(1,75600000,1);for(int i=0;i<5;++i)blCorpse();assert(blReservations==4);tick(20);assert(P_AbyssalSave(save)==sizeof save&&P_AbyssalLoad(save,sizeof save)==sizeof save);unsigned clock=0;assert(P_AbyssalRestoredClock(&clock)&&clock==75600000&&!P_AbyssalRestoredClock(&clock));tick(50);assert(blActive()==4);for(int i=0;i<4;++i)P_RemoveMobj(blRelease[i].actor);for(int i=0;i<5;++i)blCorpse();tick(70);assert(blReservations==8&&blActive()==4);save[AB02_BYTES]=99;assert(P_AbyssalLoad(save,sizeof save)==sizeof save&&!blPolicy.enabled);
    blFixture(ABYSSAL_CORRUPTED_SHOT);a=blSoul();tick(44);a->target=players[0].mo;assert(P_AbyssalBloodAttack(a));shot=&actors[used-1];assert(P_AbyssalBloodHit(shot,players[0].mo)&&!P_AbyssalCorrupted(players[0].mo)&&P_AbyssalCorruptionSerial(players[0].mo));
    unsigned char legacy[AB02_BYTES];assert(abSave02(legacy)==sizeof legacy&&P_AbyssalLoad(legacy,sizeof legacy)==sizeof legacy&&!blPolicy.enabled);
    puts("PASS: BloodyLostSoul day/night, dawn cancellation, resurrection/clearance, sunrise survival, movement isolation, projectile ownership and deduplication, status damage, floor deposits, AB03/clock roundtrip, population caps, ability gating and AB02 migration");
}
int main(void){darkSoulTests();ghoulTests();blTests();return 0;}
