#include "p_wcf_energy.h"
/* Included by p_user.c. No new translation unit or player_t fields. */
#include "p_weapon_categories.h"
#include "../weapons/registry.h"
#include "m_argv.h"
#include "i_lan.h"
#include "m_arcade.h"
#include <stdio.h>
#include <string.h>
#define WCF_NO_HOST 255
/* Native ownership remains authoritative for the host. Extra modules are
   independently unlocked and selected. No extra native weapon states. */
typedef struct {
    uint32_t owned;
    uint16_t moduleOnly; /* native host bit is routing, not independent stock ownership */
    uint8_t selected[NUMWEAPONS],requestHost,requestId,lastKey,dualSide,scoped;
} wcf_player_t;
static wcf_player_t wcf_players[MAXPLAYERS];
static int wcf_enabled;
static uint32_t wcf_available;
static unsigned wcf_pickupChance=25,wcf_backpackChance=25;
static int wcf_altHeld,wcf_altRequest;
int (*R_WcfWeaponSound)(const char *logical)=NULL;
const wcf_definition_t *P_WcfDefinition(unsigned id){return WCF_Find(id);}
int P_WcfAssetPath(unsigned id,char *out,size_t capacity){
    const wcf_definition_t *d=WCF_Find(id);int arg,n;
    if(!d||!out||!capacity)return 0;
    arg=M_CheckParm("-wcf-root");
    if(arg){if(arg+1>=myargc||myargv[arg+1][0]=='-')return 0;n=snprintf(out,capacity,"%s/%s",myargv[arg+1],d->archive);}
    else n=snprintf(out,capacity,"%s",d->archive);
    return n>=0&&(size_t)n<capacity;
}
static wcf_player_t *wcfPlayer(const player_t *p){int i;for(i=0;i<MAXPLAYERS;++i)if(p==&players[i])return &wcf_players[i];return NULL;}
static int wcfAllowed(void){return wcf_enabled&&!netgame&&!lan_session&&!deathmatch&&!demoplayback&&!demorecording&&!arcade_active;}
static void wcfClearRequest(wcf_player_t*s){s->requestHost=WCF_NO_HOST;s->requestId=0;}
void P_WcfConfigure(int enabled,uint32_t available){
    int i;wcf_enabled=!!enabled;wcf_available=available;
    for(i=0;i<MAXPLAYERS;++i)if(!wcfAllowed()||(wcf_players[i].requestId&&!(available&WCF_Bit(wcf_players[i].requestId))))wcfClearRequest(&wcf_players[i]);
}
static unsigned wcfSelected(const player_t*p,const wcf_player_t*s,unsigned host){
    const wcf_definition_t*d;unsigned id;
    if(!s||!wcfAllowed()||host>=NUMWEAPONS||!p->weaponowned[host])return 0;
    id=s->selected[host];d=WCF_Find(id);
    if(d&&d->host==host&&(s->owned&wcf_available&WCF_Bit(id)))return id;
    if(s->moduleOnly&(1u<<host))for(id=1;id<32;++id){
        d=WCF_Find(id);if(d&&d->host==host&&(s->owned&wcf_available&WCF_Bit(id)))return id;
    }
    return 0;
}
int P_WcfModuleAvailable(unsigned id){return wcfAllowed()&&(wcf_available&WCF_Bit(id))!=0;}
unsigned P_WcfActive(const player_t *p){return p?wcfSelected(p,wcfPlayer(p),(unsigned)p->readyweapon):0;}
unsigned P_WcfHostVariant(const player_t*p,unsigned host){return p?wcfSelected(p,wcfPlayer(p),host):0;}
void P_WcfPickupChance(int percent){wcf_pickupChance=percent<0?0:percent>100?100:(unsigned)percent;}
static uint32_t wcfHash(uint32_t h,uint32_t v){h^=v;h*=UINT32_C(16777619);return h;}
void P_WcfBackpackChance(int percent){wcf_backpackChance=percent<0?0:percent>100?100:(unsigned)percent;}
void P_WcfBackpack(player_t*p,const mobj_t*a){
    uint32_t h=UINT32_C(0x92b4c081);wcf_player_t*s=wcfPlayer(p);
    if(!s||!wcfAllowed()||!a||a->spawnpoint.type!=8||!(a->flags&MF_SPECIAL)||(a->flags&MF_DROPPED)||
       !(wcf_available&WCF_Bit(5))||(s->owned&WCF_Bit(5)))return;
    h=wcfHash(h,(uint32_t)gameepisode);h=wcfHash(h,(uint32_t)gamemap);
    h=wcfHash(h,(uint16_t)a->spawnpoint.x);h=wcfHash(h,(uint16_t)a->spawnpoint.y);h=wcfHash(h,(uint16_t)a->spawnpoint.angle);
    h^=h>>16;h*=UINT32_C(0x7feb352d);h^=h>>15;h*=UINT32_C(0x846ca68b);h^=h>>16;
    if(h%100>=wcf_backpackChance)return;
    /* Native pistol remains owned; no duplicate ammunition grant. */
    p->weaponowned[wp_pistol]=true;
    if(P_WcfAcquire(p,wp_pistol,5,1))p->message="BACKPACK: DUAL 92S ACQUIRED";
}
void P_WcfShot(player_t*p){wcf_player_t*s=wcfPlayer(p);if(s&&P_WcfActive(p)==5)s->dualSide^=1;}
int P_WcfSemiAuto(const player_t*p){unsigned id=P_WcfActive(p);return id==6;}
void P_WcfAltInput(int down,int allowed){
    int edge=down&&!wcf_altHeld;wcf_altHeld=!!down;
    if(!allowed){P_WcfEnergyCancelInput();wcf_altRequest=0;wcf_players[consoleplayer].scoped=0;return;}
    if(edge&&P_WcfActive(&players[consoleplayer])==6)wcf_altRequest=1;
}
void P_WcfScopeTick(player_t*p){
    wcf_player_t*s=wcfPlayer(p);if(!s||p!=&players[consoleplayer])return;
    if(P_WcfActive(p)!=6||p->health<=0||p->playerstate!=PST_LIVE||p->pendingweapon!=wp_nochange||!P_FluidAmmoInputAllowed())s->scoped=0;
    else if(wcf_altRequest&&p->psprites[ps_weapon].state==&states[weaponinfo[p->readyweapon].readystate])s->scoped^=1;
    wcf_altRequest=0;
}
int P_WcfScoped(const player_t*p){
    wcf_player_t*s=wcfPlayer(p);if(!s||!s->scoped||P_WcfActive(p)!=6||p->health<=0||p->playerstate!=PST_LIVE||p->pendingweapon!=wp_nochange||!P_FluidAmmoInputAllowed())return 0;
    return p->psprites[ps_weapon].state==&states[weaponinfo[p->readyweapon].readystate]||p->psprites[ps_weapon].state==&states[S_PISTOL2];
}
unsigned P_WcfPickupVariant(const mobj_t*pickup){
    uint32_t h=UINT32_C(2166136261);unsigned i,n=0,eligible[31];
    if(!wcfAllowed()||!pickup||!(pickup->flags&MF_SPECIAL)||(pickup->flags&MF_DROPPED))return 0;
    for(i=0;i<WCF_COUNT;++i){const wcf_definition_t*d=&wcf_definitions[i];
        if(d->pickupActor==(int)pickup->type&&d->pickupMapType==pickup->spawnpoint.type&&P_WcfModuleAvailable(d->id))eligible[n++]=d->id;}
    if(!n)return 0;
    h=wcfHash(h,(uint32_t)gameepisode);h=wcfHash(h,(uint32_t)gamemap);
    h=wcfHash(h,(uint16_t)pickup->spawnpoint.x);h=wcfHash(h,(uint16_t)pickup->spawnpoint.y);
    h=wcfHash(h,(uint16_t)pickup->spawnpoint.angle);h=wcfHash(h,(uint16_t)pickup->spawnpoint.type);
    h^=h>>16;h*=UINT32_C(0x7feb352d);h^=h>>15;h*=UINT32_C(0x846ca68b);h^=h>>16;
    return h%100<wcf_pickupChance?eligible[(h/100)%n]:0;
}
/* Called only after the stock pickup path has granted the host and its normal ammo.
   A native pickup still counts when ammo is full and only the module was owned. */
