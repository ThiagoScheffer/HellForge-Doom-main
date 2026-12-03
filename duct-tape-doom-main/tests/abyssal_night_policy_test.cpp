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
 std::puts("PASS: 172800 per-second night checks, 11 boundary/fallback assertions; visor header compiles");}
