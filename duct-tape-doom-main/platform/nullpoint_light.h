#ifndef DOOM_NULLPOINT_LIGHT_H
#define DOOM_NULLPOINT_LIGHT_H
#include <algorithm>
#include <cstdint>
namespace doom_wcf {
struct NullLight { float radius,strength; };
/* Match the native controller's charge / discharge phase convention. */
inline NullLight nullLight(int phase){
    if(phase<0)return {0.f,0.f};
    const float power=std::clamp(phase/100.f,0.f,1.f);
    const float pulse=phase>100?std::clamp((phase-100)/8.f,0.f,1.f):0.f;
    return phase>100?NullLight{72.f+88.f*pulse,.18f+1.22f*pulse}:NullLight{72.f+72.f*power,.18f+.67f*power};
}
/* Preserve the authored brightmap support and alpha, not the entire sprite. */
inline uint8_t nullEmission(uint8_t mask,uint8_t alpha,bool weapon){
    const unsigned value=weapon?std::min(255u,(unsigned(mask)*3u+1u)/2u):unsigned(mask);
    return uint8_t(value*alpha/255u);
}
}
#endif
