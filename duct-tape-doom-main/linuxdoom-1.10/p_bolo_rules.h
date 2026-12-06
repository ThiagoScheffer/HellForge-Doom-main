#ifndef P_BOLO_RULES_H
#define P_BOLO_RULES_H
#include "info.h"
/* Fictional game balance only. Never downgrade an active status. */
static inline int P_BoloInitialTier(int type) {
    switch(type) {
    case MT_POSSESSED: case MT_SHOTGUY: case MT_CHAINGUY: case MT_WOLFSS:
    case MT_TROOP: case MT_SERGEANT: return 3;
    case MT_HEAD: case MT_PAIN: case MT_KNIGHT: case MT_BRUISER:
    case MT_FATSO: case MT_VILE: return 2;
    default: return 0;
    }
}
static inline int P_BoloNextTier(int type,int oldTier) {
    int tier=P_BoloInitialTier(type);
    if(!tier)return 0;
    return oldTier>=2?3:tier;
}
/* Two fictional game hit traces share one ammunition debit and discharge ID. */
enum { BOLO_BASE_DAMAGE=45, BOLO_TRACE_COUNT=2,
       BOLO_TRACE_DAMAGE_0=BOLO_BASE_DAMAGE/2,
       BOLO_TRACE_DAMAGE_1=BOLO_BASE_DAMAGE-BOLO_TRACE_DAMAGE_0,
       BOLO_GAME_PAIR_OFFSET=1u<<23 };
#endif
