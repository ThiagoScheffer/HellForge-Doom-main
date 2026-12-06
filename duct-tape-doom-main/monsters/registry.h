#ifndef HF_MONSTER_REGISTRY_H
#define HF_MONSTER_REGISTRY_H
#include "monster_definition.h"
static const hf_monster_package_t hfMonsterPackages[]={
 {ABYSSAL_ABADDON,"monsters/abaddon/assets.pk3","abaddon",8,12,HF_SPAWN_REPLACEMENT,1},
 {ABYSSAL_AZAZEL,"monsters/azazel/assets.pk3","azazel",2,12,HF_SPAWN_PORTAL,1},
 {ABYSSAL_BLOOD_GHOST,"monsters/blood_ghost/assets.pk3","blood_ghost",10,8,HF_SPAWN_MARINE_CORPSE,1},
 {ABYSSAL_BLOT,"monsters/blot/assets.pk3","blot",6,10,HF_SPAWN_DARK_WALL,1},
 {ABYSSAL_CARRIONNETTE,"monsters/carrionnette/assets.pk3","carrionnette",8,18,HF_SPAWN_REVENANT_DEATH,1},
 {ABYSSAL_FLESHWIZARD,"monsters/fleshwizard/assets.pk3","fleshwizard",5,8,HF_SPAWN_NIGHT_WATER,1},
 {ABYSSAL_IMPTRITE,"monsters/imptrite/assets.pk3","imptrite",12,14,HF_SPAWN_IMP_GIB,1},
 {ABYSSAL_SLIMEWORM,"monsters/slimeworm/assets.pk3","slimeworm",8,10,HF_SPAWN_SLIME,1},
 {ABYSSAL_SMALLRAT,"monsters/smallrat/assets.pk3","smallrat",15,6,HF_SPAWN_DARK_CORPSE,1},
 };
static inline const hf_monster_package_t *HF_MonsterPackage(int id){
 unsigned i;for(i=0;i<sizeof hfMonsterPackages/sizeof hfMonsterPackages[0];++i)
 if(hfMonsterPackages[i].id==id)return &hfMonsterPackages[i];return 0;
}
static inline unsigned HF_MonsterImplementedMask(void){
 unsigned mask=0,i;for(i=0;i<sizeof hfMonsterPackages/sizeof hfMonsterPackages[0];++i)
 if(hfMonsterPackages[i].implemented)mask|=1u<<hfMonsterPackages[i].id;return mask;
}
#endif
