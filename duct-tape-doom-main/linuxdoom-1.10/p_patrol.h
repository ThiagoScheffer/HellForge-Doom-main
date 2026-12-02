/* Optional pre-combat patrols; no fields added to mobj_t or savegames. */
#ifndef HELLFORGE_P_PATROL_H
#define HELLFORGE_P_PATROL_H
#include "p_mobj.h"
#include "r_defs.h"
#ifdef __cplusplus
extern "C" {
#endif
extern int p_monsterpatrols;
void P_PatrolReset(void);
void P_PatrolCountOriginal(int type);
void P_PatrolMapReady(void);
void P_PatrolIdle(mobj_t *actor);
void P_PatrolTick(mobj_t *actor);
void P_PatrolRetire(mobj_t *actor);
void P_PatrolForget(mobj_t *actor);
void P_PatrolNormalizeSave(const mobj_t *actor, mobj_t *copy);
int P_PatrolWalking(const mobj_t *actor);
actionf_p1 P_PatrolAction(mobj_t *actor, actionf_p1 action);
void A_Patrol(mobj_t *actor);
int P_PatrolWalkStep(mobj_t *actor);
int P_PatrolSectorSafe(const sector_t *sector);
int P_PatrolLineSafe(const line_t *line);
int P_PatrolProbeActorBlocked(void);
boolean P_PatrolProbePosition(mobj_t *actor, fixed_t x, fixed_t y);
boolean P_TryPatrolMove(mobj_t *actor, fixed_t x, fixed_t y);
#ifdef __cplusplus
}
#endif
#endif
