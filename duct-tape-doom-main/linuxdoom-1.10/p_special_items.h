#ifndef P_SPECIAL_ITEMS_H
#define P_SPECIAL_ITEMS_H
#include <stddef.h>
#include "d_player.h"
#ifdef __cplusplus
extern "C" {
#endif
enum { SPECIAL_PROTON=1, SPECIAL_ITEM_COUNT=1, SPECIAL_DEPLOY=4, SPECIAL_SWITCH=8 };
enum { PT_PICKUP=1, PT_ARMING, PT_ARMED, PT_CAPTURE, PT_SPENT };
enum { PT_TARGETS=10 };
enum { PT_SOUND_READY, PT_SOUND_WAITING, PT_SOUND_ACTIVATED, PT_SOUND_FINISHED, PT_SOUND_ARMING };
extern int (*P_ProtonSound)(int cue, const mobj_t *origin);
int P_SpecialEnabled(void);
int P_SpecialCount(const player_t *p,int item);
int P_SpecialSelected(const player_t *p);
void P_SpecialInput(int action);
void P_SpecialClearInput(void);
void P_SpecialPlayerTick(player_t *p);
void P_SpecialTick(void);
void P_SpecialNewGame(void);
void P_SpecialLevelReset(void);
void P_SpecialExit(void);
void P_SpecialMapPickup(mobj_t *a);
void P_SpecialBackpack(player_t *p,const mobj_t *a);
int P_SpecialTouch(player_t *p,mobj_t *a);
int P_SpecialRecover(player_t *p);
int P_ProtonState(const mobj_t *a);
int P_ProtonHeld(const mobj_t *a);
int P_ProtonTogether(const mobj_t *a,const mobj_t *b);
void P_ProtonVisit(void (*visit)(const mobj_t *,int,void *),void *data);
void P_SpecialDeathSnapshot(void);
void P_SpecialDeathRestore(int success);
float P_ProtonProgress(const mobj_t *a);
const mobj_t *P_ProtonTarget(const mobj_t *a,int index);
void P_SpecialForget(mobj_t *a);
void P_ProtonKill(mobj_t *a,mobj_t *source);
size_t P_SpecialSave(unsigned char *out);
size_t P_SpecialLoad(const unsigned char *data,size_t len);
#ifdef __cplusplus
}
#endif
#endif
