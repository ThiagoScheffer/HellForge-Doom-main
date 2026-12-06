#ifndef WCF_REGISTRY_H
#define WCF_REGISTRY_H
#include "../linuxdoom-1.10/doomdef.h"
#include "../linuxdoom-1.10/info.h"
#include "weapon_definition.h"
#include "m16/definition.h"
#include "bolt_rifle/definition.h"
#include "ak47/definition.h"
#include "dual_berettas/definition.h"
#include "uac_sniper/definition.h"
#include "arcwire/definition.h"
#include "nullpoint/definition.h"
#include "srsg/definition.h"
/* Retired module ID 3: Cranium Shaker. Never reuse. */
#define WCF_RETIRED_CRANIUM_ID 3
static const wcf_definition_t wcf_definitions[]={WCF_M16_DEFINITION,WCF_BOLT_RIFLE_DEFINITION,WCF_AK47_DEFINITION,WCF_DUAL_BERETTAS_DEFINITION,WCF_UAC_SNIPER_DEFINITION,WCF_ARCWIRE_DEFINITION,WCF_NULLPOINT_DEFINITION,WCF_SRSG_DEFINITION};
#define WCF_COUNT (sizeof(wcf_definitions)/sizeof(wcf_definitions[0]))
static inline const wcf_definition_t *WCF_Find(unsigned id){
    unsigned i;for(i=0;i<WCF_COUNT;++i)if(wcf_definitions[i].id==id)return &wcf_definitions[i];return 0;
}
static inline uint32_t WCF_Bit(unsigned id){return id>0&&id<32?UINT32_C(1)<<id:0;}
/* Keyboard categories already group fist/chainsaw and SG/SSG. */
static inline unsigned WCF_Category(unsigned host){
    return host==wp_chainsaw?wp_fist:host==wp_supershotgun?wp_shotgun:host;
}
typedef struct {uint8_t host,id;} wcf_choice_t;
enum {WCF_MAX_CHOICES=NUMWEAPONS+31};
static inline unsigned WCF_Choices(unsigned category,uint32_t nativeOwned,uint32_t allowed,wcf_choice_t*out){
    unsigned host,id,n=0;
    for(host=0;host<NUMWEAPONS;++host)if(WCF_Category(host)==category&&(nativeOwned&(UINT32_C(1)<<host))){
        out[n].host=(uint8_t)host;out[n++].id=0;
        for(id=1;id<32;++id){const wcf_definition_t*d=WCF_Find(id);if(d&&d->host==host&&(allowed&WCF_Bit(id))){out[n].host=(uint8_t)host;out[n++].id=(uint8_t)id;}}
    }
    return n;
}
#endif
