#pragma once

#include <algorithm>
#include <array>
#include <cmath>

namespace doom3d::rainfx {
constexpr float rainThreshold=.01f, moistureThreshold=.015f;
constexpr float soakSeconds=15.f, drySeconds=150.f, initialRainyMoisture=.60f;
constexpr float windowSoak=8.f, windowDry=240.f, sillSoak=5.f, sillDrain=18.f, sillThreshold=.12f;
constexpr float portalSoak=8.f, portalDry=150.f, portalTransfer=.45f;
constexpr float leakSoak=12.f, leakDrain=35.f;
constexpr float runoffSoak=8.f, runoffDry=20.f, runoffTransfer=.65f;
constexpr float washPale=6.f, washRemove=15.f, washComplete=washPale+washRemove;
constexpr int maxPuddles=128, maxRunoff=128, maxWindowDrips=64, maxLeaks=4, maxPortals=128;
constexpr int maxRecordsPerSector=4, runoffHops=4, runoffInterval=4;
constexpr int maxRoofRunoff=128;
constexpr float surfaceOffset=.25f, roofDropOffset=.8f;
constexpr float roofSoak=2.f, roofDry=12.f, bloodDrain=30.f;
inline int roofBudget(int detail) { return 2 << std::clamp(detail,0,2); }
struct FlowMaterial {float width,beadWidth,trailAlpha,beadAlpha,speed;};
inline constexpr FlowMaterial waterFlow{.34f,.56f,.22f,.49f,1.f};
inline constexpr FlowMaterial bloodFlow{.46f,.70f,.34f,.60f,.73f};
inline bool roofOpening(float skyFloor,float skyCeil,float roofFloor,float roofCeil) {
    return roofCeil<=skyCeil&&roofCeil-std::max(skyFloor,roofFloor)>=6.f;
}

struct DetailBudget { int puddles,runoff,windowDrips,indoorParticles,leaks,blocks; };
inline constexpr std::array<DetailBudget,3> detailBudgets{{
    {8,4,4,16,4,128},{16,8,8,32,4,256},{24,16,12,48,4,512}
}};

inline float unit(float v) {return std::clamp(v,0.f,1.f);}
// Anchor spawn height to the world, not the viewer: changing camera height
// must not change the flight period and phase of every visible drop.
inline float outdoorRainTop(float floor,float ceiling) {
    return std::max(ceiling,floor+256.f);
}
struct CurtainFall {float z,fade;};
inline CurtainFall curtainFall(float now,float speed,float phase,float bottom,float top) {
    const float height=top-bottom;
    if(height<=0.f||speed<=0.f)return {bottom,0.f};
    const float travel=std::fmod(now*speed+height*unit(phase),height);
    const float edge=std::min(24.f,height*.2f);
    return {top-travel,unit(std::min(travel,height-travel)/edge)};
}
inline float approach(float moisture,float supply,float dt,float soak,float dry) {
    return unit(moisture+(supply>rainThreshold?unit(supply)*dt/soak:-dt/dry));
}
inline float puddleAmount(float moisture) {
    return std::sqrt(unit((moisture-.15f)/.85f));
}
inline float puddleRadius(float limit,float amount) {
    if(amount<=moistureThreshold)return 0.f;
    const float start=std::min(6.f,limit);
    return start+(limit-start)*std::sqrt(amount);
}
inline float alignment(float wx,float wy,float nx,float ny) {
    const float speed=std::hypot(wx,wy);
    return speed>.001f?unit((wx*nx+wy*ny)/speed):0.f;
}
}
