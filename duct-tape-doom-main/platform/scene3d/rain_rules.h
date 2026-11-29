#pragma once

#include <algorithm>
#include <array>

namespace doom3d::rainfx {
constexpr float rainThreshold=.01f, moistureThreshold=.015f;
constexpr float soakSeconds=25.f, drySeconds=120.f;
constexpr float windowSoak=8.f, windowDry=240.f, sillDrain=16.f;
constexpr float leakSoak=12.f, leakDrain=35.f;
constexpr float runoffSoak=8.f, runoffDry=20.f, runoffTransfer=.65f;
constexpr float washPale=6.f, washRemove=15.f, washComplete=washPale+washRemove;
constexpr int maxPuddles=128, maxRunoff=128, maxWindowDrips=64, maxLeaks=4;
constexpr int maxRecordsPerSector=4, runoffHops=4, runoffInterval=4;

struct DetailBudget { int puddles,runoff,windowDrips,leaks,blocks; };
inline constexpr std::array<DetailBudget,3> detailBudgets{{
    {8,4,4,4,128},{16,8,8,4,256},{24,16,12,4,512}
}};

inline float unit(float v) {return std::clamp(v,0.f,1.f);}
inline float approach(float moisture,float supply,float dt,float soak,float dry) {
    return unit(moisture+(supply>rainThreshold?unit(supply)*dt/soak:-dt/dry));
}
inline float puddleAmount(float moisture) {
    const float q=unit((moisture-.35f)/.65f);
    return q*q*(3.f-2.f*q);
}
}
