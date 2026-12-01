#ifndef HELLFORGE_ATMOSPHERIC_EXPOSURE_H
#define HELLFORGE_ATMOSPHERIC_EXPOSURE_H
#include "lighting_model.h"
namespace doom3d {
// Preserve transient stepped eye adaptation, with a dark-scene ceiling.
// A steady scene always converges to unity; no permanent night brightening.
inline float atmosphericExposureStep(float target,float dt,float &adapted,int model,bool darkCelestial,float cycleDay=1.f) {
    target=std::clamp(target,.05f,2.f);
    if(adapted<0.f)adapted=target;
    else {
        const float tau=target>adapted?.45f:1.8f;
        adapted+=(target-adapted)*(1.f-std::exp(-std::clamp(dt,0.f,.5f)/tau));
    }
    float ratio=std::sqrt(target/std::max(adapted,.05f));
    // Preserve darkness under weak celestial sources and in dark interiors.
    float ceiling=1.f+.5f*std::clamp((target-.18f)/.42f,0.f,1.f);
    if(darkCelestial)ceiling=std::min(ceiling,1.0625f);
    ceiling=std::min(ceiling,1.0625f+.4375f*std::clamp(cycleDay,0.f,1.f));
    float exposure=doom_lighting_model::quantizedExposure(ratio,model);
    return std::min(exposure,1.f+std::floor((ceiling-1.f)*16.f+1e-5f)/16.f);
}
}
#endif
