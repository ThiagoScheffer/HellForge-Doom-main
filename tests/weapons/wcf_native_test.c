/* Directly exercise the production included native controller. */
#include <assert.h>
#include "doomdef.h"
#include "doomstat.h"
#include "d_event.h"
#include "p_local.h"
#include "p_ammunition.h"
#include "p_weapon_categories.inc"
player_t players[MAXPLAYERS];
state_t states[NUMSTATES];
GameMode_t gamemode=commercial;
boolean netgame,deathmatch,demoplayback,demorecording;
int lan_session,arcade_active,myargc,gameepisode=1,gamemap=1;
char **myargv;
int M_CheckParm(char *name){for(int i=1;i<myargc;++i)if(!strcmp(myargv[i],name))return i;return 0;}
static int inputAllowed=1,soundCalls;
int P_FluidAmmoInputAllowed(void){return inputAllowed;}
static int sound(const char *name){assert(!strcmp(name,"wcf/m16/fire"));++soundCalls;return 1;}
static unsigned checks;
#define CHECK(x) do{++checks;assert(x);}while(0)
static int key(player_t*p,int host){p->cmd.buttons=BT_CHANGE|(host<<BT_WEAPONSHIFT);return P_WcfSelectionTick(p);}
static void release(player_t*p){p->cmd.buttons=0;CHECK(!P_WcfSelectionTick(p));}
static void commit(player_t*p){P_WcfCommit(p);p->readyweapon=p->pendingweapon;p->pendingweapon=wp_nochange;}
static void cycle(player_t*p,unsigned expected){release(p);CHECK(key(p,wp_chaingun));CHECK(p->pendingweapon==wp_chaingun);commit(p);CHECK(P_WcfActive(p)==expected);}
int main(void){
    player_t*p=&players[0];mobj_t pickup={0};unsigned char save[256]={0};char path[256];size_t size;
    const uint32_t mask=WCF_Bit(WCF_M16_ID);
    P_WcfReset();p->health=100;p->playerstate=PST_LIVE;p->pendingweapon=wp_nochange;p->readyweapon=wp_chaingun;p->weaponowned[wp_chaingun]=1;p->weaponowned[wp_pistol]=1;p->ammo[am_clip]=60;
    pickup.spawnpoint.type=2002;pickup.type=MT_CHAINGUN;pickup.flags=MF_SPECIAL;
    CHECK(P_WcfAssetPath(1,path,sizeof(path)));CHECK(!strcmp(path,"weapons/m16/assets.pk3"));CHECK(!P_WcfAssetPath(99,path,sizeof(path)));CHECK(!P_WcfAssetPath(1,path,3));
    char *argv[]={"doom","-wcf-root","/tmp/game"};myargc=3;myargv=argv;CHECK(P_WcfAssetPath(1,path,sizeof(path)));CHECK(!strcmp(path,"/tmp/game/weapons/m16/assets.pk3"));myargc=0;
    CHECK(!P_WcfPickupVariant(&pickup));CHECK(!P_WcfActive(p));CHECK(!key(p,wp_chaingun));release(p);
    P_WcfConfigure(1,0);CHECK(!P_WcfPickupVariant(&pickup));
    P_WcfConfigure(1,mask);P_WcfPickupChance(100);pickup.flags=MF_SPECIAL|MF_DROPPED;CHECK(!P_WcfPickupVariant(&pickup));pickup.flags=MF_SPECIAL;
    pickup.spawnpoint.type=0;CHECK(!P_WcfPickupVariant(&pickup));pickup.spawnpoint.type=2002;
    pickup.type=MT_MISC0;CHECK(!P_WcfPickupVariant(&pickup));pickup.type=MT_CHAINGUN;
    CHECK(P_WcfPickupVariant(&pickup)==1);P_WcfPickupChance(0);CHECK(!P_WcfPickupVariant(&pickup));P_WcfPickupChance(100);
    CHECK(!P_WcfAcquire(p,wp_pistol,1,1));p->weaponowned[wp_chaingun]=0;CHECK(!P_WcfAcquire(p,wp_chaingun,1,0));p->weaponowned[wp_chaingun]=1;
    CHECK(P_WcfAcquire(p,wp_chaingun,1,1)==1);CHECK(!P_WcfAcquire(p,wp_chaingun,1,1));CHECK(p->ammo[am_clip]==60);CHECK(!P_WcfActive(p));
    CHECK(key(p,wp_chaingun));CHECK(p->pendingweapon==wp_chaingun);CHECK(!P_WcfActive(p));commit(p);CHECK(P_WcfActive(p)==1);
    for(int i=0;i<100;++i){CHECK(key(p,wp_chaingun));CHECK(p->pendingweapon==wp_nochange);CHECK(P_WcfActive(p)==1);}
    p->psprites[ps_weapon].state=&states[S_CHAIN];CHECK(!strcmp(P_WcfSprite(p),"M16AA0"));
    p->psprites[ps_weapon].state=&states[S_CHAIN1];p->refire=0;CHECK(!strcmp(P_WcfSprite(p),"M16AB0"));
    p->psprites[ps_weapon].state=&states[S_CHAIN2];CHECK(!strcmp(P_WcfSprite(p),"M16AC0"));
    p->psprites[ps_weapon].state=&states[S_CHAIN1];p->refire=1;CHECK(!strcmp(P_WcfSprite(p),"M16AD0"));
    p->psprites[ps_weapon].state=&states[S_CHAIN2];p->psprites[ps_weapon].tics=1;CHECK(!strcmp(P_WcfSprite(p),"M16AE0"));p->psprites[ps_weapon].tics=0;
    CHECK(!P_WcfPlaySound(p));R_WcfWeaponSound=sound;CHECK(P_WcfPlaySound(p));CHECK(soundCalls==1);
    cycle(p,0);CHECK(!P_WcfPlaySound(p));cycle(p,1);
    release(p);CHECK(!key(p,wp_pistol));p->pendingweapon=wp_pistol;commit(p);CHECK(!P_WcfActive(p));
    release(p);CHECK(key(p,wp_chaingun));commit(p);CHECK(P_WcfActive(p)==1);
    P_WcfConfigure(0,mask);CHECK(!P_WcfActive(p));CHECK(!P_WcfPlaySound(p));P_WcfConfigure(1,mask);CHECK(P_WcfActive(p)==1);
    P_WcfConfigure(1,0);CHECK(!P_WcfActive(p));P_WcfConfigure(1,mask);CHECK(P_WcfActive(p)==1);
    netgame=1;CHECK(!P_WcfActive(p));netgame=0;lan_session=1;CHECK(!P_WcfActive(p));lan_session=0;
    demoplayback=1;CHECK(!P_WcfActive(p));demoplayback=0;demorecording=1;CHECK(!P_WcfActive(p));demorecording=0;
    deathmatch=1;CHECK(!P_WcfActive(p));deathmatch=0;arcade_active=1;CHECK(!P_WcfActive(p));arcade_active=0;
    release(p);inputAllowed=0;CHECK(key(p,wp_chaingun));CHECK(p->pendingweapon==wp_nochange);inputAllowed=1;release(p);
    // Save/load the selected variant and keep all stock arrays untouched.
    size=P_WcfSave(save+12);CHECK(size==P_WcfSave(NULL));CHECK(size==75);P_WcfReset();CHECK(!P_WcfActive(p));
    CHECK(P_WcfLoad(save,12+size)==size);CHECK(P_WcfActive(p)==1);CHECK(p->ammo[am_clip]==60);
    // Mid-switch round trip preserves the requested variant but does not commit it early.
    release(p);CHECK(key(p,wp_chaingun));CHECK(P_WcfActive(p)==1);size=P_WcfSave(save+12);P_WcfReset();
    CHECK(P_WcfLoad(save,12+size)==size);CHECK(P_WcfActive(p)==1);commit(p);CHECK(!P_WcfActive(p));cycle(p,1);
    size=P_WcfSave(save+12);for(size_t k=7;k<size;++k){CHECK(P_WcfLoad(save,12+k)==k);CHECK(!P_WcfActive(p));}
    CHECK(P_WcfLoad(save,12)==0);CHECK(!P_WcfActive(p));CHECK(P_WcfLoad(save,12+size)==size);CHECK(P_WcfActive(p)==1);
    const size_t owned=12+WCF_HEADER;save[owned]|=1;CHECK(P_WcfLoad(save,12+size)==size);CHECK(!P_WcfActive(p));save[owned]&=~1;
    save[owned+4+wp_chaingun]=31;CHECK(P_WcfLoad(save,12+size)==size);CHECK(!P_WcfActive(p));save[owned+4+wp_chaingun]=1;
    CHECK(P_WcfLoad(save,12+size)==size);CHECK(P_WcfActive(p)==1);
    // Unregistered future IDs remain in the ownership record, but fall back safely.
    save[owned+3]|=0x80;save[owned+4+wp_chaingun]=31;CHECK(P_WcfLoad(save,12+size)==size);CHECK(!P_WcfActive(p));
    unsigned char unknown[128];P_WcfSave(unknown);CHECK(unknown[WCF_HEADER+3]&0x80);CHECK(unknown[WCF_HEADER+4+wp_chaingun]==31);
    save[owned+4+wp_chaingun]=1;CHECK(P_WcfLoad(save,12+size)==size);CHECK(P_WcfActive(p)==1);
    // Disabling a module during a pending transition cancels its request.
    release(p);CHECK(key(p,wp_chaingun));P_WcfConfigure(0,mask);commit(p);CHECK(!P_WcfActive(p));P_WcfConfigure(1,mask);CHECK(P_WcfActive(p)==1);
    // A stock category overrides a pending module transition safely.
    release(p);CHECK(key(p,wp_chaingun));release(p);CHECK(!key(p,wp_pistol));p->pendingweapon=wp_pistol;commit(p);CHECK(!P_WcfActive(p));
    release(p);CHECK(key(p,wp_chaingun));commit(p);CHECK(P_WcfActive(p)==1);
    P_WcfLevelChanged();CHECK(P_WcfActive(p)==1);P_WcfReborn(0);CHECK(!P_WcfActive(p));CHECK(p->weaponowned[wp_chaingun]);
    wcf_choice_t choices[WCF_MAX_CHOICES];CHECK(WCF_Choices(wp_shotgun,(1u<<wp_shotgun)|(1u<<wp_supershotgun),mask,choices)==2);CHECK(choices[0].host==wp_shotgun&&choices[1].host==wp_supershotgun);
    CHECK(WCF_Choices(wp_chaingun,1u<<wp_chaingun,mask,choices)==2);CHECK(choices[0].id==0&&choices[1].id==1);
    CHECK(WCF_Choices(wp_fist,(1u<<wp_fist)|(1u<<wp_chainsaw),mask,choices)==2);CHECK(choices[1].host==wp_chainsaw);
    // Independent acquisition: first alternative owns the host only for routing.
    P_WcfReset();p->readyweapon=wp_pistol;p->pendingweapon=wp_chaingun;p->weaponowned[wp_chaingun]=1;
    CHECK(P_WcfAcquire(p,wp_chaingun,1,0));commit(p);CHECK(P_WcfActive(p)==1);
    CHECK(P_WcfHostVariant(p,wp_chaingun)==1);release(p);CHECK(key(p,wp_chaingun));CHECK(p->pendingweapon==wp_nochange);
    size=P_WcfSave(save+12);CHECK(size==75);P_WcfReset();CHECK(P_WcfLoad(save,12+size)==size);CHECK(P_WcfActive(p)==1);
    release(p);CHECK(key(p,wp_chaingun));CHECK(p->pendingweapon==wp_nochange);
    P_WcfConfigure(0,mask);CHECK(P_WcfHostVariant(p,wp_chaingun)==0);P_WcfConfigure(1,mask);CHECK(P_WcfActive(p)==1);
    // Native acquisition succeeds even when normal stock give would not grant ammo.
    CHECK(P_WcfAcquire(p,wp_chaingun,0,1));CHECK(!P_WcfAcquire(p,wp_chaingun,0,1));cycle(p,0);cycle(p,1);
    // Convert an actual v2 record to the exact v1 byte layout; v1 implies stock ownership.
    size=P_WcfSave(save+12);unsigned char legacy[WCF_OLD_BYTES];memcpy(legacy,save+12,WCF_HEADER);
    legacy[4]=1;legacy[5]=WCF_OLD_PAYLOAD&255;legacy[6]=WCF_OLD_PAYLOAD>>8;
    for(unsigned i=0;i<MAXPLAYERS;++i)memcpy(legacy+WCF_HEADER+i*WCF_OLD_RECORD,save+12+WCF_HEADER+i*WCF_RECORD,WCF_OLD_RECORD);
    CHECK(P_WcfLoad(legacy,sizeof legacy)==sizeof legacy);CHECK(P_WcfActive(p)==1);cycle(p,0);cycle(p,1);
    // Stable placement distribution independent of actor movement and RNG.
    P_WcfPickupChance(25);unsigned alternatives=0;
    for(unsigned i=0;i<200000;++i){pickup.spawnpoint.x=(int16_t)i;pickup.spawnpoint.y=(int16_t)(i>>16);unsigned v=P_WcfPickupVariant(&pickup);alternatives+=v!=0;pickup.x=(fixed_t)i;CHECK(P_WcfPickupVariant(&pickup)==v);}
    CHECK(alternatives>48000&&alternatives<52000);printf("PASS deterministic pickup rate: %u/200000\n",alternatives);
    printf("PASS native category state, acquisition, held-key cycle, frame/audio selection, WV01, fallback and lifecycle (%u assertions)\n",checks);
}
