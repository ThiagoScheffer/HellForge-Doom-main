/* DROPITEMS: independent reward policy, native pickups, versioned metadata. */
#ifndef P_DROPITEMS_H
#define P_DROPITEMS_H
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
struct mobj_s;
void P_DropItemsConfigure(int enabled,int common,int rare,int unique,int legendary,
    int bullets,int shells,int rockets,int cells,int berserk,int mega,int infighting);
void P_DropItemsReset(void);
void P_DropItemsScanner(int enabled);
int P_DropItemsScannerEnabled(void);
/* Returns handled even when an eligible variant rolls no reward. */
int P_DropItemsDeath(struct mobj_s *source,struct mobj_s *target);
void P_DropItemsTick(void);
void P_DropItemsForget(struct mobj_s *actor);
int P_DropItemsOrigin(const struct mobj_s *item);
int P_DropItemsHellfire(const struct mobj_s *item);
const char *P_DropItemsName(int type);
typedef void (*dropitems_visit_t)(const struct mobj_s *item,int rarity,int age,void *data);
void P_DropItemsVisit(dropitems_visit_t visit,void *data);
size_t P_DropItemsSave(unsigned char *out);
size_t P_DropItemsLoad(const unsigned char *data,size_t length);
#ifdef __cplusplus
}
#endif
#endif
