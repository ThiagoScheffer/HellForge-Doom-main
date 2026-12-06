#ifndef P_AMMUNITION_H
#define P_AMMUNITION_H

#include <stddef.h>
#include "doomdef.h"
#include "d_player.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum { FA_BUCKSHOT, FA_SLUG, FA_HELLFIRE, FA_BIRDSHOT, FA_BOLO } fa_ammo_t;

enum {
    FA_PUMP_START = 9,
    FA_SWITCH_COMMIT = 23 - FA_PUMP_START,
    FA_SWITCH_DURATION = 38 - FA_PUMP_START,
    FA_SSG_SWITCH_COMMIT = 26, FA_SSG_SWITCH_DURATION = 60,
    BOLO_SWITCH_COMMIT = 15, BOLO_SWITCH_DURATION = 30,
    FA_HELLFIRE_PELLETS = 5, FA_HELLFIRE_RANGE = 384,
    FA_HELLFIRE_DAMAGE = 320, FA_HELLFIRE_MAX_BURN_DAMAGE = 40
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

extern int p_hellfire_enabled, p_hellfire_capacity, p_hellfire_chance, p_hellfire_drop;
extern int p_hellfire_burn, p_hellfire_blind, p_hellfire_blind_tics, p_hellfire_visuals, p_hellfire_char;
extern int p_bolo_enabled,p_bolo_capacity,p_bolo_chance,p_bolo_artwork,p_bolo_bleeding;
int P_BoloEnabled(void);
int P_BoloReserve(const player_t *player);
int P_BoloGive(player_t *player,int amount);
int P_BoloBoxBonus(const mobj_t *item);
int P_BoloConsume(player_t *player);
void P_BoloNotifyPickup(player_t *player,int granted);
const char *P_FluidAmmoName(int mode);
int P_HellfireEnabled(void);
int P_HellfireReserve(const player_t *player);
int P_HellfireGive(player_t *player,int amount);
int P_HellfireBoxBonus(const mobj_t *item);
int P_FluidAmmoSuperAvailable(const player_t *player);
int P_FluidAmmoOwnsAlt(const player_t *player);
int P_HellfireConsume(player_t *player);
void P_HellfireNotifyPickup(player_t *player,int granted);
void P_HellfireBegin(mobj_t *source);
fixed_t P_HellfireShotSlope(void);
fixed_t P_HellfireShotZ(const mobj_t *source);
/* Cosmetic snapshot valid only during the synchronous Hellfire muzzle callback. */
typedef struct { fixed_t x1,y1,z1,x2,y2,z2; int contact; } hf_visual_trace_t;
void P_HellfireRecordTrace(const mobj_t *source, fixed_t x1,fixed_t y1,fixed_t z1,
                          fixed_t x2,fixed_t y2,fixed_t z2,int contact);
int P_HellfireVisualTraces(const mobj_t *source,hf_visual_trace_t *out,int capacity);
void P_HellfireEnd(void);
int P_HellfireTraceActive(const mobj_t *source);
/* Render-only notifications; body coordinates are normalized against the
   pre-damage actor bounds, including lethal hits. No callback owns the actor. */
struct line_s;
extern int (*R_HellfireWallImpact)(struct line_s *,int,fixed_t,fixed_t,fixed_t);
extern void (*R_HellfireBodyImpact)(const mobj_t *,float,float,float);
int P_HellfireTraceHit(mobj_t *source,mobj_t *target,int damage);
void P_HellfireTick(void);
void P_DamageMobjHellfire(mobj_t *target,mobj_t *source,int damage,int periodic);
typedef void (*hf_visit_t)(const mobj_t*,int,void*);
void P_HellfireVisit(hf_visit_t visit,void *data);
void P_HellfireClear(void);
void P_HellfireForget(mobj_t *actor);
int P_HellfireBlind(const mobj_t *actor);
int P_HellfireRemaining(const mobj_t *actor);
int P_HellfireBurning(const mobj_t *actor);
int P_HellfireCharred(const mobj_t *actor);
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
