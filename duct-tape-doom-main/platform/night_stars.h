#ifndef HELLFORGE_NIGHT_STARS_H
#define HELLFORGE_NIGHT_STARS_H
#include "atmospheric_cycle.h"
namespace doom_cycle {
// Optical sky only: no natural-light, exposure or bake contribution.
// The original cloudy preset remains opaque; City has its own smoke masks.
inline float nightStarVisibility(const State &s,Environment e,Environment artwork,
                                bool openPreset,float rain,float coverage) {
    if(!s.active||e!=artwork||!livingWeather(e)||(!openPreset&&e!=Environment::City)||
       !std::isfinite(s.day)||!std::isfinite(rain)||!std::isfinite(coverage))return 0.f;
    return (1.f-smooth(s.day/.12f))*(1.f-smooth(rain/.025f))*
        (1.f-smooth((coverage-.08f)/.34f));
}
}
#endif
