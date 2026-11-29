#pragma once
#include "material_light_coverage.h"
#include <array>
#include <vector>

namespace doom_material_light {
inline constexpr unsigned maxArtworkRegions=64;
inline constexpr size_t maxArtworkTexels=128*1024;
inline constexpr size_t maxArtworkBytes=16*1024*1024;
struct RegionTexel { uint16_t x,y; uint8_t value; };
struct ArtworkRegion {
    Kind kind=Kind::None;
    std::array<int,4> bounds{}; // half-open, composed texture coordinates
    std::vector<RegionTexel> texels;
    CoveredEmission full;
    std::array<float,3> color{};
    float weight=0;
};
struct ArtworkEmission {
    uint64_t serial=0;
    std::vector<ArtworkRegion> regions;
};
inline float regionWeight(Kind kind,double weight,int width,int height) {
    if(!(weight>0)||width<=0||height<=0)return 0;
    const float area=float(weight/255.0);
    switch(kind) {
    case Kind::Signal: return artworkWeight(kind,area/(float(width)*height),0.f);
    case Kind::ArtworkIndicator: return std::clamp(area*.012f,.12f,.24f);
    case Kind::ArtworkStep: return std::clamp(area*.008f,.08f,.14f);
    case Kind::ArtworkAccent: return std::clamp(area*.004f,.035f,.24f);
    case Kind::ConsoleDot: return std::clamp(area*.012f,.10f,.14f);
    case Kind::ConsolePulse: return std::clamp(area*.02f,.16f,.24f);
    case Kind::GreenPixel: return std::clamp(area*.025f,.14f,.26f);
    case Kind::ExitDoor: return std::clamp(area*.015f,.32f,.50f);
    case Kind::Bookshelf: return std::clamp(area*.012f,.12f,.28f);
    case Kind::SecurityStrip: return std::clamp(area*.010f,.10f,.26f);
    case Kind::MiniIndicator: return std::clamp(area*.025f,.13f,.22f);
    case Kind::ScreenText: return std::clamp(area*.008f,.10f,.25f);
    case Kind::ArtworkDiffuser:
    case Kind::ArtworkLowerDiffuser: return std::clamp(area*.003f,.04f,.30f);
    default: return std::clamp(area/(float(width)*height)*8.f,.25f,1.f);
    }
}
inline CoveredEmission clippedRegion(const ArtworkRegion &region,float left,float top,float right,float bottom,size_t &budget) {
    const auto &b=region.bounds;
    if(right<=b[0]||left>=b[2]||bottom<=b[1]||top>=b[3])return {};
    if(left<=b[0]&&right>=b[2]&&top<=b[1]&&bottom>=b[3])return region.full;
    if(region.texels.size()>budget){budget=0;return {};}
    budget-=region.texels.size();
    CoveredEmission sum;
    for(const auto &p:region.texels) {
        float a=std::max(left,float(p.x)),c=std::min(right,p.x+1.f);
        float d=std::max(top,float(p.y)),e=std::min(bottom,p.y+1.f);
        if(c<=a||e<=d)continue;
        const double w=double(p.value)*(c-a)*(e-d);
        sum.add({w,(a+c)*.5*w,(d+e)*.5*w});
    }
    return sum;
}
} // namespace doom_material_light
