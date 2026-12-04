/* Included by p_user.c so existing native build manifests need no new TU. */
#include "p_inventory.h"
#include "p_inventory_policy.h"
#include "i_lan.h"
#include "m_arcade.h"
#include <string.h>
static const equipment_definition_t equipmentDefs[EQUIPMENT_COUNT] = {
    {EQUIPMENT_NIGHT_AMPLIFIER,2,120*TICRATE,240*TICRATE}
};
static equipment_state_t equipment[MAXPLAYERS][EQUIPMENT_COUNT];
static int equipmentEnabled,equipmentAdaptive,equipmentSpectral,equipmentRequest,equipmentFocused=1;
void P_InventoryFocus(int focused){equipmentFocused=!!focused;if(!focused)equipmentRequest=0;}
static int equipmentSlot(int id) {
    int i; for(i=0;i<EQUIPMENT_COUNT;i++) if(equipmentDefs[i].id==id)return i;
    return -1;
}
static int equipmentPlayer(const player_t *p) {
    int i; for(i=0;i<MAXPLAYERS;i++)if(p==&players[i])return i;
    return -1;
}
void P_InventoryConfigure(int enabled,int adaptive,int spectral) {
    equipmentEnabled=!!enabled;equipmentAdaptive=!!adaptive;equipmentSpectral=!!spectral;
    equipmentRequest=0;
}
int P_InventoryEnabled(void) {
    return equipmentEnabled&&!netgame&&!lan_session&&!deathmatch&&!demoplayback&&!demorecording&&!arcade_active;
}
equipment_state_t P_InventoryState(const player_t *p,int id) {
    equipment_state_t empty={0};int i=equipmentPlayer(p),j=equipmentSlot(id);
    return i>=0&&j>=0?equipment[i][j]:empty;
}
int P_InventoryGive(player_t *p,int id) {
    int i=equipmentPlayer(p),j=equipmentSlot(id);equipment_state_t *s;unsigned energy;
    if(!P_InventoryEnabled()||i<0||j<0)return 0;
    s=&equipment[i][j];
    if(s->level>=equipmentDefs[j].maxLevel&&s->energy>=equipmentDefs[j].capacity)return 0;
    if(s->level<equipmentDefs[j].maxLevel){++s->level;s->mode=s->level==2?2:1;}
    energy=(unsigned)s->energy+equipmentDefs[j].recharge;
    s->energy=(uint16_t)(energy>equipmentDefs[j].capacity?equipmentDefs[j].capacity:energy);
    return 1;
}
/* All collected backpacks refill owned equipment. Only original map pickups
   can discover or upgrade MK-II (stable per-map roll, no gameplay RNG). */
