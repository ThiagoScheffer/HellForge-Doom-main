#ifndef P_INVENTORY_POLICY_H
#define P_INVENTORY_POLICY_H
#include <stdint.h>
static inline uint32_t EQ_Hash(uint32_t x){x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;return x^(x>>16);}
static inline int EQ_BackpackRoll(int episode,int map,int x,int y,int angle){
    uint32_t seed=EQ_Hash((uint32_t)episode)^EQ_Hash((uint32_t)map+0x6e624eb7u);
    seed=EQ_Hash(seed^(uint32_t)x);seed=EQ_Hash(seed^(uint32_t)y);seed=EQ_Hash(seed^(uint32_t)angle);
    return seed%100u<15u;
}
#endif
