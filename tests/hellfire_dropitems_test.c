/* Reuse the unchanged 1.3 native fixture, then exercise the actual DR01 controller.
 * The engine services are isolated: actual geometry and pickup actions require an IWAD. */
#define main abyssal_regression_main
#include "hellfire_abyssal_fixture.h"
#undef main
GameMode_t gamemode=commercial;
int firstspritelump=100,lastspritelump=199;
#include "../linuxdoom-1.10/p_dropitems.inc"
static unsigned rewardSpawns;
static int traceBlocked;
boolean P_PathTraverse(fixed_t x,fixed_t y,fixed_t x2,fixed_t y2,int flags,boolean (*visit)(intercept_t *)){
    (void)x;(void)y;(void)x2;(void)y2;assert(flags==PT_ADDLINES);line_t line={0};intercept_t in={0};
    line.frontsector=line.backsector=&sector;line.flags=ML_TWOSIDED|(traceBlocked?ML_BLOCKING:0);in.isaline=true;in.d.line=&line;return visit(&in);
}
static mobj_t *spawnMobjInternal(fixed_t x,fixed_t y,fixed_t z,mobjtype_t type,int reward){assert(reward==1);++rewardSpawns;return P_SpawnMobj(x,y,z,type);}
static spriteframe_t pickupFrames[NUMSPRITES][4];
static void artwork(void){static const int family[]={SPR_CLIP,SPR_SHEL,SPR_ROCK,SPR_CELL,SPR_PSTR,SPR_SOUL,SPR_PINS,SPR_MEGA,SPR_PINV};static const int base[]={S_CLIP,S_SHEL,S_ROCK,S_CELL,S_PSTR,S_SOUL,S_PINS,S_MEGA,S_PINV};
    for(int i=0;i<DR_ITEM_COUNT;++i){int t=drTypes[i];mobjinfo[t].flags=MF_SPECIAL|MF_COUNTITEM;mobjinfo[t].height=16*FRACUNIT;mobjinfo[t].radius=20*FRACUNIT;mobjinfo[t].spawnhealth=1000;mobjinfo[t].spawnstate=base[i];states[base[i]].sprite=family[i];states[base[i]].frame=0;states[base[i]].tics=-1;states[base[i]].action.acv=NULL;fixtureSprites[family[i]].numframes=1;fixtureSprites[family[i]].spriteframes=pickupFrames[family[i]];pickupFrames[family[i]][0].rotate=0;pickupFrames[family[i]][0].lump[0]=0;}}
