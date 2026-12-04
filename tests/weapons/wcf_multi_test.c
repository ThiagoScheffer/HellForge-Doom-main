/* Production category controller plus real P_SetPsprite/P_MovePsprites and
   native weaponinfo. Mock action callbacks stand in for live actors/collision. */
#define main wcf_legacy_fixture
#include "wcf_native_test.c"
#undef main
#include "d_items.h"
extern void P_SetPsprite(player_t*,int,statenum_t);
int P_BoostChaingunEnabled(void){return 0;}
static unsigned fireEvents,refireEvents,boltCues;
static int multiSound(const char*name){
    if(!strcmp(name,"wcf/bolt_rifle/bolt"))++boltCues;
    else CHECK(!strcmp(name,"wcf/bolt_rifle/fire"));
    return 1;
}
static void shot(void*player,void*ps){player_t*p=player;(void)ps;++fireEvents;--p->ammo[weaponinfo[p->readyweapon].ammo];}
static void refire(void*p,void*ps){(void)p;(void)ps;++refireEvents;}
static void step(player_t*p,unsigned cat,unsigned host,unsigned id){release(p);CHECK(key(p,cat));CHECK(p->pendingweapon==host);commit(p);CHECK(P_WcfActive(p)==id);}
static void initPlayer(player_t*p){memset(p,0,sizeof(*p));P_WcfReset();p->health=100;p->playerstate=PST_LIVE;p->pendingweapon=wp_nochange;p->readyweapon=wp_chaingun;p->weaponowned[wp_chaingun]=1;p->weaponowned[wp_pistol]=1;p->ammo[am_clip]=50;p->ammo[am_shell]=20;}
int main(void){
    const uint32_t all=WCF_Bit(1)|WCF_Bit(2)|WCF_Bit(3);
    player_t*p=&players[0];unsigned char save[128];
    initPlayer(p);P_WcfConfigure(1,all);R_WcfWeaponSound=multiSound;
    CHECK(WCF_COUNT==2);CHECK(!WCF_Find(3));CHECK(P_WcfAcquire(p,wp_chaingun,1,0));CHECK(P_WcfActive(p)==1);
    CHECK(P_WcfAcquire(p,wp_chaingun,2,1));CHECK(!P_WcfAcquire(p,wp_chaingun,3,1));
    cycle(p,2);cycle(p,1);CHECK(P_WcfAcquire(p,wp_chaingun,0,1));cycle(p,2);cycle(p,0);cycle(p,1);cycle(p,2);
    /* Construct a genuine WV01 v2 record containing the retired module,
       using the existing serializer to reproduce the old byte layout. */
    p->weaponowned[wp_shotgun]=1;p->weaponowned[wp_supershotgun]=1;
    p->readyweapon=wp_shotgun;p->pendingweapon=wp_shotgun;
    wcf_players[0].owned|=WCF_Bit(3);wcf_players[0].moduleOnly|=1u<<wp_shotgun;
    wcf_players[0].selected[wp_shotgun]=3;wcf_players[0].requestHost=wp_shotgun;wcf_players[0].requestId=3;
    CHECK(P_WcfSave(save)==75);P_WcfReset();CHECK(P_WcfLoad(save,75)==75);
    CHECK(!P_WcfActive(p));CHECK(p->weaponowned[wp_shotgun]&&p->weaponowned[wp_supershotgun]);
    CHECK(p->ammo[am_shell]==20&&p->ammo[am_clip]==50);
    CHECK(!(wcf_players[0].owned&WCF_Bit(3)));CHECK(!(wcf_players[0].moduleOnly&(1u<<wp_shotgun)));
    CHECK(wcf_players[0].selected[wp_shotgun]==0&&wcf_players[0].requestHost==255&&wcf_players[0].requestId==0);
    CHECK((wcf_players[0].owned&(WCF_Bit(1)|WCF_Bit(2)))==(WCF_Bit(1)|WCF_Bit(2)));
    CHECK(P_WcfHostVariant(p,wp_chaingun)==2);commit(p);release(p);CHECK(!key(p,wp_shotgun));
    wcf_choice_t choices[WCF_MAX_CHOICES];CHECK(WCF_Choices(wp_shotgun,(1u<<wp_shotgun)|(1u<<wp_supershotgun),all,choices)==2);
    CHECK(choices[0].host==wp_shotgun&&choices[0].id==0&&choices[1].host==wp_supershotgun&&choices[1].id==0);
    step(p,wp_chaingun,wp_chaingun,2);CHECK(P_WcfSave(save)==75);P_WcfReset();CHECK(P_WcfLoad(save,75)==75);CHECK(P_WcfActive(p)==2);
    CHECK(!(wcf_players[0].owned&WCF_Bit(3)));
    P_WcfConfigure(1,all&~WCF_Bit(2));CHECK(P_WcfActive(p)==0);P_WcfConfigure(1,all);CHECK(P_WcfActive(p)==2);
    CHECK(P_WcfGameDamage(p)==75);CHECK(P_WcfAttackState(p,S_CHAIN1)==S_PISTOL2);CHECK(P_WcfStateTics(p,S_PISTOL2,6)==2);CHECK(P_WcfStateTics(p,S_PISTOL3,4)==41);
    /* Use stock state IDs and exact stock transition graph; mocked callbacks
       count the action events without invoking a live map or shooting actors. */
    states[S_PISTOL2].tics=6;states[S_PISTOL2].action.acp2=shot;states[S_PISTOL2].nextstate=S_PISTOL3;
    states[S_PISTOL3].tics=4;states[S_PISTOL3].nextstate=S_PISTOL4;
    states[S_PISTOL4].tics=5;states[S_PISTOL4].action.acp2=refire;states[S_PISTOL4].nextstate=S_PISTOL;
    states[S_CHAIN].tics=1;states[S_CHAIN].nextstate=S_CHAIN;
    const char*expected[]={"SAKOC0","SAKOD0","SAKOE0","SAKOF0","SAKOG0","SAKOH0","SAKOI0","SAKOJ0","SAKOK0","SAKOL0","SAKOM0","SAKOA0"};
    const int spans[]={3,3,3,3,5,5,5,3,3,3,2,3};
    P_SetPsprite(p,ps_weapon,P_WcfAttackState(p,S_CHAIN1));CHECK(p->ammo[am_clip]==49&&fireEvents==1);CHECK(!strcmp(P_WcfSprite(p),"SAKOB0"));
    P_MovePsprites(p);CHECK(!strcmp(P_WcfSprite(p),"SAKOB0"));P_MovePsprites(p);
    unsigned elapsed=2;
    for(unsigned i=0;i<12;++i)for(int t=0;t<spans[i];++t){CHECK(!strcmp(P_WcfSprite(p),expected[i]));P_MovePsprites(p);++elapsed;}
    CHECK(elapsed==43&&fireEvents==1&&refireEvents==1&&boltCues==1&&p->ammo[am_clip]==49);CHECK(p->psprites[ps_weapon].state==&states[S_PISTOL4]);P_MovePsprites(p);CHECK(p->psprites[ps_weapon].state==&states[S_CHAIN]);
    CHECK(states[S_PISTOL2].tics==6&&states[S_PISTOL3].tics==4&&states[S_PISTOL4].tics==5);
    /* Disable during recovery, no extra shot, return to host ready. */
    P_SetPsprite(p,ps_weapon,S_PISTOL2);P_MovePsprites(p);P_MovePsprites(p);P_WcfConfigure(0,all);
    CHECK(!P_WcfActive(p)&&P_WcfAttackState(p,S_CHAIN1)==S_CHAIN1&&P_WcfStateTics(p,S_PISTOL2,6)==6);
    for(int i=0;i<46;++i)P_MovePsprites(p);
    CHECK(fireEvents==2&&refireEvents==2&&p->psprites[ps_weapon].state==&states[S_CHAIN]);
    P_WcfConfigure(1,all);
    /* Same pickup chance applies to the host group, not independently to each module. */
    P_WcfPickupChance(25);mobj_t pickup={0};pickup.flags=MF_SPECIAL;pickup.type=MT_CHAINGUN;pickup.spawnpoint.type=2002;unsigned counts[4]={0};
    for(unsigned i=0;i<200000;++i){pickup.spawnpoint.x=(int16_t)i;pickup.spawnpoint.y=(int16_t)(i>>16);unsigned id=P_WcfPickupVariant(&pickup);CHECK(id<=2);++counts[id];}
    CHECK(counts[1]+counts[2]>48000&&counts[1]+counts[2]<52000&&counts[1]>23500&&counts[1]<26500&&counts[2]>23500&&counts[2]<26500);
    pickup.type=MT_SHOTGUN;pickup.spawnpoint.type=2001;P_WcfPickupChance(100);CHECK(!P_WcfPickupVariant(&pickup));pickup.flags|=MF_DROPPED;CHECK(!P_WcfPickupVariant(&pickup));
    printf("PASS multi-module cycle, save, native psprite stepping, sound cues, retired-module migration and host distribution (%u assertions; M16 %u, Bolt %u)\n",checks,counts[1],counts[2]);
    return 0;
}
