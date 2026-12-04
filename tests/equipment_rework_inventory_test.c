/* Exercises the production native implementation, without SDL or an IWAD. */
#include <assert.h>
#include <stdio.h>
#include "doomdef.h"
#include "doomstat.h"
#include "p_ammunition.h"
#include "p_inventory.inc"
player_t players[MAXPLAYERS];
int consoleplayer,lan_session,arcade_active,gameepisode=1,gamemap=1;
boolean netgame,deathmatch,demoplayback,demorecording;
static int inputAllowed=1;
int P_FluidAmmoInputAllowed(void){return inputAllowed;}
static unsigned checks;
#define CHECK(x) do{++checks;assert(x);}while(0)
int main(void){
 player_t *p=&players[0];p->health=100;p->playerstate=PST_LIVE;
 P_InventoryReset();CHECK(!P_InventoryGive(p,1));P_InventoryConfigure(1,1,1);
 CHECK(!P_InventoryGive(p,99));CHECK(P_InventoryGive(p,1));
 CHECK(P_InventoryState(p,1).energy==120*TICRATE);CHECK(P_InventoryMode(p)==0);
 P_InventoryInput(EQUIPMENT_TOGGLE);P_InventoryTick(p);CHECK(P_InventoryVision(p)==1);
 CHECK(P_InventoryState(p,1).energy==120*TICRATE-1);CHECK(!P_InventoryClassic(p));
 CHECK(P_InventoryGive(p,1));CHECK(P_InventoryVision(p)==2);CHECK(P_InventoryState(p,1).level==2);
 CHECK(P_InventoryGive(p,1));CHECK(!P_InventoryGive(p,1));CHECK(P_InventoryState(p,1).energy==240*TICRATE);
 P_InventoryConfigure(1,0,0);CHECK(P_InventoryMode(p)==2);CHECK(P_InventoryVision(p)==1);CHECK(P_InventoryClassic(p));
 p->powers[pw_invulnerability]=1;CHECK(!P_InventoryMode(p));CHECK(!P_InventoryClassic(p));p->powers[pw_invulnerability]=0;
 P_InventoryInput(EQUIPMENT_MODE);P_InventoryTick(p);CHECK(P_InventoryMode(p)==1);
 P_InventoryInput(EQUIPMENT_MODE);P_InventoryTick(p);CHECK(P_InventoryMode(p)==2);
 unsigned e=P_InventoryState(p,1).energy;
 inputAllowed=0;P_InventoryInput(EQUIPMENT_TOGGLE);P_InventoryTick(p);CHECK(P_InventoryState(p,1).energy==e);inputAllowed=1;
 P_InventoryFocus(0);P_InventoryInput(EQUIPMENT_TOGGLE);P_InventoryTick(p);CHECK(P_InventoryState(p,1).energy==e);P_InventoryFocus(1);
 netgame=1;CHECK(!P_InventoryEnabled());CHECK(!P_InventoryVision(p));P_InventoryTick(p);CHECK(P_InventoryState(p,1).energy==e);netgame=0;
 demoplayback=1;CHECK(!P_InventoryEnabled());demoplayback=0;demorecording=1;CHECK(!P_InventoryEnabled());demorecording=0;
 arcade_active=1;CHECK(!P_InventoryEnabled());arcade_active=0;lan_session=1;CHECK(!P_InventoryEnabled());lan_session=0;
 CHECK(P_InventoryState(&players[1],1).level==0);
 unsigned char save[128]={0};size_t n=P_InventorySave(save+8);CHECK(n==P_InventorySave(NULL));
 P_InventoryReset();CHECK(!P_InventoryState(p,1).level);CHECK(P_InventoryLoad(save,8+n)==n);CHECK(P_InventoryState(p,1).energy==e);CHECK(P_InventoryMode(p)==2);
 for(unsigned k=7;k<n;k++){CHECK(P_InventoryLoad(save,8+k)==k);CHECK(!P_InventoryState(p,1).level);}
 CHECK(P_InventoryLoad(save,8)==0);CHECK(!P_InventoryState(p,1).level);
 save[8+8]=99;CHECK(P_InventoryLoad(save,8+n)==n);CHECK(!P_InventoryState(p,1).level);save[8+8]=2;
 CHECK(P_InventoryLoad(save,8+n)==n);CHECK(P_InventoryState(p,1).energy==e);
 P_InventoryConfigure(0,1,1);P_InventoryTick(p);CHECK(P_InventoryState(p,1).energy==e);CHECK(!P_InventoryMode(p));
 P_InventoryConfigure(1,1,1);for(unsigned k=e;k>0;k--){CHECK(P_InventoryState(p,1).energy==k);P_InventoryTick(p);}
 CHECK(!P_InventoryMode(p));CHECK(!P_InventoryState(p,1).active);CHECK(P_InventoryGive(p,1));CHECK(P_InventoryState(p,1).level==2);
 P_InventoryReborn(0);CHECK(!P_InventoryState(p,1).level);
 mobj_t backpack={0};backpack.spawnpoint.type=8;int selected=0,failed=0,successX=0,failX=0;
 for(int i=0;i<200000;++i){int yes=EQ_BackpackRoll(1+i/20000,1+(i/2000)%10,i%2000,i/37,90);selected+=yes;}
 CHECK(selected>29000&&selected<31000);printf("Backpack distribution: %d/200000 (%.3f%%)\n",selected,selected/2000.0);
 for(int x=1;x<100;++x){if(EQ_BackpackRoll(1,1,x,0,0))successX=x;else failX=x;}
 CHECK(successX&&failX);backpack.spawnpoint.x=failX;CHECK(!P_InventoryBackpack(p,&backpack));
 backpack.spawnpoint.x=successX;backpack.flags=MF_DROPPED;CHECK(!P_InventoryBackpack(p,&backpack));backpack.flags=0;
 P_InventoryConfigure(0,1,1);CHECK(!P_InventoryBackpack(p,&backpack));P_InventoryConfigure(1,1,1);
 CHECK(P_InventoryBackpack(p,&backpack));CHECK(P_InventoryState(p,1).level==2&&P_InventoryState(p,1).mode==2);CHECK(P_InventoryState(p,1).energy==120*TICRATE);CHECK(P_InventoryBackpack(p,&backpack)==EQUIPMENT_BACKPACK_RECHARGED);CHECK(P_InventoryState(p,1).energy==240*TICRATE);CHECK(!P_InventoryBackpack(p,&backpack));
 P_InventoryInput(EQUIPMENT_TOGGLE);P_InventoryTick(p);CHECK(P_InventoryVision(p)==2);
 n=P_InventorySave(save);P_InventoryReset();CHECK(P_InventoryLoad(save,n)==n);CHECK(P_InventoryMode(p)==2);
 P_InventoryReborn(0);CHECK(P_InventoryGive(p,1));CHECK(P_InventoryBackpack(p,&backpack));CHECK(P_InventoryState(p,1).energy==240*TICRATE);
 // Every collected backpack recharges an owned device, even on a failed discovery roll.
 backpack.spawnpoint.x=failX;P_InventoryReborn(0);CHECK(P_InventoryGive(p,1));
 CHECK(P_InventoryBackpack(p,&backpack)==EQUIPMENT_BACKPACK_RECHARGED);
 CHECK(P_InventoryState(p,1).energy==240*TICRATE&&P_InventoryState(p,1).level==1);
 CHECK(!P_InventoryState(p,1).active);CHECK(!P_InventoryBackpack(p,&backpack));
 P_InventoryInput(EQUIPMENT_TOGGLE);P_InventoryTick(p);CHECK(P_InventoryMode(p)==1);
 CHECK(P_InventoryBackpack(p,&backpack)==EQUIPMENT_BACKPACK_RECHARGED);CHECK(P_InventoryMode(p)==1);
 CHECK(P_InventoryState(p,1).energy==240*TICRATE);
 // Original successful roll upgrades an owned MK-I without losing charge or activation.
 backpack.spawnpoint.x=successX;CHECK(P_InventoryBackpack(p,&backpack)==EQUIPMENT_BACKPACK_ACQUIRED);
 CHECK(P_InventoryMode(p)==2&&P_InventoryState(p,1).energy==240*TICRATE);
 P_InventoryInput(EQUIPMENT_MODE);P_InventoryTick(p);CHECK(P_InventoryMode(p)==1);
 backpack.spawnpoint.x=failX;CHECK(P_InventoryBackpack(p,&backpack)==EQUIPMENT_BACKPACK_RECHARGED);
 CHECK(P_InventoryMode(p)==1&&P_InventoryState(p,1).energy==240*TICRATE);
 // Dropped/dynamic backpacks refill, but cannot discover a device.
 backpack.flags=MF_DROPPED;backpack.spawnpoint.type=0;P_InventoryTick(p);
 CHECK(P_InventoryBackpack(p,&backpack)==EQUIPMENT_BACKPACK_RECHARGED);
 CHECK(P_InventoryState(p,1).energy==240*TICRATE&&P_InventoryMode(p)==1);
 P_InventoryTick(p);P_InventoryConfigure(0,1,1);CHECK(!P_InventoryBackpack(p,&backpack));
 CHECK(P_InventoryState(p,1).energy==240*TICRATE-1);P_InventoryConfigure(1,1,1);
 for(int k=0;k<240*TICRATE;++k)P_InventoryTick(p);
 CHECK(P_InventoryState(p,1).energy==0&&!P_InventoryState(p,1).active);
 CHECK(P_InventoryBackpack(p,&backpack)==EQUIPMENT_BACKPACK_RECHARGED);
 CHECK(P_InventoryState(p,1).energy==240*TICRATE&&!P_InventoryState(p,1).active);
 CHECK(P_InventoryState(p,1).mode==1&&P_InventoryState(p,1).level==2);
 n=P_InventorySave(save);P_InventoryReset();CHECK(P_InventoryLoad(save,n)==n);
 CHECK(P_InventoryState(p,1).energy==240*TICRATE&&P_InventoryState(p,1).mode==1);
 P_InventoryReborn(0);CHECK(!P_InventoryBackpack(p,&backpack));
 CHECK(!P_InventoryState(p,1).level);puts("PASS native inventory state, input, energy, lifecycle and EQ01 serialization");printf("%u checks\n",checks);
}
