#include <cassert>
#include <cstdio>
#include "../platform/dropitems_visuals.h"
int main(){for(int r=0;r<4;++r)for(bool accent:{false,true}){auto c=doom_dropitems::color(r,accent);for(float x:c)assert(x>=0&&x<=1);}
    auto common=doom_dropitems::color(0,false),rare=doom_dropitems::color(1,false),unique=doom_dropitems::color(2,false),legend=doom_dropitems::color(3,false),gold=doom_dropitems::color(3,true);
    assert(common[0]>0.6f&&common[2]>0.6f);assert(rare[2]>rare[0]&&rare[0]>rare[1]);assert(unique[0]>unique[1]&&unique[1]>unique[2]);assert(legend[0]>legend[2]&&gold[1]>legend[1]);puts("PASS: 4 rarity profiles plus Legendary gold accent");}