static void config(int enabled,int infight){P_DropItemsConfigure(enabled,100,100,100,100,25,30,15,20,10,50,infight);P_DropItemsReset();rewardSpawns=0;gamemode=commercial;artwork();}
static mobj_t *player(void){mobj_t *p=P_SpawnMobj(0,0,0,MT_PLAYER);p->player=&players[0];players[0].mo=p;return p;}
static void death(mobj_t *killer,mobj_t *victim){victim->health=0;assert(P_DropItemsDeath(killer,victim));P_AbyssalDied(victim);victim->flags=(victim->flags&~MF_SHOOTABLE)|MF_CORPSE;}
static void fx(const mobj_t *a,int rarity,int age,void *ptr){assert(a&&rarity==ABYSSAL_RARE&&age>=0&&age<DR_FX);++*(int*)ptr;}
static void dropTests(void){unsigned char save[DR_BYTES],combined[DR_BYTES+AB03_BYTES+HX_BYTES];size_t len,ablen;uint32_t rng,abBefore;int visits=0;
    reset(1);config(1,0);mobj_t *p=player(),*a=soul();a->z=64*FRACUNIT;abBefore=abRandom;
    death(p,a);assert(drPending==1&&drCount==1&&rewardSpawns==0);rng=drRng;assert(P_DropItemsDeath(p,a)&&drCount==1&&drRng==rng);assert(abBefore==abRandom);
    /* Pending record survives load; no item allocated before thinker-safe tick. */
    len=P_DropItemsSave(save);assert(len==sizeof save);assert(P_DropItemsLoad(save,len)==len&&drPending==1&&drRng==rng);
    blocked=1;P_DropItemsTick();assert(!rewardSpawns&&drPending==1);blocked=0;P_DropItemsTick();assert(rewardSpawns==1&&drCount==1&&!drPending);
    mobj_t *item=&actors[used-1];assert(item->type==MT_MISC12&&item->z==sector.floorheight&&P_DropItemsOrigin(item)==ABYSSAL_DARK_LOST_SOUL);
    assert((item->flags&(MF_SPECIAL|MF_COUNTITEM|MF_DROPPED))==(MF_SPECIAL|MF_DROPPED));assert(abBefore==abRandom);P_DropItemsVisit(fx,&visits);assert(visits==1);
    /* Actual AB and DR suffixes restore in reverse save order, old AB records intact. */
    ablen=P_AbyssalSave(combined);len=P_DropItemsSave(combined+ablen);assert(len==DR_BYTES);P_DropItemsConfigure(0,0,0,0,0,0,0,0,0,0,0,0);
    assert(P_DropItemsLoad(combined,ablen+len)==len&&drPolicy.enabled);assert(P_AbyssalLoad(combined,ablen)==ablen&&P_AbyssalId(a)==1);assert(P_DropItemsOrigin(item)==1&&!drPending);
    for(int i=0;i<DR_FX;++i)P_DropItemsTick();visits=0;P_DropItemsVisit(fx,&visits);assert(!visits&&P_DropItemsOrigin(item)==1);
    P_DropItemsForget(item);assert(!drCount&&!P_DropItemsOrigin(item));P_DropItemsTick();assert(rewardSpawns==1);
    /* Old save with no DR suffix uses configured policy; no loot reroll. */
    assert(!P_DropItemsLoad(combined,ablen)&&!drCount&&!drPolicy.enabled);
    reset(1);config(1,0);p=player();a=soul();death(p,a);blocked=1;for(int i=0;i<DR_RETRY;++i)P_DropItemsTick();assert(!drCount&&!rewardSpawns);blocked=0;
    reset(1);config(1,0);p=player();a=soul();death(p,a);P_DropItemsForget(a);assert(!drCount);P_DropItemsTick();assert(!rewardSpawns);
    reset(1);config(1,0);p=player();a=soul();mobj_t *enemy=P_SpawnMobj(0,0,0,MT_UNDEAD);assert(P_DropItemsDeath(enemy,a)&&!drCount);assert(P_DropItemsDeath(NULL,a)&&!drCount);assert(!P_DropItemsDeath(p,enemy));
    config(1,1);assert(P_DropItemsDeath(enemy,a)&&drPending==1);P_DropItemsForget(a);assert(!drCount);
    /* Current creatures' real registry identity; direct fixture registration of each native actor. */
    reset(1);config(1,0);p=player();a=P_SpawnMobj(0,0,0,MT_SHOTGUY);a->flags=MF_SHOOTABLE|MF_COUNTKILL;hxMarine.enabled=1;hxMarines[0].actor=a;assert(P_AbyssalReplacement(a));
    death(p,a);P_DropItemsTick();assert(rewardSpawns==1&&actors[used-1].type==MT_MISC12);
    reset(1);config(0,0);p=player();a=P_SpawnMobj(0,0,0,MT_SHOTGUY);a->flags=MF_SHOOTABLE|MF_COUNTKILL;hxMarine.enabled=1;hxMarines[0].actor=a;assert(!P_DropItemsDeath(p,a));assert(P_DropItemsSave(NULL)==DR_BYTES);P_DropItemsSave(save);config(1,0);assert(P_DropItemsLoad(save,sizeof save)==sizeof save&&!drPolicy.enabled);
    reset(1);config(1,0);p=player();a=P_SpawnMobj(0,0,0,MT_VILE);a->flags=MF_SHOOTABLE;gh.actor=a;gamemode=registered;death(p,a);P_DropItemsTick();assert(rewardSpawns==1&&actors[used-1].type==MT_INV);
    reset(1);config(1,0);p=player();a=P_SpawnMobj(0,0,0,MT_UNDEAD);a->flags=MF_SHOOTABLE;hxHell.enabled=1;hx.actor=a;drPolicy.mega=100;death(p,a);P_DropItemsTick();assert(rewardSpawns==1&&actors[used-1].type==MT_MEGA);
    reset(1);config(1,0);p=player();a=P_SpawnMobj(0,0,0,MT_SKULL);a->flags=MF_SHOOTABLE;blPolicy.enabled=1;blRelease[0].used=1;blRelease[0].actor=a;drPolicy.berserk=100;death(p,a);P_DropItemsTick();assert(rewardSpawns==1&&actors[used-1].type==MT_MISC13);
    /* Save corruption: valid footer length, invalid version or item reference. */
    P_DropItemsSave(save);unsigned char bad[DR_BYTES];memcpy(bad,save,sizeof bad);bad[0]=99;assert(P_DropItemsLoad(bad,sizeof bad)==sizeof bad&&!drCount);
    assert(P_DropItemsLoad(save,sizeof save)==sizeof save&&drCount==1);memcpy(bad,save,sizeof bad);/* first live item index, deliberately out of range */
    memset(bad+16*4+4,0xff,4);assert(P_DropItemsLoad(bad,sizeof bad)==sizeof bad&&!drCount);
    assert(P_DropItemsLoad(save,sizeof save)==sizeof save&&drCount==1);memcpy(bad,save,sizeof bad);bad[16*4+12]=0xff;bad[16*4+13]=0xff;
    assert(P_DropItemsLoad(bad,sizeof bad)==sizeof bad&&!drCount);
    reset(1);config(1,0);p=player();a=soul();fixtureSprites[SPR_SOUL].numframes=0;death(p,a);assert(!drCount);assert(!drSupported(MT_MISC12));
    reset(1);config(1,0);p=player();a=soul();death(p,a);drRecords[0].ordinal=1;traceBlocked=1;
    /* All lateral candidates rejected by invisible line; exact source point remains legal. */
    P_DropItemsTick();assert(rewardSpawns==1&&actors[used-1].x==a->x&&actors[used-1].y==a->y);traceBlocked=0;
    states[S_SOUL].tics=6;states[S_SOUL].nextstate=S_SOUL2;states[S_SOUL2].sprite=SPR_SOUL;states[S_SOUL2].frame=1;states[S_SOUL2].nextstate=S_SOUL;states[S_SOUL2].tics=6;
    fixtureSprites[SPR_SOUL].numframes=2;pickupFrames[SPR_SOUL][1].lump[0]=1;assert(drSupported(MT_MISC12));pickupFrames[SPR_SOUL][1].lump[0]=-1;assert(!drSupported(MT_MISC12));
    reset(1);config(1,0);p=player();a=P_SpawnMobj(0,0,0,MT_SKULL);a->flags=MF_SHOOTABLE;blPolicy.enabled=1;blRelease[0].used=1;blRelease[0].actor=a;
    drPolicy.berserk=0;drPolicy.ammo[0]=drPolicy.ammo[2]=drPolicy.ammo[3]=0;drPolicy.ammo[1]=100;p_hellfire_drop=1;
    death(p,a);assert(drRecords[0].ordinal==2);P_DropItemsSave(save);assert(!memcmp(save+sizeof save-4,"DR02",4));assert(P_DropItemsLoad(save,sizeof save)==sizeof save&&drPending==1&&drRecords[0].ordinal==2);
    P_DropItemsTick();item=&actors[used-1];assert(item->type==MT_MISC22&&P_DropItemsHellfire(item));P_DropItemsSave(save);p_hellfire_drop=0;assert(P_DropItemsLoad(save,sizeof save)==sizeof save&&P_DropItemsHellfire(item));
    memcpy(bad,save,sizeof bad);memcpy(bad+sizeof bad-4,"DR01",4);bad[0]=1;assert(P_DropItemsLoad(bad,sizeof bad)==sizeof bad&&!drCount);
    netgame=true;P_DropItemsReset();assert(!drPolicy.enabled);netgame=false;
    puts("PASS: optional Hellfire Common shell replacement and DR02 restoration");
    puts("PASS: native registry reward identities, player attribution, infighting, duplicate rejection, deferred floor placement, timeout/removal, original item flags, DemonMarine ownership, FX age, DR01/AB round trip, disabled policy and malformed footer");
}
int main(void){assert(abyssal_regression_main()==0);dropTests();return 0;}
