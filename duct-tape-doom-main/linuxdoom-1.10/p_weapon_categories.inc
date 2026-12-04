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
    uint8_t selected[NUMWEAPONS],requestHost,requestId,lastKey;
} wcf_player_t;
static wcf_player_t wcf_players[MAXPLAYERS];
static int wcf_enabled;
static uint32_t wcf_available;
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
    return d&&d->host==host&&(s->owned&wcf_available&WCF_Bit(id))?id:0;
}
unsigned P_WcfActive(const player_t *p){return p?wcfSelected(p,wcfPlayer(p),(unsigned)p->readyweapon):0;}
int P_WcfGrantPickup(player_t *p,int host,const mobj_t *pickup){
    wcf_player_t*s=wcfPlayer(p);unsigned i;int granted=0;
    if(!s||!wcfAllowed()||host<0||host>=NUMWEAPONS||!pickup||
       (pickup->flags&MF_DROPPED)||pickup->spawnpoint.type<=0||!p->weaponowned[host])return 0;
    for(i=0;i<WCF_COUNT;++i){const wcf_definition_t*d=&wcf_definitions[i];uint32_t bit=WCF_Bit(d->id);
        if(d->host==host&&(wcf_available&bit)&&!(s->owned&bit)){s->owned|=bit;granted=d->id;break;}}
    return granted;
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
    if(!hasModule)return 0;
    if(!pressed||!P_FluidAmmoInputAllowed()||p->pendingweapon!=wp_nochange)return 1;
    host=(unsigned)p->readyweapon;id=wcfSelected(p,s,host);
    for(i=0;i<n;++i)if(choices[i].host==host&&choices[i].id==id)break;
    if(i<n){i=(i+1)%n;host=choices[i].host;id=choices[i].id;}
    else{host=choices[0].host;id=wcfSelected(p,s,host);}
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
    st=p->psprites[ps_weapon].state;
    if(!st)return NULL;
    for(i=0;i<2;++i)if(st==&states[d->attack[i]]){phase=(2u*((unsigned)p->refire%3u)+i)%3u;return d->fire[phase];}
    return d->idle;
}
int P_WcfPlaySound(const player_t*p){const wcf_definition_t*d=WCF_Find(P_WcfActive(p));return d&&R_WcfWeaponSound&&R_WcfWeaponSound(d->sound);}
void P_WcfReborn(int i){if(i>=0&&i<MAXPLAYERS){memset(&wcf_players[i],0,sizeof(wcf_players[i]));wcfClearRequest(&wcf_players[i]);}}
void P_WcfReset(void){int i;for(i=0;i<MAXPLAYERS;++i)P_WcfReborn(i);}
void P_WcfLevelChanged(void){int i;for(i=0;i<MAXPLAYERS;++i){wcfClearRequest(&wcf_players[i]);wcf_players[i].lastKey=0;}}
/* WV01 footer. Unknown ownership bits are retained, but unavailable modules
   resolve to the native host. Explicit bytes; player_t layout is unchanged. */
enum{WCF_HEADER=7,WCF_RECORD=4+NUMWEAPONS+2,WCF_PAYLOAD=MAXPLAYERS*WCF_RECORD,WCF_BYTES=WCF_HEADER+WCF_PAYLOAD};
size_t P_WcfSave(unsigned char*out){
    unsigned i,j;unsigned char*r;if(!out)return WCF_BYTES;
    memcpy(out,"WV01",4);out[4]=1;out[5]=WCF_PAYLOAD&255;out[6]=WCF_PAYLOAD>>8;r=out+WCF_HEADER;
    for(i=0;i<MAXPLAYERS;++i,r+=WCF_RECORD){wcf_player_t*s=&wcf_players[i];
        for(j=0;j<4;++j)r[j]=(unsigned char)(s->owned>>(8*j));
        memcpy(r+4,s->selected,NUMWEAPONS);r[4+NUMWEAPONS]=s->requestHost;r[5+NUMWEAPONS]=s->requestId;
        /* Static initialization before the first reset is also a valid empty record. */
        if(!s->owned){r[4+NUMWEAPONS]=WCF_NO_HOST;r[5+NUMWEAPONS]=0;}
    }return WCF_BYTES;
}
static int wcfValidSelection(uint32_t owned,unsigned host,unsigned id){const wcf_definition_t*d=WCF_Find(id);return !id||(id<32&&(owned&WCF_Bit(id))&&(!d||d->host==host));}
size_t P_WcfLoad(const unsigned char*data,size_t length){
    const unsigned char*r,*record;unsigned i,j;size_t n;wcf_player_t loaded[MAXPLAYERS];
    P_WcfReset();if(!data)return 0;
    record=length>=WCF_BYTES?data+length-WCF_BYTES:NULL;
    if(!record||memcmp(record,"WV01",4)){
        for(n=length<WCF_BYTES-1?length:WCF_BYTES-1;n>=WCF_HEADER;--n){r=data+length-n;if(!memcmp(r,"WV01",4)&&r[4]==1&&(r[5]|r[6]<<8)==WCF_PAYLOAD)return n;}return 0;
    }
    if(record[4]!=1||(record[5]|record[6]<<8)!=WCF_PAYLOAD)return WCF_BYTES;
    memset(loaded,0,sizeof(loaded));r=record+WCF_HEADER;
    for(i=0;i<MAXPLAYERS;++i,r+=WCF_RECORD){wcf_player_t*s=&loaded[i];
        for(j=0;j<4;++j)s->owned|=(uint32_t)r[j]<<(8*j);
        if(s->owned&1)return WCF_BYTES;
        for(j=0;j<NUMWEAPONS;++j){if(!wcfValidSelection(s->owned,j,r[4+j]))return WCF_BYTES;s->selected[j]=r[4+j];}
        s->requestHost=r[4+NUMWEAPONS];s->requestId=r[5+NUMWEAPONS];
        if(s->requestHost==WCF_NO_HOST){if(s->requestId)return WCF_BYTES;}
        else if(s->requestHost>=NUMWEAPONS||!wcfValidSelection(s->owned,s->requestHost,s->requestId))return WCF_BYTES;
        if(s->requestHost!=WCF_NO_HOST&&s->requestHost!=(unsigned)players[i].pendingweapon)wcfClearRequest(s);
        /* Consume the current held selector after restoring a mid-switch save. */
        if(players[i].cmd.buttons&BT_CHANGE)s->lastKey=1+((players[i].cmd.buttons&BT_WEAPONMASK)>>BT_WEAPONSHIFT);
    }
    memcpy(wcf_players,loaded,sizeof(loaded));return WCF_BYTES;
}
