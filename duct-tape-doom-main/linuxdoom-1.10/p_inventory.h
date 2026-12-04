/* HELLFORGE modular equipment: fixed stable IDs, independent native save data. */
#ifndef P_INVENTORY_H
#define P_INVENTORY_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#include "doomdef.h"
#include "d_player.h"
/* IDs are serialized, never reorder/reuse. New equipment registers a policy. */
enum { EQUIPMENT_NIGHT_AMPLIFIER=1, EQUIPMENT_COUNT=1 };
enum { EQUIPMENT_TOGGLE=1, EQUIPMENT_MODE=2 };
typedef struct { uint16_t energy; uint8_t level, active, mode; } equipment_state_t;
typedef struct { uint8_t id,maxLevel; uint16_t recharge,capacity; } equipment_definition_t;
typedef struct { int type,health,maxHealth,abyssalId,abyssalAbilities,rewardOrigin,rewardHellfire,hellfireBurn,hellfireBlind; } equipment_target_t;
int P_InventoryScan(const player_t *player,float yaw,float pitch,equipment_target_t *out);
void P_InventoryFocus(int focused);
void P_InventoryConfigure(int enabled,int adaptive,int spectral);
int P_InventoryEnabled(void);
int P_InventoryGive(player_t *player,int id);
enum { EQUIPMENT_BACKPACK_NONE=0, EQUIPMENT_BACKPACK_ACQUIRED=1, EQUIPMENT_BACKPACK_RECHARGED=2 };
int P_InventoryBackpack(player_t *player,const mobj_t *pickup);
equipment_state_t P_InventoryState(const player_t *player,int id);
int P_InventoryMode(const player_t *player); /* active selected mode, independent of spectral display */
int P_InventoryVision(const player_t *player); /* 0 off, 1 amplified, 2 spectral */
int P_InventoryClassic(const player_t *player);
void P_InventoryInput(int action);
void P_InventoryClearInput(void);
void P_InventoryTick(player_t *player);
void P_InventoryReset(void);
void P_InventoryReborn(int playernum);
size_t P_InventorySave(unsigned char *out);
size_t P_InventoryLoad(const unsigned char *data,size_t length);
#ifdef __cplusplus
}
#endif
#endif
