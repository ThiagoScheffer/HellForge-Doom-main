#ifndef HF_MONSTER_REGISTRY_H
#define HF_MONSTER_REGISTRY_H
#include "monster_definition.h"
static const hf_monster_package_t hfMonsterPackages[]={
 {ABYSSAL_ABADDON,"monsters/abaddon/assets.pk3","abaddon",8},
 {ABYSSAL_AZAZEL,"monsters/azazel/assets.pk3","azazel",2}
};
static inline const hf_monster_package_t *HF_MonsterPackage(int id){
 unsigned i;for(i=0;i<sizeof hfMonsterPackages/sizeof hfMonsterPackages[0];++i)
 if(hfMonsterPackages[i].id==id)return &hfMonsterPackages[i];return 0;
}
#endif
