/* HELLFORGE D3.3 — fair cosmetic lightning on original dead-tree sprites.
   Selection, pulse, and ember timing are independent of Doom gameplay RNG.
   This header intentionally has no Doom engine or rendering dependencies. */
#ifndef HELLFORGE_LIGHTNING_INTERACTIONS_H
#define HELLFORGE_LIGHTNING_INTERACTIONS_H
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace doom_strike {
constexpr float maxTargetDistance=800.f;
constexpr int boltSegments=34;
constexpr int branchSegments=9;
constexpr int emberCount=22;
constexpr int emberLifetimeTics=26;
constexpr int flameLifetimeTics=24*35;
constexpr int maxBurningTrees=4;
constexpr int flameStrands=7;
constexpr int flameSparks=9;
constexpr int fireEmberMotes=12; // small drifting coals surrounding each fire
constexpr int maxCharredTrees=64; // fixed-size per-level cosmetic history
constexpr int maxStrikeHistory=128; // bounded rotation history, no actor pointers
constexpr int peakStrikeBlocks=boltSegments*2+branchSegments*2+1+emberCount;
constexpr int maxFlameBlocks=maxBurningTrees*(flameStrands*2+flameSparks+fireEmberMotes);
inline std::uint32_t hash(std::uint32_t x) {
    x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;x^=x>>16;return x;
}
inline float unit(std::uint32_t x) {return float(hash(x)&0xffffffu)/16777216.f;}
// Vanilla Doom dead trees: MT_MISC40 / SPR_TRE1 (thing 43, small),
// and MT_MISC76 / SPR_TRE2 (thing 54, large). Never identify replacements
// by color alone: caller verifies both the actor type and displayed sprite.
inline bool stockTree(int type,int sprite,int smallType,int smallSprite,int bigType,int bigSprite) {
    return (type==smallType&&sprite==smallSprite)||(type==bigType&&sprite==bigSprite);
}
// Caller provides actor type and *actual displayed* sprite identity.
inline bool eligibleTree(int type,int sprite,int treeType,int treeSprite,
                         bool sky,float distance,float headroom,bool smallTree=false) {
    // TRE1 is a short decoration (vanilla actor height 16), so the old
    // common 56-unit gate incorrectly rejected it in low open-sky sectors.
    // Both variants still require a genuine sky ceiling and clear headroom.
    const float minimum=smallTree?24.f:56.f;
    return type==treeType&&sprite==treeSprite&&sky&&
           distance>=24.f&&distance<=maxTargetDistance&&headroom>=minimum;
}
// Map-local location identity for fire, charcoal and strike rotation.
// No mobj_t pointers survive an event. One-unit tolerance handles fixed-point
// conversion while checking sector, stock type and displayed sprite as well.
inline bool sameTree(int sector,int type,int sprite,float x,float y,
                     int otherSector,int otherType,int otherSprite,float otherX,float otherY) {
    return sector==otherSector&&type==otherType&&sprite==otherSprite&&
           std::abs(x-otherX)<1.f&&std::abs(y-otherY)<1.f;
}
// A target is selected on ~90% of the existing storm events if a qualifying
// tree is present; events themselves retain their approved cadence.
inline bool selectEvent(std::uint32_t seed) {return unit(seed^0x66c2d31bu)<.90f;}
// 20% chance per confirmed tree impact, evaluated only once when it occurs.
inline bool ignite(std::uint32_t seed) {return unit(seed^0x9f386a21u)<.20f;}
inline bool fireActive(int born,int now) {
    return born>=0 && now>=born && now-born<flameLifetimeTics;
}
inline float fireFade(int born,int now) {
    if(!fireActive(born,now))return 0.f;
    const int remaining=flameLifetimeTics-(now-born);
    return std::min(1.f,float(remaining)/float(2*35));
}
inline float impactFade(int age) {
    return age<0||age>=emberLifetimeTics?0.f:
        std::clamp(1.f-float(age)/float(emberLifetimeTics),0.f,1.f);
}
inline bool drawBolt(int age) {return age>=0&&age<=8;}
inline constexpr int crownContactAge=3;
inline constexpr int dischargeEndAge=12;
inline constexpr int strikeEndAge=20;
struct StrikeVisual {
    float descent=0.f,main=0.f,impact=0.f,trunk=0.f,trunkProgress=0.f;
};
inline StrikeVisual strikeVisual(int age) {
    if(age<0||age>=strikeEndAge)return {};
    if(age<crownContactAge)return {(age+1)/4.f,.30f+.12f*age,0.f,0.f,0.f};
    const int contactAge=age-crownContactAge;
    return {1.f,std::max(0.f,1.f-contactAge/7.f),
        std::max(0.f,1.f-contactAge/8.f),
        std::max(0.f,1.f-contactAge/16.f)*std::min(1.f,contactAge/2.f),
        std::min(1.f,float(contactAge)/(dischargeEndAge-crownContactAge))};
}
// A tree impact gets the close recording after a short, credible delay.
// Replace (do not stack) the normal distant/medium thunder for that event.
struct CloseThunder {
    int due=-1;
    bool replaceOriginal=false;
};
inline void scheduleClose(CloseThunder &s,int tic,int rate) {
    s.due=tic+std::max(1,int(std::lround(0.28f*float(std::max(1,rate)))));
    s.replaceOriginal=true;
}
inline bool useOrdinaryThunder(CloseThunder &s) {
    if(!s.replaceOriginal)return true;
    s.replaceOriginal=false;
    return false;
}
inline bool closeReady(CloseThunder &s,int tic) {
    if(s.due<0||tic<s.due)return false;
    s.due=-1;
    return true;
}
// Anchored at both ends, so the bolt meets the target and sky consistently.
inline float lateral(int segment,int count,std::uint32_t seed) {
    const float u=float(segment)/float(std::max(1,count));
    const float taper=std::min(1.f,4.f*std::min(u,1.f-u));
    return (unit(seed+std::uint32_t(segment)*0x9e3779b9u)-.5f)*12.f*taper;
}
} // namespace doom_strike
#endif
