#include "../platform/fluid_weapons.h"
extern "C" {
#include "p_ammunition.h"
}
#include <cassert>
#include <cmath>
#include <cstdio>
#include <algorithm>
using namespace doomfluid;
static void run(Weapons &w,int from,int to,unsigned serial){
 bool orange=false;int opens=0,loads=0,closes=0;
 for(int i=0;i<FA_SSG_SWITCH_DURATION;++i){
  AmmoPresentation p{i<FA_SSG_SWITCH_COMMIT?from:to,to,i,FA_SSG_SWITCH_DURATION,serial,true,true};
  w.ammunition(p);w.tick(8);auto layers=w.layers(.5f);assert(!layers.empty());
  for(auto &l:layers){assert(l.sprite!="SH12W0");assert(std::isfinite(l.transform.x)&&std::isfinite(l.transform.y)&&std::isfinite(l.transform.rotation)&&std::isfinite(l.transform.scaleX)&&std::isfinite(l.transform.scaleY));orange|=l.hellfireArtwork;}
  for(auto &s:w.takeSounds()){opens+=s=="SSGOpen";loads+=s=="SSGLoad";closes+=s=="SSGClose";}
  w.ammunition(p);assert(w.takeSounds().empty());
 }
 assert(opens==1&&loads==1&&closes==1);assert(orange==(from==FA_HELLFIRE));
 w.ammunition({to,to,0,0,serial,true,false});w.tick(8);assert(!w.layers(.5f).empty());
}
int main(){
 assert(hellfireAssetsPresent([](const char *name){return std::string(name)!="SH12W0";}));
 assert(!hellfireAssetsPresent([](const char *name){return std::string(name)!="SH12I0";}));
 Weapons w;w.reset(8);run(w,FA_BUCKSHOT,FA_HELLFIRE,1);run(w,FA_HELLFIRE,FA_BUCKSHOT,2);
 // Both ordinary fire/reload branches and manual switching must never request W0.
 for(int shot=0;shot<8;++shot){w.shot(8,.5f,FA_HELLFIRE);for(int i=0;i<85;++i){w.tick(8);for(const auto &l:w.layers(.5f)){
   assert(l.sprite!="SH12W0");if(l.sprite.rfind("SH12",0)==0){bool required=false;for(auto name:hellfireRequiredAssets)required|=l.sprite==name;assert(required);}
 }}}
 puts("PASS: missing W0 accepted, missing real frame rejected, both SSG switching directions and normal reloads, casing artwork and timed sounds");
}
