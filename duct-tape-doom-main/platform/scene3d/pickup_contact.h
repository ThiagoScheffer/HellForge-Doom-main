#pragma once
#include <algorithm>
#include <cmath>

namespace doom3d::pickup_contact {
constexpr int maskSize=32;
constexpr float maxDistance=640.f,fadeStart=384.f,maxGap=12.f;
inline float radius(float artworkWidth,float artworkHeight,float collisionRadius) {
    return std::clamp(std::min(collisionRadius,std::max(artworkWidth*.32f,artworkHeight*.22f)),4.5f,14.f);
}
inline float opacity(float light,float gap,float distance) {
    if(gap< -3.f||gap>=maxGap||distance>=maxDistance)return 0.f;
    const float ground=1.f-std::max(0.f,gap)/maxGap;
    const float range=std::clamp((maxDistance-distance)/(maxDistance-fadeStart),0.f,1.f);
    return (.08f+.26f*std::clamp(light,0.f,1.f))*ground*range;
}
// The existing shadow shader multiplies mask coverage by .35+.65*v.
// Precompensate that directional ramp in this one symmetric mask so the
// final contact shadow does not have a false light direction.
inline float coverage(float u,float v) {
    const float x=2.f*u-1.f,y=2.f*v-1.f;
    const float t=std::clamp(1.f-x*x-y*y,0.f,1.f);
    return std::min(1.f,.60f*t*t/(.35f+.65f*v));
}
}
