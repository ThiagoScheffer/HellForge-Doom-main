#include "abyssal_environment.h"
#include "visor_effects.h"
#include <cassert>
#include <cstdio>
#include <limits>
int main(){using doom_cycle::Environment;using doom_abyssal::night;
 for(int s=0;s<86400;++s){bool expected=s<18000||s>=72000;assert(night(true,true,1,false,false,0,Environment::Phobos,s)==expected);assert(night(true,true,2,false,false,0,Environment::City,s)==expected);}
 assert(night(true,true,0,true,false,0,Environment::Phobos,43200));
 assert(!night(true,true,0,false,true,4,Environment::Inferno,0));
 assert(!night(true,true,0,true,true,4,Environment::Inferno,0));
 assert(!night(true,true,1,true,false,0,Environment::Inferno,0));
 assert(night(true,true,1,false,false,4,Environment::Inferno,0));
 assert(!night(true,true,1,true,false,0,Environment::Unknown,0));
 assert(!night(false,true,1,true,false,0,Environment::Phobos,0));
 assert(!night(true,false,1,true,false,0,Environment::Phobos,0));
 assert(!night(true,true,2,true,false,0,Environment::Phobos,0,false));
 assert(!night(true,true,2,true,false,0,Environment::Phobos,std::numeric_limits<double>::quiet_NaN()));
 assert(night(true,true,1,false,false,0,Environment::Phobos,86400));
 using doom_abyssal::RainTimeline;using doom_abyssal::waterRainPercent;
 unsigned checked=0;
 for(unsigned seed=1;seed<=40;++seed){RainTimeline warm;for(int t=0;t<350000;t+=997){auto f=warm.at(seed,t);RainTimeline cold;auto restored=cold.at(seed,t);assert(f.event==restored.event&&f.age==restored.age&&f.wait==restored.wait);++checked;}auto a=warm.at(seed,1234);RainTimeline cold;auto b=cold.at(seed,1234);assert(a.event==b.event&&a.age==b.age);++checked;}
 assert(waterRainPercent(true,true,true,false,.15f)==15);assert(waterRainPercent(true,true,true,true,1)==0);assert(waterRainPercent(false,true,true,false,1)==0);assert(waterRainPercent(true,false,true,false,1)==0);assert(waterRainPercent(true,true,false,false,1)==0);assert(waterRainPercent(true,true,true,false,std::numeric_limits<float>::quiet_NaN())==0);assert(waterRainPercent(true,true,true,false,2)==100);assert(waterRainPercent(true,true,true,false,-1)==0);
 std::printf("PASS: %u deterministic weather reconstruction cases, 8 water-rain policy checks\n",checked);
 std::puts("PASS: 172800 per-second night checks, 11 boundary/fallback assertions; visor header compiles");}
