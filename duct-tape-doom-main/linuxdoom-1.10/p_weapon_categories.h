#ifndef P_WEAPON_CATEGORIES_H
#define P_WEAPON_CATEGORIES_H
#include <stddef.h>
#include <stdint.h>
#include "doomdef.h"
#include "d_player.h"
#include "../weapons/weapon_definition.h"
#ifdef __cplusplus
extern "C" {
#endif
const wcf_definition_t *P_WcfDefinition(unsigned id);
int P_WcfAssetPath(unsigned id,char *out,size_t capacity);
void P_WcfConfigure(int enabled,uint32_t available);
int P_WcfGrantPickup(player_t *p,int host,const mobj_t *pickup);
unsigned P_WcfActive(const player_t *p);
const char *P_WcfSprite(const player_t *p);
int P_WcfSelectionTick(player_t *p);
void P_WcfCommit(player_t *p);
void P_WcfReset(void);
void P_WcfReborn(int playernum);
void P_WcfLevelChanged(void);
size_t P_WcfSave(unsigned char *out);
size_t P_WcfLoad(const unsigned char *data,size_t length);
extern int (*R_WcfWeaponSound)(const char *logical);
int P_WcfPlaySound(const player_t *p);
#ifdef __cplusplus
}
#endif
#endif
