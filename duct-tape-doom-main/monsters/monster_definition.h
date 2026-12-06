#ifndef HF_MONSTER_DEFINITION_H
#define HF_MONSTER_DEFINITION_H
#include "../linuxdoom-1.10/p_abyssal.h"
/* Stable compiled catalogue; asset presence alone never admits an unfinished controller. */
typedef enum { HF_SPAWN_REPLACEMENT, HF_SPAWN_PORTAL, HF_SPAWN_MARINE_CORPSE,
 HF_SPAWN_DARK_WALL, HF_SPAWN_REVENANT_DEATH, HF_SPAWN_NIGHT_WATER,
 HF_SPAWN_IMP_GIB, HF_SPAWN_SLIME, HF_SPAWN_DARK_CORPSE } hf_spawn_policy_t;
typedef struct { int id; const char *archive; const char *slug; unsigned chance,speed; hf_spawn_policy_t spawn; int implemented; } hf_monster_package_t;
#endif
