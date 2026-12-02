// Isolated registry test: stubs are limited to unrelated engine/SDL services.
#include "platform/settings_layout.h"
#include "platform/game_profile.h"
#include "platform/performance_trace.h"
#include <SDL3/SDL.h>
#include <cassert>
#include <string>
extern "C" {
int arcade_active=0,netgame=0,demoplayback=0,demorecording=0;
int M_CheckParm(char*) {return 0;}
int Game_HasEffect(game_effect) {return 1;}
int P_HealthRecoveryAllowed(void) {return 1;}
int P_WeakpointReadBalance(const char*,double){return 0;}
void P_WeakpointVisitBalance(void(*)(const char*,int,void*),void*){}
void P_WeakpointWriteBalance(FILE*){}
void ED_ValidateConfig(encounter_config_t*){}
}
int gpuMaxSamples(){return 4;}
const char *SDL_GetScancodeName(SDL_Scancode){return "stub";}
namespace doom3d { bool voxelDetected(){return false;} void openPerformanceFolder(){} void exportPerformanceReport(){} }
int main(){
    doom3d::Settings s;
    assert(doom3d::serializeOptions(s).find("adaptive_emissive 0\n")!=std::string::npos);
    doom3d::readOption(s,"adaptive_emissive",1);assert(s.adaptiveEmissive==1);
    auto saved=doom3d::serializeOptions(s);assert(saved.find("adaptive_emissive 1\n")!=std::string::npos);
    int count=0;for(auto &tab:doom3d::optionTabs(s))for(auto &section:tab.sections)for(auto &option:section.options)if(option.key&&std::string(option.key)=="adaptive_emissive") {
        ++count;assert(option.flag==&s.adaptiveEmissive);s.accelerated=1;s.emissive=1;assert(option.isEnabled(s));s.emissive=0;assert(!option.isEnabled(s));s.emissive=1;
    }
    // Canonical registry can include pages as well; verify serialization is unique.
    assert(saved.find("adaptive_emissive 1\n",saved.find("adaptive_emissive 1\n")+1)==std::string::npos);
    assert(count==1);
    doom3d::readOption(s,"adaptive_emissive",0);assert(s.adaptiveEmissive==0);
    puts("PASS: actual option registry default, save/load, uniqueness, and dependency predicate (isolated engine stubs)");
}
