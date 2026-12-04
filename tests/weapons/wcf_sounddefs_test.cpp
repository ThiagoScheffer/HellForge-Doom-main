#include <cassert>
#include <fstream>
#include <iterator>
#include <iostream>
#include "../../platform/mod_sounddefs.h"
int main(int argc,char**argv){assert(argc==2||argc==4);std::ifstream f(argv[1],std::ios::binary);assert(f);std::string text((std::istreambuf_iterator<char>(f)),{});doommod::SoundDefinitions defs;defs.parse(text);auto r=defs.resolve(argc==4?argv[2]:"wcf/m16/fire");assert(r.resource==(argc==4?argv[3]:"sounds/m16fire.ogg"));std::cout<<"PASS production SNDINFO parser resolves "<<(argc==4?argv[2]:"wcf/m16/fire")<<"\n";}
