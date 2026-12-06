#include <cassert>
#include <cstdio>
#include "../platform/abyssal_module_emission.h"
using namespace hf_module_glow;
int main(){
    assert(weight(ABYSSAL_BLOT,22,0,.5f,.4f,220,15,12)==255);
    assert(!weight(ABYSSAL_BLOT,22,0,.1f,.4f,220,15,12));
    assert(!weight(ABYSSAL_BLOT,22,0,.5f,.4f,20,20,20));
    assert(weight(ABYSSAL_ABADDON,0,0,.5f,.4f,200,160,20)==255);
    assert(!weight(ABYSSAL_ABADDON,0,4,.5f,.4f,200,160,20));
    assert(weight(ABYSSAL_ABADDON,2,0,.5f,.65f,180,30,15)>0);
    assert(weight(ABYSSAL_ABADDON,32,0,.5f,.5f,180,30,15)>0);
    assert(weight(ABYSSAL_AZAZEL,0,0,.1f,.2f,160,160,160)>0);
    assert(!weight(ABYSSAL_AZAZEL,0,0,.5f,.8f,160,10,10));
    assert(!hasMask(ABYSSAL_AZAZEL,11));assert(!hasMask(ABYSSAL_BLOOD_GHOST,6));
    assert(aura(ABYSSAL_BLOOD_GHOST)&&aura(ABYSSAL_FLESHWIZARD)&&!aura(ABYSSAL_BLOT));
    assert(light(ABYSSAL_BLOT,false).r>light(ABYSSAL_BLOT,false).g);
    assert(light(ABYSSAL_FLESHWIZARD,false).r==light(ABYSSAL_FLESHWIZARD,false).g);
    assert(light(ABYSSAL_ABADDON,true).radius>light(ABYSSAL_ABADDON,false).radius);
    unsigned char pal[768]={},pixels[4*4*2]={};pal[3]=220;pal[4]=20;pal[5]=10;
    for(int i=0;i<16;++i){pixels[2*i]=1;pixels[2*i+1]=255;}
    pixels[2*(1*4+1)+1]=0;auto m=mask(ABYSSAL_BLOT,22,0,4,4,pixels,pal);assert(m.size()==16&&!m[5]&&m[6]==255&&!m[4]);
    assert(mask(ABYSSAL_BLOT,21,0,4,4,pixels,pal).empty());assert(mask(ABYSSAL_BLOT,22,0,513,4,pixels,pal).empty());
    puts("Abyssal emissive profiles: eyes, wings, projectiles, aura, alpha and bounds passed");
}
