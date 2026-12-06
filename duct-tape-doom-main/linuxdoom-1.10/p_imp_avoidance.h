#ifndef HELLFORGE_P_IMP_AVOIDANCE_H
#define HELLFORGE_P_IMP_AVOIDANCE_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
struct mobj_s;
/* Legacy setting/API names retained for existing configurations. */
void P_SetImpFireballAvoidance(int enabled);
int P_ImpFireballAvoidanceEnabled(void);
void P_MonsterFireReset(void);
void P_MonsterFireForget(struct mobj_s *actor);
int P_MonsterFireDischargeAllowed(struct mobj_s *actor);
/* zoffset: temporary source-Z adjustment, postYaw: native post-spawn spread,
 * directed: use yaw/slope, speedOverride: special launch speed or zero. */
int P_MonsterFireLaunchAllowed(struct mobj_s *actor,int type,int zoffset,
    uint32_t postYaw,int directed,uint32_t yaw,int32_t slope,int32_t speedOverride);
#ifdef __cplusplus
}
#endif
#endif
