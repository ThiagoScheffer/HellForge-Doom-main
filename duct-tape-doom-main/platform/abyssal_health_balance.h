#ifndef DOOM_ABYSSAL_HEALTH_BALANCE_H
#define DOOM_ABYSSAL_HEALTH_BALANCE_H
#include <algorithm>
#include <cstring>
namespace doom3d {
/* Configuration-file migration only. Native savegames restore their own
 * per-map configuration and current actor HP without using this helper. */
struct AbyssalHealthMigration {
    bool v2=false, seen[3]={};
    bool observe(const char *key,double value){
        if(!std::strcmp(key,"abyssal_health_balance_version")){v2=value>=2;return true;}
        if(!std::strcmp(key,"abyssal_ghoul_health"))seen[0]=true;
        if(!std::strcmp(key,"abyssal_hellrevenant_health"))seen[1]=true;
        if(!std::strcmp(key,"abyssal_marine_health"))seen[2]=true;
        return false;
    }
    void finish(float &ghoul,float &revenant,float &marine){
        if(!v2){
            if(seen[0])ghoul=std::clamp(ghoul*2.f,1.f,6.f);
            if(seen[1])revenant=std::clamp(revenant*2.f,1.f,6.f);
            if(seen[2])marine=std::clamp(marine*2.f,60.f,400.f);
        }
        *this=AbyssalHealthMigration{};
    }
};
}
#endif
