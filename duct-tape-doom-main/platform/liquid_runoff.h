#ifndef DOOM_LIQUID_RUNOFF_H
#define DOOM_LIQUID_RUNOFF_H
#include <algorithm>
#include <cmath>
namespace doom_liquid {
// Shared easing; wall decals retain their existing 4-tic quantization.
inline float runoffGrowth(float age,float duration=3.f) {
    const float t=std::clamp(age/std::max(duration,.001f),0.f,1.f);
    return 1.f-(1.f-t)*(1.f-t);
}
}
#endif
