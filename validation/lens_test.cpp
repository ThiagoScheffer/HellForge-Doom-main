#include "scene3d.h"
#include <cassert>
#include <cstddef>
#include <iostream>
#include <random>
using namespace doom_lens;
static_assert(sizeof(doom3d::Uniforms)==448);
static_assert(offsetof(doom3d::Uniforms,equipmentVision)==432);
static_assert(sizeof(doom3d::Vertex)==64);
int main(){
    using K=doom_material_light::Kind;
    assert(eligibility(K::Fixture,.1f)==.85f);
    assert(eligibility(K::Diffuser,.8f)==.20f);
    assert(eligibility(K::Diffuser,.1f)==.65f);
    for(auto k:{K::None,K::Indicator,K::Display,K::Glass,K::Fire,K::Liquid,K::ConsoleDot,K::ScreenText,K::ArtworkIndicator,K::MiniIndicator})assert(eligibility(k,.1f)==0);
    assert(eligibility(K::Signal,.1f)==.45f);
    assert(eligibility(K::SecurityStrip,.1f)==.25f);
    float right[]={0,1,0},forward[]={1,0,0},up[]={0,0,1},proj[]={1,2};Projected p;
    assert(project({100,0,0},right,forward,up,proj,p)&&p.x==.5f&&p.y==.5f&&p.depth==100.f);
    assert(project({100,50,25},right,forward,up,proj,p)&&p.x==.75f&&p.y==.25f);
    assert(!project({-1,0,0},right,forward,up,proj,p));
    assert(!project({1,2,0},right,forward,up,proj,p));
    assert(!project({0,0,0},right,forward,up,proj,p));
    assert(edgeFade(0,.5f)==0&&edgeFade(.5f,.5f)==1);
    std::vector<Projected> candidates(1000),best,reference;
    std::mt19937 rng(37);
    for(int i=0;i<1000;++i){candidates[i].key[0]=i;candidates[i].score=float(rng()%20+1);}
    reference=candidates;std::sort(reference.begin(),reference.end(),better);
    for(int repeat=0;repeat<20;++repeat){std::shuffle(candidates.begin(),candidates.end(),rng);best.clear();for(auto& c:candidates)insert(best,c,12);assert(best.size()==12);for(int i=0;i<12;++i)assert(best[i].key==reference[i].key);}
    auto dupe=best.back();dupe.score=1000;insert(best,dupe,12);assert(best.front().key==dupe.key&&best.size()==12);
    assert(slots==13);assert(eligibility(K::Custom,.1f)==.55f);assert(eligibility(K::Custom,.8f)==0.f);
    std::vector<uint8_t> mask={255,0,0,0,255};auto a=luminousAnchor(mask,5,1);assert(a.weight==1.f&&(a.u==.5f||a.u==4.5f));assert(luminousAnchor({},5,1).weight==0);
    doom3d::Settings s;assert(s.lensArchitecture&&s.lensDecoration&&s.lensItems&&!s.lensFire);assert(s.lensFlare==1&&s.solarLensFlare==1&&s.emissiveLensFlare==1&&s.lensFlareSources==3&&s.lensFlareStyle==0);
    assert(s.solarLensIntensity==65&&s.emissiveLensIntensity==35&&s.lensFlareStreak==30&&s.lensFlareGhost==50);
    std::cout<<"Lens selection/eligibility/projection/defaults, 20 randomized insertion orders, camera/vertex ABI: PASS\n";
}