int P_WcfAcquire(player_t*p,int host,unsigned id,int hadHost){
    wcf_player_t*s=wcfPlayer(p);const wcf_definition_t*d=WCF_Find(id);uint32_t bit=WCF_Bit(id);
    if(!s||host<0||host>=NUMWEAPONS||!p->weaponowned[host])return 0;
    if(!id){int fresh=(s->moduleOnly&(1u<<host))!=0;s->moduleOnly&=~(1u<<host);return fresh;}
    if(!d||d->host!=host||!P_WcfModuleAvailable(id)||(s->owned&bit))return 0;
    s->owned|=bit;
    if(!hadHost){s->moduleOnly|=1u<<host;s->selected[host]=(uint8_t)id;}
    return 1;
}
/* Intercept only a category containing a usable extension. All stock-only
   keys retain the original Doom logic, including SSG and Berserk rules. */
int P_WcfSelectionTick(player_t *p){
    wcf_player_t*s=wcfPlayer(p);unsigned key,host,id,n,i,category;int pressed,hasModule=0;
    uint32_t nativeOwned=0;wcf_choice_t choices[WCF_MAX_CHOICES];
    if(!s)return 0;
    key=(p->cmd.buttons&BT_CHANGE)?1+((p->cmd.buttons&BT_WEAPONMASK)>>BT_WEAPONSHIFT):0;
    pressed=key&&key!=s->lastKey;s->lastKey=(uint8_t)key;
    if(!wcfAllowed()||!p->health||p->playerstate!=PST_LIVE){wcfClearRequest(s);return 0;}
    if(!key)return 0;
    category=WCF_Category(key-1);
    for(i=0;i<NUMWEAPONS;++i)if(p->weaponowned[i])nativeOwned|=UINT32_C(1)<<i;
    if(gamemode!=commercial)nativeOwned&=~(UINT32_C(1)<<wp_supershotgun);
    if(gamemode==shareware)nativeOwned&=~((UINT32_C(1)<<wp_plasma)|(UINT32_C(1)<<wp_bfg));
    n=WCF_Choices(category,nativeOwned,s->owned&wcf_available,choices);
    for(i=0;i<n;++i)if(choices[i].id)hasModule=1;
    if(hasModule){unsigned write=0;for(i=0;i<n;++i){
        unsigned h=choices[i].host;
        if(!choices[i].id&&(s->moduleOnly&(1u<<h))&&wcfSelected(p,s,h))continue;
        choices[write++]=choices[i];
    }n=write;}
    if(!hasModule)return 0;
    if(!pressed||!P_FluidAmmoInputAllowed()||p->pendingweapon!=wp_nochange)return 1;
    host=(unsigned)p->readyweapon;id=wcfSelected(p,s,host);
    for(i=0;i<n;++i)if(choices[i].host==host&&choices[i].id==id)break;
    if(i<n){i=(i+1)%n;host=choices[i].host;id=choices[i].id;}
    else{host=choices[0].host;id=wcfSelected(p,s,host);}
    if(host==(unsigned)p->readyweapon&&id==P_WcfActive(p))return 1;
    s->requestHost=(uint8_t)host;s->requestId=(uint8_t)id;
    p->pendingweapon=(weapontype_t)host;
    return 1;
}
void P_WcfCommit(player_t *p){
    wcf_player_t*s=wcfPlayer(p);unsigned host=(unsigned)p->pendingweapon,id;const wcf_definition_t*d;
    if(!s)return;
    if(wcfAllowed()&&host<NUMWEAPONS&&host==s->requestHost&&p->weaponowned[host]){
        id=s->requestId;d=WCF_Find(id);
        if(!id||(d&&d->host==host&&(s->owned&wcf_available&WCF_Bit(id))))s->selected[host]=(uint8_t)id;
    }
    wcfClearRequest(s);
}
const char *P_WcfSprite(const player_t *p){
    const wcf_definition_t*d=WCF_Find(P_WcfActive(p));const state_t*st;unsigned i,phase;
    if(!d)return NULL;
    if(d->id==7||d->id==8)return P_WcfEnergySprite(p);
    st=p->psprites[ps_weapon].state;
    if(!st)return NULL;
    if(d->id==WCF_SRSG_ID){
        fa_transition_t transition;
        if(P_FluidAmmoGetTransition(p,&transition)&&transition.switching){
            static const char *const frames[]={"SRSGE0","SRSGF0","SRSGG0","SRSGH0","SRSGI0","SRSGJ0","SRSGK0","SRSGL0","SRSGM0"};
            unsigned age=(unsigned)transition.age, half=(unsigned)transition.duration/2;
            unsigned step=age<half?age*9/half:(unsigned)(transition.duration-age)*9/half;
            return frames[step<9?step:8];
        }
    }
    if(d->poses){
        if(d->id==5){wcf_player_t*s=wcfPlayer(p);unsigned start=s&&s->dualSide==0?6:0;
            for(i=start;i<start+6;++i)if(st==&states[d->poses[i].state]&&p->psprites[ps_weapon].tics>=d->poses[i].minTics)return d->poses[i].sprite;
            return d->idle;}
        int poseTics=p->psprites[ps_weapon].tics;
        if(d->id==WCF_SRSG_ID&&P_FluidAmmoSelected(p)==FA_BOLO)poseTics=(poseTics+1)/2;
        for(i=0;i<d->poseCount;++i)if(st==&states[d->poses[i].state]&&poseTics>=d->poses[i].minTics)return d->poses[i].sprite;
        return d->idle;
    }
    for(i=0;i<2;++i)if(st==&states[d->attack[i]]){if(i==1&&d->recovery&&p->psprites[ps_weapon].tics==1)return d->recovery;phase=(2u*((unsigned)p->refire%3u)+i)%3u;return d->fire[phase];}
    return d->idle;
}
int P_WcfPlaySound(const player_t*p){const wcf_definition_t*d=WCF_Find(P_WcfActive(p));return d&&R_WcfWeaponSound&&R_WcfWeaponSound(d->sound);}
int P_WcfAttackState(const player_t*p,int nativeState){const wcf_definition_t*d=WCF_Find(P_WcfActive(p));
    /* AK47: a single firing action per cycle. Held fire alternates the two authored poses. */
    if(d&&d->id==WCF_AK47_ID&&nativeState==S_CHAIN1)return (p->refire&1)?S_CHAIN2:S_CHAIN1;
    return d&&d->attackStart?d->attackStart:nativeState;
}
int P_WcfNextState(const player_t*p,int current,int next){
    return P_WcfActive(p)==WCF_AK47_ID&&current==S_CHAIN1&&next==S_CHAIN2?S_CHAIN3:next;
}
int P_WcfStateTics(const player_t*p,int state,int nativeTics){
    const wcf_definition_t*d=WCF_Find(P_WcfActive(p));unsigned i;
    if(d)for(i=0;i<d->timingCount;++i)if(d->timings[i].state==state&&d->timings[i].tics>0)return d->timings[i].tics*(d->id==WCF_SRSG_ID&&P_FluidAmmoSelected(p)==FA_BOLO?2:1);
    return nativeTics;
}
int P_WcfGameDamage(const player_t*p){const wcf_definition_t*d=WCF_Find(P_WcfActive(p));return d?d->gameDamage:0;}
void P_WcfTickSound(const player_t*p){
    const wcf_definition_t*d=WCF_Find(P_WcfActive(p));
    if(d&&d->id==WCF_SRSG_ID){
        const pspdef_t *psp=&p->psprites[ps_weapon];
        const char *sound=psp->state==&states[S_SGUN5]?"wcf/srsg/reload1":psp->state==&states[S_SGUN8]?"wcf/srsg/reload2":NULL;
        if(sound&&psp->tics==P_WcfStateTics(p,(int)(psp->state-states),0)-1&&R_WcfWeaponSound)R_WcfWeaponSound(sound);
        return;
    }
    if(d&&d->cueSound&&R_WcfWeaponSound&&p->psprites[ps_weapon].state==&states[d->cueState]&&p->psprites[ps_weapon].tics==d->cueTics)R_WcfWeaponSound(d->cueSound);
}
void P_WcfReborn(int i){if(i>=0&&i<MAXPLAYERS){memset(&wcf_players[i],0,sizeof(wcf_players[i]));wcfClearRequest(&wcf_players[i]);}}
void P_WcfReset(void){int i;wcf_altHeld=wcf_altRequest=0;for(i=0;i<MAXPLAYERS;++i)P_WcfReborn(i);}
void P_WcfLevelChanged(void){int i;wcf_altHeld=wcf_altRequest=0;for(i=0;i<MAXPLAYERS;++i){wcfClearRequest(&wcf_players[i]);wcf_players[i].lastKey=0;wcf_players[i].scoped=0;}}
/* WV01 footer. Unknown ownership bits are retained, but unavailable modules
   resolve to the native host. Explicit bytes; player_t layout is unchanged. */
