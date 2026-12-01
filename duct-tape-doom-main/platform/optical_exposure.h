#ifndef HELLFORGE_OPTICAL_EXPOSURE_H
#define HELLFORGE_OPTICAL_EXPOSURE_H
#include "lighting_model.h"
namespace doom3d {
// Measurement is held between game tics. All state below is presentation-only.
struct SmoothExposure {
    float meterEV=0.f,adaptedEV=0.f,outputEV=0.f;
    bool ready=false;
    void reset() {*this={};}
    static float blend(float dt,float tau) {return -std::expm1(-dt/tau);}
    float step(float measured,float dt,int model,bool darkCelestial,float cycleDay=1.f) {
        if(!std::isfinite(measured)) measured=.05f;
        const float target=std::log2(std::clamp(measured,.05f,2.f));
        if(!ready) {meterEV=adaptedEV=target;outputEV=0.f;ready=true;return 1.f;}
        // Do not integrate a suspension or a loading hitch as one large step.
        dt=std::isfinite(dt)&&dt>0.f&&dt<=.25f?dt:0.f;
        meterEV+=(target-meterEV)*blend(dt,.18f);
        adaptedEV+=(meterEV-adaptedEV)*blend(dt,meterEV>adaptedEV?.45f:1.8f);
        const float meter=std::exp2(meterEV);
        float ceiling=std::min(doom_lighting_model::exposureUpperLimit(model),
            1.f+.5f*std::clamp((meter-.18f)/.42f,0.f,1.f));
        if(darkCelestial)ceiling=std::min(ceiling,1.0625f);
        ceiling=std::min(ceiling,1.0625f+.4375f*std::clamp(cycleDay,0.f,1.f));
        const float high=std::log2(ceiling),low=std::log2(.6f);
        // Soft dead zone rather than a threshold that jumps by a fixed step.
        const float delta=.5f*(meterEV-adaptedEV);
        const float wanted=std::clamp(std::copysign(std::max(0.f,std::abs(delta)-.02f),delta),low,high);
        outputEV=std::clamp(outputEV+(wanted-outputEV)*blend(dt,.08f),low,high);
        return std::exp2(outputEV);
    }
};
}
#endif
