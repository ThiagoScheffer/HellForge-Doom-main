#include "dystopian_ambient.h"
#include "scene3d/inferno_art.generated.h"
using E=doom_cycle::Environment;
static_assert(dystopian::resolve(true,1,E::Inferno)==7);
static_assert(dystopian::resolve(true,1,E::BloodHell)==7);
static_assert(dystopian::resolve(true,1,E::Unknown)==0);
static_assert(dystopian::resolve(true,1,E::E4)==0);
static_assert(dystopian::resolve(true,1,E::Phobos)==2);
static_assert(dystopian::resolve(true,1,E::Deimos)==3);
static_assert(dystopian::resolve(true,1,E::Starport)==5);
static_assert(dystopian::resolve(true,1,E::City)==4);
static_assert(dystopian::resolve(false,7,E::Inferno)==0);
static_assert(dystopian::resolve(true,0,E::Inferno)==0);
static_assert(dystopian::resolve(true,7,E::Unknown)==7);
static_assert(dystopian::resolve(true,8,E::Inferno)==0);
static_assert(inferno_art::width%16==0&&inferno_art::height%16==0);
static_assert(inferno_art::colorBytes==inferno_art::emissionBytes*4);
int main(){}
