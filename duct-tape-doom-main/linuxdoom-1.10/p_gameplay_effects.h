#ifndef DOOM_GAMEPLAY_EFFECTS_H
#define DOOM_GAMEPLAY_EFFECTS_H

#include "d_player.h"

/* Species policy is independent of MF_SHADOW (also used by players).
 * Lost Souls, Spectres and Revenants have no biological blood. Do not modify
 * mobjinfo flags: old saves and DeHackEd definitions keep their normal
 * collision, damage, and state semantics. */
static inline int P_BloodlessSpecies(int type) {
    return type == MT_SKULL || type == MT_SHADOWS || type == MT_UNDEAD;
}
static inline int P_BiologicalEffectsAllowed(const mobj_t *actor) {
    return actor && !P_BloodlessSpecies(actor->type) && !(actor->flags & MF_NOBLOOD);
}
/* Used only for ordinary acquisition, never for active chase or damage retaliation. */
static inline int P_InvisibilityBlocksAcquisition(const mobj_t *target, int enabled) {
    return enabled && target && target->player && target->player->powers[pw_invisibility] > 0;
}
/* Core simulation changes must not alter legacy demo or network RNG/state. */
static inline int P_GameplayEffectsCompatible(int network, int lan, int deathmatch,
                                              int playback, int recording) {
    return !network && !lan && !deathmatch && !playback && !recording;
}
#endif