enum{WCF_HEADER=7,WCF_OLD_RECORD=4+NUMWEAPONS+2,WCF_OLD_PAYLOAD=MAXPLAYERS*WCF_OLD_RECORD,WCF_OLD_BYTES=WCF_HEADER+WCF_OLD_PAYLOAD,WCF_V2_RECORD=WCF_OLD_RECORD+2,WCF_V2_PAYLOAD=MAXPLAYERS*WCF_V2_RECORD,WCF_V2_BYTES=WCF_HEADER+WCF_V2_PAYLOAD,WCF_RECORD=WCF_V2_RECORD+1,WCF_PAYLOAD=MAXPLAYERS*WCF_RECORD,WCF_BYTES=WCF_HEADER+WCF_PAYLOAD};
size_t P_WcfSave(unsigned char*out){
    unsigned i,j;unsigned char*r;if(!out)return WCF_BYTES;
    memcpy(out,"WV01",4);out[4]=4;out[5]=WCF_PAYLOAD&255;out[6]=WCF_PAYLOAD>>8;r=out+WCF_HEADER;
    for(i=0;i<MAXPLAYERS;++i,r+=WCF_RECORD){wcf_player_t*s=&wcf_players[i];
        for(j=0;j<4;++j)r[j]=(unsigned char)(s->owned>>(8*j));
        memcpy(r+4,s->selected,NUMWEAPONS);r[4+NUMWEAPONS]=s->requestHost;r[5+NUMWEAPONS]=s->requestId;
        /* Static initialization before the first reset is also a valid empty record. */
        if(!s->owned){r[4+NUMWEAPONS]=WCF_NO_HOST;r[5+NUMWEAPONS]=0;}
        r[WCF_OLD_RECORD]=s->moduleOnly&255;r[WCF_OLD_RECORD+1]=s->moduleOnly>>8;r[WCF_V2_RECORD]=s->dualSide;
    }return WCF_BYTES;
}
static int wcfValidSelection(uint32_t owned,unsigned host,unsigned id){const wcf_definition_t*d=WCF_Find(id);return !id||(id<32&&(owned&WCF_Bit(id))&&(!d||d->host==host));}
size_t P_WcfLoad(const unsigned char*data,size_t length){
    const unsigned char*r,*record=NULL;unsigned i,j,stride;size_t n,bytes=0;wcf_player_t loaded[MAXPLAYERS];
    P_WcfReset();if(!data)return 0;
    for(n=length<WCF_BYTES?length:WCF_BYTES;n>=WCF_HEADER;--n){
        r=data+length-n;if(memcmp(r,"WV01",4))continue;
        if((r[4]==3||r[4]==4)&&(r[5]|r[6]<<8)==WCF_PAYLOAD){if(n!=WCF_BYTES)return n;record=r;bytes=n;break;}
        if(r[4]==2&&(r[5]|r[6]<<8)==WCF_V2_PAYLOAD){if(n!=WCF_V2_BYTES)return n;record=r;bytes=n;break;}
        if(r[4]==1&&(r[5]|r[6]<<8)==WCF_OLD_PAYLOAD){if(n!=WCF_OLD_BYTES)return n;record=r;bytes=n;break;}
        if(n==WCF_BYTES||n==WCF_V2_BYTES||n==WCF_OLD_BYTES)return n;
    }
    if(!record)return 0;
    stride=record[4]>=3?WCF_RECORD:record[4]==2?WCF_V2_RECORD:WCF_OLD_RECORD;
    memset(loaded,0,sizeof(loaded));r=record+WCF_HEADER;
    for(i=0;i<MAXPLAYERS;++i,r+=stride){wcf_player_t*s=&loaded[i];
        for(j=0;j<4;++j)s->owned|=(uint32_t)r[j]<<(8*j);
        if(s->owned&1)return bytes;
        if(stride==WCF_RECORD){if(r[WCF_V2_RECORD]>1)return bytes;s->dualSide=r[WCF_V2_RECORD];}
        if(stride>=WCF_V2_RECORD){s->moduleOnly=r[WCF_OLD_RECORD]|(r[WCF_OLD_RECORD+1]<<8);if(s->moduleOnly&~((1u<<NUMWEAPONS)-1u))return bytes;}
        for(j=0;j<NUMWEAPONS;++j){if(!(record[4]<4&&j==wp_supershotgun&&r[4+j]==WCF_SRSG_ID&&(s->owned&WCF_Bit(WCF_SRSG_ID)))&&!wcfValidSelection(s->owned,j,r[4+j]))return bytes;s->selected[j]=r[4+j];}
        s->requestHost=r[4+NUMWEAPONS];s->requestId=r[5+NUMWEAPONS];
        if(s->requestHost==WCF_NO_HOST){if(s->requestId)return bytes;}
        else if(s->requestHost>=NUMWEAPONS||(!(record[4]<4&&s->requestHost==wp_supershotgun&&s->requestId==WCF_SRSG_ID&&(s->owned&WCF_Bit(WCF_SRSG_ID)))&&!wcfValidSelection(s->owned,s->requestHost,s->requestId)))return bytes;
        if(s->requestHost!=WCF_NO_HOST&&s->requestHost!=(unsigned)players[i].pendingweapon)wcfClearRequest(s);
        /* Permanent retirement, unlike a temporarily unavailable module.
           Preserve the native Shotgun carrier as ordinary stock ownership.
           Do not alter ammo, native state, or unrelated module records. */
        if(s->owned&WCF_Bit(WCF_RETIRED_CRANIUM_ID)){
            s->owned&=~WCF_Bit(WCF_RETIRED_CRANIUM_ID);
            s->moduleOnly&=~(1u<<wp_shotgun);
            for(j=0;j<NUMWEAPONS;++j)if(s->selected[j]==WCF_RETIRED_CRANIUM_ID)s->selected[j]=0;
            if(s->requestId==WCF_RETIRED_CRANIUM_ID)wcfClearRequest(s);
        }
        /* Consume the current held selector after restoring a mid-switch save. */
        if(players[i].cmd.buttons&BT_CHANGE)s->lastKey=1+((players[i].cmd.buttons&BT_WEAPONMASK)>>BT_WEAPONSHIFT);
    }
    /* v1-v3 used the SSG carrier for SRSG. Migrate after the entire footer
       validates; keep real stock SSG ownership and never replay a shot. */
    if(record[4]<4)for(i=0;i<MAXPLAYERS;++i){
        wcf_player_t *s=&loaded[i];player_t *p=&players[i];
        if(!(s->owned&WCF_Bit(WCF_SRSG_ID)))continue;
        int only=(s->moduleOnly&(1u<<wp_supershotgun))!=0;
        int active=s->selected[wp_supershotgun]==WCF_SRSG_ID||only;
        int pending=s->requestHost==wp_supershotgun&&s->requestId==WCF_SRSG_ID;
        if(!p->weaponowned[wp_shotgun]){p->weaponowned[wp_shotgun]=true;s->moduleOnly|=1u<<wp_shotgun;s->selected[wp_shotgun]=WCF_SRSG_ID;}
        if(active)s->selected[wp_shotgun]=WCF_SRSG_ID;
        s->selected[wp_supershotgun]=0;s->moduleOnly&=~(1u<<wp_supershotgun);
        if(only)p->weaponowned[wp_supershotgun]=false;
        if(p->readyweapon==wp_supershotgun&&active){
            p->readyweapon=wp_shotgun;p->pendingweapon=wp_nochange;
            p->psprites[ps_weapon].state=&states[weaponinfo[wp_shotgun].readystate];
            p->psprites[ps_weapon].tics=1;p->psprites[ps_weapon].sy=32*FRACUNIT;
            p->psprites[ps_flash].state=NULL;p->extralight=0;p->refire=0;wcfClearRequest(s);
        }else if(pending||(only&&p->pendingweapon==wp_supershotgun)){
            p->pendingweapon=wp_shotgun;s->requestHost=wp_shotgun;s->requestId=WCF_SRSG_ID;
        }
    }
    memcpy(wcf_players,loaded,sizeof(loaded));return bytes;
}
