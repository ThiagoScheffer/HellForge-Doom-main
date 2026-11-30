#ifndef P_FLUID_PLASMA_H
#define P_FLUID_PLASMA_H

#include <stddef.h>

#include "doomdef.h"
#include "d_player.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    FP_ION = 0,
    FP_THERMAL = 1
} fp_profile_t;

typedef enum {
    FP_IDLE = 0,
    FP_CHARGING,
    FP_RELEASE_PENDING,
    FP_RECOVERY
} fp_phase_t;

typedef struct {
    int phase;

    int selectedProfile;
    int activeProfile;

    int age;
    int maximumAge;

    int chargePercent;
    int cellCost;
    int affordableMaximum;

    int recovery;

    unsigned serial;
    unsigned dischargeSerial;
} fp_presentation_t;

typedef struct fp_discharge_s {
    int profile;
    int chargeAge;
    int powerPercent;
    int cellCost;
    unsigned serial;
} fp_discharge_t;

extern int key_plasma_profile;
extern int p_fluid_plasma_assets;
extern int p_fluid_plasma;
extern int p_fluid_plasma_profile;
extern int p_fluid_plasma_hud;
extern int p_fluid_plasma_fx;
extern int p_fluid_plasma_sound;
extern int p_fluid_plasma_pixels;

/* Optional native audio hooks. Release returns nonzero when the normal
   projectile launch sound must be skipped (including intentional mute). */
extern int (*I_FluidPlasmaReleaseSound)(void);
extern void (*I_FluidPlasmaStopSound)(int immediate);

int P_FluidPlasmaEnabled(void);

int P_FluidPlasmaOwnsAlt(
    const player_t *player
);

int P_FluidPlasmaBlocksAttack(
    const player_t *player
);

void P_FluidPlasmaInput(
    int altDown,
    int inputAllowed
);

void P_FluidPlasmaModeInput(
    int pressed,
    int inputAllowed
);

void P_FluidPlasmaClearInput(void);

void P_FluidPlasmaTick(
    player_t *player
);

void P_FluidPlasmaCancel(
    player_t *player
);

void P_FluidPlasmaReset(void);
void P_FluidPlasmaLevelChanged(void);
void P_FluidPlasmaClearStatuses(void);

typedef struct {
    int profile;
    int chargeAge;
    int powerPercent;
} fp_projectile_t;

int P_FluidPlasmaProjectile(const mobj_t *projectile, fp_projectile_t *out);
int P_FluidIonRemaining(const mobj_t *actor);
int P_FluidIonStunned(const mobj_t *actor);
int P_FluidThermalRemaining(const mobj_t *actor);
enum { FP_ION_TICS = 120, FP_THERMAL_TICS = 175 };
extern void (*R_FluidIonArc)(const mobj_t *from, const mobj_t *to);

int P_FluidPlasmaTakeRelease(
    player_t *player,
    fp_discharge_t *out
);

int P_FluidPlasmaPresentation(
    const player_t *player,
    fp_presentation_t *out
);

extern void (*R_FluidPlasmaPresentation)(
    const player_t *player
);

size_t P_FluidPlasmaSave(unsigned char *out);

size_t P_FluidPlasmaLoad(
    const unsigned char *data,
    size_t length
);

#ifdef __cplusplus
}
#endif

#endif
