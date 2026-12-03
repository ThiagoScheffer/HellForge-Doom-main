#ifndef P_ABYSSAL_H
#define P_ABYSSAL_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
struct mobj_s;
/* Stable serialized IDs: never renumber. Rarity is encounter policy, not a stat multiplier. */
enum { ABYSSAL_NONE=0, ABYSSAL_DARK_LOST_SOUL=1 };
enum { ABYSSAL_COMMON=0, ABYSSAL_RARE, ABYSSAL_UNIQUE, ABYSSAL_LEGENDARY };
enum { ABYSSAL_PREDATION=1, ABYSSAL_CONTACT_FIRE=2, ABYSSAL_EXPLOSIVE_IMMUNITY=4 };
typedef struct { int id, rarity, baseType, health, chance, activeLimit, mapLimit, abilities; const char *name; } abyssal_definition_t;
const abyssal_definition_t *P_AbyssalDefinition(int id);
void P_AbyssalConfigure(int enabled,int chance,int activeLimit,int abilities);
void P_AbyssalReset(void);
int P_AbyssalId(const struct mobj_s *actor);
int P_AbyssalAbilities(const struct mobj_s *actor);
int P_AbyssalBurning(const struct mobj_s *actor);
int P_AbyssalEmerging(const struct mobj_s *actor);
int P_AbyssalImmune(const struct mobj_s *actor,int explosive);
int P_AbyssalHolding(const struct mobj_s *actor);
void P_AbyssalDied(struct mobj_s *actor);
void P_AbyssalForget(struct mobj_s *actor);
/* Called only by the native skull collision branch; no nested spatial queries. */
int P_AbyssalContact(struct mobj_s *actor,struct mobj_s *victim);
void P_AbyssalIgnite(struct mobj_s *actor,struct mobj_s *victim);
void P_AbyssalTick(void);
void P_DamageMobjAbyssal(struct mobj_s *victim,struct mobj_s *source,int damage);
int P_AbyssalDeflect(struct mobj_s *actor,int explosive);
enum { AB_VIS_SOUL=1, AB_VIS_EMERGENCE=2, AB_VIS_BURN=3, AB_VIS_DEFLECT=4 };
typedef void (*abyssal_visual_visit_t)(const struct mobj_s *,int kind,int ticks,void *);
int P_AbyssalHasVisuals(void);
void P_AbyssalVisitVisuals(abyssal_visual_visit_t visit,void *data);
size_t P_AbyssalSave(unsigned char *out);
size_t P_AbyssalLoad(const unsigned char *data,size_t length);
#ifdef __cplusplus
}
#endif
#endif
