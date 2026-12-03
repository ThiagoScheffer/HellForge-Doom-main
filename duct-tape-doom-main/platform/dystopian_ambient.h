#ifndef HELLFORGE_DYSTOPIAN_AMBIENT_H
#define HELLFORGE_DYSTOPIAN_AMBIENT_H
#include "atmospheric_cycle.h"
#include <cstdint>
namespace dystopian {
// Stable public setting values. Auto is artwork/palette verified by the caller.
inline constexpr int resolve(bool enabled,int requested,doom_cycle::Environment env) {
    using E=doom_cycle::Environment;
    if(!enabled||requested<1||requested>7||requested==6)return 0;
    if(requested!=1)return requested;
    switch(env) {
        case E::Phobos: return 2;
        case E::Deimos: return 3;
        case E::Starport: return 5;
        case E::City: return 4;
        case E::Inferno: case E::BloodHell: return 7;
        default: return 0;
    }
}
inline constexpr uint32_t mix(uint32_t x) {
    x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;return x^(x>>16);
}
// Exactly representable in a GLSL float; no gameplay RNG or load serial.
inline constexpr uint32_t seed(int episode,int map,int profile,uint64_t artwork) {
    return mix(uint32_t(episode)*0x9e3779b9u ^ uint32_t(map)*0x85ebca6bu ^
        uint32_t(profile)*0xc2b2ae35u ^ uint32_t(artwork) ^ uint32_t(artwork>>32))&65535u;
}
}
#endif
