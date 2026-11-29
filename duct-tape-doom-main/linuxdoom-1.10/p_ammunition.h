#ifndef P_AMMUNITION_H
#define P_AMMUNITION_H

#include <stddef.h>
#include "doomdef.h"
#include "d_player.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum { FA_BUCKSHOT, FA_SLUG } fa_ammo_t;

enum {
    FA_PUMP_START = 9,
    FA_SWITCH_COMMIT = 23 - FA_PUMP_START,
    FA_SWITCH_DURATION = 38 - FA_PUMP_START
};

typedef struct {
    int selected, pending, switching, age, duration;
    unsigned serial;
} fa_transition_t;

typedef struct {
    int selected, reserve, maximum, alternateReserve, switching;
} fa_hud_t;

extern int p_fluid_ammunition, p_fluid_ammo_hud, p_fluid_ammo_notices;
extern int p_fluid_ammo_artwork, p_fluid_ammo_sound, p_fluid_slug_chance;
extern int p_fluid_ammo_assets;

int P_FluidAmmoEnabled(void);
void P_FluidAmmoReset(void);
void P_FluidAmmoReborn(int playernum);
void P_FluidAmmoLevelChanged(void);
int P_FluidAmmoSelected(const player_t *player);
int P_FluidAmmoReserve(const player_t *player);
int P_FluidAmmoMaximum(const player_t *player);
int P_FluidAmmoGive(player_t *player, int amount);
int P_FluidAmmoConsume(player_t *player);
int P_FluidAmmoShotgunAvailable(const player_t *player);
int P_FluidAmmoSelectedAvailable(const player_t *player);
int P_FluidAmmoUsingSlug(const player_t *player);
int P_FluidAmmoSwitching(const player_t *player);
int P_FluidAmmoBlocksAttack(const player_t *player);
int P_FluidAmmoInputAllowed(void);
void P_FluidAmmoInput(int altDown, int inputAllowed);
void P_FluidAmmoClearRequest(void);
void P_FluidAmmoTick(player_t *player);
void P_FluidAmmoCancel(player_t *player);
int P_FluidAmmoGetTransition(const player_t *player, fa_transition_t *out);
extern void (*R_FluidAmmoPresentation)(const player_t *player);
int P_FluidAmmoGetHud(const player_t *player, fa_hud_t *out);
int P_FluidAmmoBoxBonus(const mobj_t *item);
void P_FluidAmmoNotifyPickup(player_t *player, int granted);
void P_FluidAmmoNotifyEmpty(player_t *player);
size_t P_FluidAmmoSave(unsigned char *out);
size_t P_FluidAmmoLoad(const unsigned char *data, size_t length);

#ifdef __cplusplus
}
#endif

#endif
