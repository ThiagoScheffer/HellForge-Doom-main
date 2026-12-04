#include <cassert>
#include <fstream>
#include <iterator>
#include <iostream>
#include "../../platform/mod_sounddefs.h"
int main(int argc,char**argv){assert(argc==2);std::ifstream f(argv[1],std::ios::binary);assert(f);std::string text((std::istreambuf_iterator<char>(f)),{});doommod::SoundDefinitions defs;defs.parse(text);auto r=defs.resolve("wcf/m16/fire");assert(r.resource=="sounds/m16fire.ogg");std::cout<<"PASS production SNDINFO parser resolves namespaced M16 sound\n";}