int P_InventoryBackpack(player_t *p,const mobj_t *pickup){
    int i=equipmentPlayer(p),owned,discover;equipment_state_t *s;
    if(!P_InventoryEnabled()||i<0||!pickup)return EQUIPMENT_BACKPACK_NONE;
    s=&equipment[i][0];owned=s->level>0;
    discover=s->level<2&&!(pickup->flags&MF_DROPPED)&&pickup->spawnpoint.type>0&&
        EQ_BackpackRoll(gameepisode,gamemap,pickup->spawnpoint.x,pickup->spawnpoint.y,pickup->spawnpoint.angle);
    if(discover){
        s->level=2;s->mode=2;
        s->energy=owned?equipmentDefs[0].capacity:equipmentDefs[0].recharge;
        return EQUIPMENT_BACKPACK_ACQUIRED;
    }
    if(owned&&s->energy<equipmentDefs[0].capacity){
        s->energy=equipmentDefs[0].capacity;
        return EQUIPMENT_BACKPACK_RECHARGED;
    }
    return EQUIPMENT_BACKPACK_NONE;
}
int P_InventoryMode(const player_t *p) {
    equipment_state_t s=P_InventoryState(p,EQUIPMENT_NIGHT_AMPLIFIER);
    if(!P_InventoryEnabled()||!p||p->playerstate!=PST_LIVE||p->health<=0||!s.active||!s.energy||!s.level||p->powers[pw_invulnerability])return 0;
    return s.level>=2&&s.mode==2?2:1;
}
int P_InventoryVision(const player_t *p) {int mode=P_InventoryMode(p);return mode==2&&!equipmentSpectral?1:mode;}
int P_InventoryClassic(const player_t *p) {return !equipmentAdaptive&&P_InventoryVision(p)>0;}
void P_InventoryClearInput(void){equipmentRequest=0;}
void P_InventoryInput(int action){if(P_InventoryEnabled()&&equipmentFocused&&P_FluidAmmoInputAllowed()&&(action==EQUIPMENT_TOGGLE||action==EQUIPMENT_MODE))equipmentRequest|=action;}
void P_InventoryTick(player_t *p) {
    int i=equipmentPlayer(p),j;int requested=0;
    if(i<0)return;
    if(i==consoleplayer){requested=equipmentRequest;equipmentRequest=0;}
    if(p->playerstate!=PST_LIVE||p->health<=0){for(j=0;j<EQUIPMENT_COUNT;j++)equipment[i][j].active=0;return;}
    if(!P_InventoryEnabled()||!equipmentFocused||!P_FluidAmmoInputAllowed())return;
    for(j=0;j<EQUIPMENT_COUNT;j++){
        equipment_state_t *s=&equipment[i][j];
        if(equipmentDefs[j].id==EQUIPMENT_NIGHT_AMPLIFIER){
            if((requested&EQUIPMENT_MODE)&&s->level>=2)s->mode=s->mode==2?1:2;
            if((requested&EQUIPMENT_TOGGLE)&&s->level&&s->energy)s->active=!s->active;
        }
        if(s->active&&s->energy&&!--s->energy)s->active=0;
    }
}
void P_InventoryReset(void){memset(equipment,0,sizeof(equipment));equipmentRequest=0;}
void P_InventoryReborn(int i){if(i>=0&&i<MAXPLAYERS)memset(equipment[i],0,sizeof(equipment[i]));equipmentRequest=0;}
/* EOF extension, written last, read first. Explicit LE fields, no native padding. */
enum { EQ_HEADER=7, EQ_RECORD=6, EQ_PAYLOAD=MAXPLAYERS*EQUIPMENT_COUNT*EQ_RECORD, EQ_BYTES=EQ_HEADER+EQ_PAYLOAD };
size_t P_InventorySave(unsigned char *out){
    int i,j;unsigned char *r;if(!out)return EQ_BYTES;
    memcpy(out,"EQ01",4);out[4]=1;out[5]=EQ_PAYLOAD&255;out[6]=EQ_PAYLOAD>>8;r=out+EQ_HEADER;
    for(i=0;i<MAXPLAYERS;i++)for(j=0;j<EQUIPMENT_COUNT;j++,r+=EQ_RECORD){
        equipment_state_t s=equipment[i][j];r[0]=equipmentDefs[j].id;r[1]=s.level;r[2]=s.active;r[3]=s.mode;r[4]=s.energy&255;r[5]=s.energy>>8;
    }return EQ_BYTES;
}
size_t P_InventoryLoad(const unsigned char *data,size_t length){
    const unsigned char *record,*r;int i,j;size_t n;P_InventoryReset();
    if(!data)return 0;
    record=length>=EQ_BYTES?data+length-EQ_BYTES:NULL;
    if(!record||memcmp(record,"EQ01",4)){
        /* Retire only a recognizable truncated footer. */
        for(n=length<EQ_BYTES-1?length:EQ_BYTES-1;n>=EQ_HEADER;--n){r=data+length-n;if(!memcmp(r,"EQ01",4)&&r[4]==1&&(r[5]|r[6]<<8)==EQ_PAYLOAD)return n;}
        return 0;
    }
    if(record[4]!=1||(record[5]|record[6]<<8)!=EQ_PAYLOAD)return EQ_BYTES;
    r=record+EQ_HEADER;
    for(i=0;i<MAXPLAYERS;i++)for(j=0;j<EQUIPMENT_COUNT;j++,r+=EQ_RECORD){
        unsigned energy=r[4]|r[5]<<8;
        if(r[0]!=equipmentDefs[j].id||r[1]>equipmentDefs[j].maxLevel||r[2]>1||r[3]>r[1]||energy>equipmentDefs[j].capacity||
           (!r[1]&&(energy||r[2]||r[3]))||(r[1]&&!r[3])||(r[2]&&!energy))return EQ_BYTES;
    }
    r=record+EQ_HEADER;
    for(i=0;i<MAXPLAYERS;i++)for(j=0;j<EQUIPMENT_COUNT;j++,r+=EQ_RECORD){equipment_state_t *s=&equipment[i][j];s->level=r[1];s->active=r[2];s->mode=r[3];s->energy=(uint16_t)(r[4]|r[5]<<8);}
    return EQ_BYTES;
}
