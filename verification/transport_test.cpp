// Isolated regression using the actual clippedWallPoints implementation and
// existing bake transport. Dead-section removal discards unrelated engine code.
#include "platform/scene3d/surface_lights.cpp"
#include <cassert>
#include <limits>
extern "C" int M_CheckParm(char *) { return 0; }
extern "C" int P_PicAnimationNext(boolean,int,int *) { return 0; }
uint64_t SDL_GetTicksNS() { return 0; }
using namespace doom3d;
using namespace doom_material_light;
using namespace doom_lighting_model;
static bool near(float a,float b) {return std::abs(a-b)<1e-5f;}
static float sample(doom_adaptive_kind kind,float left,float len,float top,float bottom,
                    int firstU,int lastU,int firstV,int lastV) {
    Image image;
    image.width=16;image.height=128;
    // Two columns, one half-intensity: weighted coverage is about 9.4%.
    image.emission.assign(16*128,0);
    unsigned sum=0;
    for(int y=0;y<128;++y) {
        image.emission[y*16+7]=255;image.emission[y*16+8]=128;
        sum+=383;
    }
    image.emissionCoverage=float(sum)/(16*128*255.f);
    image.emissionU=8;image.emissionV=64;
    image.adaptiveEmission=kind;
    static size_t key=0;
    const auto &points=clippedWallPoints(++key,1,image,{left,len,top,bottom},firstU,lastU,firstV,lastV);
    assert(points.size()<=1);
    return points.empty()?0:points.front().coverage;
}
int main() {
    for(auto kind:{DOOM_ADAPTIVE_FIXTURE,DOOM_ADAPTIVE_WINDOW}) {
        assert(near(sample(kind,0,16,0,128,0,0,0,0),1));
        assert(near(sample(kind,0,16,0,64,0,0,0,0),.5f));
        assert(near(sample(kind,0,7,0,128,0,-1,0,0),0));
        assert(near(sample(kind,7,1,0,128,0,0,0,0),255.f/383.f));
        assert(near(sample(kind,-16,16,0,128,-1,-1,0,0),1));
        assert(near(sample(kind,0,48,0,128,0,2,0,0),1));
        assert(near(sample(kind,0,64,0,128,0,3,0,0),1));
    }
    for(auto kind:{DOOM_ADAPTIVE_NONE,DOOM_ADAPTIVE_DISPLAY}) {
        assert(near(sample(kind,0,16,0,128,0,0,0,0),.25f));
        assert(near(sample(kind,0,16,0,64,0,0,0,0),.125f));
        assert(near(sample(kind,0,48,0,128,0,2,0,0),.75f));
    }
    assert(adaptiveRadius(DOOM_ADAPTIVE_FIXTURE)==224.f);
    assert(adaptiveRadius(DOOM_ADAPTIVE_WINDOW)==192.f);
    assert(adaptiveRadius(DOOM_ADAPTIVE_DISPLAY)==64.f);
    for(auto kind:{DOOM_ADAPTIVE_FIXTURE,DOOM_ADAPTIVE_WINDOW,DOOM_ADAPTIVE_DISPLAY}) {
        float cap=kind==DOOM_ADAPTIVE_FIXTURE?.9f:kind==DOOM_ADAPTIVE_WINDOW?.65f:.12f;
        for(int model:{Enhanced,Hybrid,Physical}) for(int peak=0;peak<=255;++peak)
            for(float coverage:{0.f,.001f,.05f,.125f,.25f,1.f}) {
                const float strength=adaptiveStrength(kind,coverage,peak,model,1,1);
                assert(strength>=0&&strength<=cap+1e-6f);
                assert(near(adaptiveStrength(kind,coverage,peak,model,.5f,.25f),strength*.125f));
                if(!coverage) assert(strength==0);
                if(kind==DOOM_ADAPTIVE_DISPLAY) {
                    const float old=.12f*std::clamp(coverage*4.f,0.f,1.f)*
                        (1.f-.5f*peak/255.f*ambientRetention(model))*fixtureOutput(peak,model);
                    assert(near(strength,old));
                }
            }
        assert(near(adaptiveStrength(kind,1,255,Enhanced,1,1),cap*.5f));
        assert(near(adaptiveStrength(kind,1,255,Hybrid,1,1),cap*.875f));
        assert(near(adaptiveStrength(kind,1,255,Physical,1,1),cap*.975f));
    }
    assert(adaptiveStrength(DOOM_ADAPTIVE_NONE,1,255,Physical,1,1)==0);
    assert(adaptiveStrength(DOOM_ADAPTIVE_FIXTURE,std::numeric_limits<float>::quiet_NaN(),255,Physical,1,1)==0);
    // Synthetic open room: measure actual engine light transport to a facing
    // wall 64 units away, with the same 5% mask and 50% crowding as the proposal.
    BakeMap map;map.sectors.push_back({0,128,false,{}});
    const float oldStrength=.45f*.2f*(1-.5f*.05f)*.5f*.25f;
    const float newStrength=adaptiveStrength(DOOM_ADAPTIVE_FIXTURE,.05f,255,Physical,.5f,1.f);
    BakeLight oldLight={0,0,64,160,oldStrength,1,{1,1,1},0,1,0};
    BakeLight newLight={0,0,64,224,newStrength,1,{1,1,1},0,1,0};
    const float normal[]={-1,0,0};float oldRGB[3]={},newRGB[3]={};
    const float oldAmount=addBakedLight(map,oldLight,0,64,0,64,normal,oldRGB);
    const float newAmount=addBakedLight(map,newLight,0,64,0,64,normal,newRGB);
    assert(oldAmount>0&&newAmount>oldAmount);
    assert(std::round(oldRGB[0]*32)==0&&std::round(newRGB[0]*32)>0);
    // Solid divider blocks transport; no change to occlusion rules.
    map.lines.push_back({32,-64,32,64,0,-1});map.sectors[0].lines.push_back(0);
    float blocked[3]={};assert(addBakedLight(map,newLight,0,64,0,64,normal,blocked)==0);
    std::printf("PASS: actual clippedWallPoints (full/partial/dark/repeated/negative offset), unchanged legacy/display coverage, all model peaks, caps and unchanged display policy\n");
    std::printf("Synthetic bake transport: 1.0 %.6f -> 1.1 %.6f; rounded scalar %.5f -> %.5f; solid occlusion PASS\n",oldAmount,newAmount,std::round(oldRGB[0]*32)/32,std::round(newRGB[0]*32)/32);
}
