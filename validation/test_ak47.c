/* Native psprite transition and actual WCF registry; only shot/re-fire actions
 * are mocked, so this does not exercise the real hitscan or sound pipeline. */
#include "doomdef.h"
#include "doomstat.h"
#include "p_local.h"
#include "p_weapon_categories.h"
#include "d_event.h"
extern void P_SetPsprite(player_t*,int,statenum_t);
#include <assert.h>
#include <stdio.h>
#include <string.h>
player_t players[MAXPLAYERS];
int consoleplayer,lan_session,arcade_active;
boolean netgame,deathmatch,demoplayback,demorecording;
state_t states[NUMSTATES];
weaponinfo_t weaponinfo[NUMWEAPONS];
static int shots,boost;
int P_BoostChaingunEnabled(void){return boost;}
static void fire(player_t *p,pspdef_t *s){(void)s;assert(p->ammo[am_clip]>0);p->ammo[am_clip]--;shots++;}
static void refire(player_t *p,pspdef_t *s){(void)s;if(p->cmd.buttons&BT_ATTACK){p->refire++;P_SetPsprite(p,ps_weapon,(statenum_t)P_WcfAttackState(p,S_CHAIN1));}else p->refire=0;}
static void setup(int id){player_t*p=players;memset(p,0,sizeof *p);P_WcfReset();P_WcfConfigure(1,0xffffffffu);p->readyweapon=wp_chaingun;p->pendingweapon=wp_nochange;p->weaponowned[wp_chaingun]=1;p->health=100;p->ammo[am_clip]=100;if(id)assert(P_WcfAcquire(p,wp_chaingun,id,0));assert(P_WcfActive(p)==id);shots=0;}
static void press(void){players[0].cmd.buttons=BT_ATTACK;P_SetPsprite(players,ps_weapon,(statenum_t)P_WcfAttackState(players,S_CHAIN1));}
static void tick(int held,int n){players[0].cmd.buttons=held?BT_ATTACK:0;for(int i=0;i<n;i++)P_MovePsprites(players);}
int main(void){
 states[S_CHAIN1].tics=4;states[S_CHAIN1].nextstate=S_CHAIN2;states[S_CHAIN1].action.acp2=(actionf_p2)fire;
 states[S_CHAIN2].tics=4;states[S_CHAIN2].nextstate=S_CHAIN3;states[S_CHAIN2].action.acp2=(actionf_p2)fire;
 states[S_CHAIN3].tics=0;states[S_CHAIN3].nextstate=S_CHAIN;states[S_CHAIN3].action.acp2=(actionf_p2)refire;
 states[S_CHAIN].tics=-1;states[S_CHAIN].nextstate=S_CHAIN;
 for(boost=0;boost<=1;boost++){
  setup(4);press();assert(shots==1&&players[0].psprites[ps_weapon].tics==3);tick(0,12);assert(shots==1&&players[0].ammo[am_clip]==99);
  press();tick(0,12);assert(shots==2&&players[0].ammo[am_clip]==98);
  setup(4);press();tick(1,3);assert(shots==2&&players[0].psprites[ps_weapon].state==&states[S_CHAIN2]);tick(1,3);assert(shots==3&&players[0].psprites[ps_weapon].state==&states[S_CHAIN1]);tick(0,12);assert(shots==3&&players[0].ammo[am_clip]==97);
  setup(0);press();tick(0,16);assert(shots==2);
  setup(1);press();tick(0,16);assert(shots==2);
 }
 puts("AK47: native psprite transitions, tap=1, hold alternates every 3 tics, release stops, ammo accounting, Boost isolation, native Chaingun/M16 preserved PASS");return 0;
}
