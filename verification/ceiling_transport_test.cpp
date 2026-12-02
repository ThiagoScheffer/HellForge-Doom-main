#include "adaptive_uac_art.h"
#include "material_light_policy.h"
#include "surface_lighting.h"
#include "baked_lighting.h"
#include <cassert>
#include <fstream>
#include <iterator>
#include <numeric>
using namespace doom_material_light;
using namespace doom_lighting_model;
static float transport(float height,float radius,float strength,float x=0,bool blocked=false) {
    BakeMap map;map.sectors.push_back({0,height,false,{}});
    if(blocked) {map.lines.push_back({16,-64,16,64,0,-1});map.sectors[0].lines.push_back(0);}
    BakeLight light={0,0,height-8,radius,strength,.35f,{1,1,1}};
    float rgb[3]={},normal[3]={0,0,1};
    return addBakedLight(map,light,0,x,0,0,normal,rgb);
}
int main(int argc,char**argv) {
    assert(argc==2);
    for(auto k:{DOOM_ADAPTIVE_NONE,DOOM_ADAPTIVE_FIXTURE,DOOM_ADAPTIVE_WINDOW,DOOM_ADAPTIVE_DISPLAY,DOOM_ADAPTIVE_DOOR}) {
        assert(adaptiveRadius(k,true)==adaptiveRadius(k,false));
        for(int model:{Enhanced,Hybrid,Physical})for(int peak=0;peak<=255;++peak)
            assert(adaptiveStrength(k,.2f,peak,model,.5f,.75f,true)==adaptiveStrength(k,.2f,peak,model,.5f,.75f,false));
    }
    assert(adaptiveRadius(DOOM_ADAPTIVE_FLAT)==128);
    assert(adaptiveRadius(DOOM_ADAPTIVE_FLAT,true)==256);
    for(int model:{Enhanced,Hybrid,Physical})for(int peak=0;peak<=255;++peak) {
        float a=adaptiveStrength(DOOM_ADAPTIVE_FLAT,1,peak,model,1,1,true);
        assert(a>=0&&a<=.65f);
        assert(adaptiveStrength(DOOM_ADAPTIVE_FLAT,1,peak,model,1,1,false)<=.45f);
        assert(adaptiveStrength(DOOM_ADAPTIVE_FLAT,1,peak,model,1,0,true)==0);
    }
    for(const char* name:{"007F","008F","010F","011F"}) {
        std::ifstream f(std::string(argv[1])+"/"+name+".bin",std::ios::binary);assert(f);
        std::vector<uint8_t> pixels{std::istreambuf_iterator<char>(f),{}};assert(pixels.size()==8192);
        std::vector<uint8_t> mask(4096);
        assert(doom_adaptive_uac::mask(name,true,64,64,pixels.data(),mask.data())==DOOM_ADAPTIVE_FLAT);
        float coverage=std::accumulate(mask.begin(),mask.end(),0.f)/(255*4096.f);
        float old=adaptiveStrength(DOOM_ADAPTIVE_FLAT,coverage,255,Physical,1,1);
        float now=adaptiveStrength(DOOM_ADAPTIVE_FLAT,coverage,255,Physical,1,1,true);
        for(float h:{128.f,136.f,192.f,224.f}) {
            float a=transport(h,128,old),b=transport(h,256,now);
            assert(b>a&&std::round(b*32)>0);
            if(h>=136)assert(a==0);
            if(name==std::string("008F"))std::printf("%s height %.0f: %.6f -> %.6f (quantized %.5f)\n",name,h,a,b,std::round(b*32)/32);
        }
        assert(transport(192,256,now,48)>0);
        assert(transport(192,256,now,48,true)==0);
        assert(transport(272,256,now)==0);
        SurfaceLight a={{0,0,1,0,0,0},32,32,184,256,now,{1,1,1},1};a.radiusLimit=256;
        SurfaceLight b=a;b.x=96;b.key[3]=1;
        auto merged=mergeSurfaceLights(std::vector<SurfaceLight>{a,b});
        assert(merged.size()==1&&merged[0].radius==256);
    }
    puts("PASS: four actual indexed masks, ceiling-only policy, floor reach, quantization, lateral reach, wall occlusion, bounded merge radius, unchanged other kinds");
}
