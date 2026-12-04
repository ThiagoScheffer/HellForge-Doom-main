#include "p_hellfire_pellets.h"
#include <assert.h>
#include <stdio.h>
static int draws,shots;
static int randomByte(void){++draws;return (draws&1)?0:255;}
static void trace(mobj_t *actor,angle_t angle,fixed_t range,fixed_t slope,int damage){
    ++shots;assert(range==384*FRACUNIT&&damage==320);
    assert(angle==actor->angle+(angle_t)(-255*524288));assert(slope==123-255*32);
}
int main(void){mobj_t actor={0};actor.angle=1;P_HellfirePellets(&actor,123,randomByte,trace);assert(shots==5&&draws==20);puts("PASS: five game-space Hellfire traces, 384-unit range, 320 base game damage, native spread arithmetic and bounded RNG draws");}
