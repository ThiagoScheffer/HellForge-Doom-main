#include "celestial_lighting.h"
#include <cassert>
#include <cmath>
using namespace doom3d;
int main(){
 using S=CelestialSource;
 static_assert(resolvedSkyMode(1,false,2,1)==3);
 static_assert(resolvedSkyMode(1,false,3,1)==4);
 static_assert(resolvedSkyMode(1,true,1,21)==4);
 static_assert(resolvedSkyMode(1,true,1,20)==5);
 static_assert(selectCelestial(false,false,4,true,false)==S::Sun);
 static_assert(selectCelestial(true,false,3,false,false)==S::Moon);
 static_assert(selectCelestial(false,true,3,true,false)==S::Sun);
 static_assert(selectCelestial(true,true,4,true,false)==S::Eclipse);
 static_assert(selectCelestial(true,true,4,false,true)==S::BloodEclipse);
 static_assert(selectCelestial(false,true,4,false,false)==S::Sun);
 static_assert(celestialProfile(S::Sun).ambient==1.f);
 static_assert(celestialProfile(S::Moon).energy<celestialProfile(S::Eclipse).energy);
 static_assert(celestialProfile(S::Moon).ambient<celestialProfile(S::Sun).ambient);
 static_assert(celestialProfile(S::BloodEclipse).tint[0]>celestialProfile(S::BloodEclipse).tint[2]);
 for(auto s:{S::Eclipse,S::BloodEclipse}){
  auto a=eclipseAngles(s); double y=a[0]*3.141592653589793/180, e=a[1]*3.141592653589793/180;
  std::array<double,3> d={std::cos(y)*std::cos(e),std::sin(y)*std::cos(e),std::sin(e)};
  std::array<double,3> expected=s==S::Eclipse?std::array<double,3>{.874620,0,.484810}:std::array<double,3>{.566719,-.725368,.390731};
  for(int i=0;i<3;i++)assert(std::abs(d[i]-expected[i])<2e-6);
 }
}
