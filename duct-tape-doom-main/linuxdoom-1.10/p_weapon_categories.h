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
void P_WcfPickupChance(int percent);
unsigned P_WcfPickupVariant(const mobj_t *pickup);
int P_WcfAcquire(player_t *p,int host,unsigned id,int hadHost);
unsigned P_WcfHostVariant(const player_t *p,unsigned host);
int P_WcfModuleAvailable(unsigned id);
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
int P_WcfAttackState(const player_t *p,int nativeState);
int P_WcfNextState(const player_t *p,int current,int next);
int P_WcfStateTics(const player_t *p,int state,int nativeTics);
int P_WcfGameDamage(const player_t *p);
void P_WcfBackpack(player_t *p,const mobj_t *pickup);
void P_WcfBackpackChance(int percent);
void P_WcfShot(player_t *p);
int P_WcfSemiAuto(const player_t *p);
void P_WcfAltInput(int down,int allowed);
void P_WcfScopeTick(player_t *p);
int P_WcfScoped(const player_t *p);
void P_WcfTickSound(const player_t *p);
#ifdef __cplusplus
}
#endif
#endif
