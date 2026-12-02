#include "platform/settings_layout.h"
#include "platform/material_light_policy.h"
#include "platform/surface_lighting.h"
#include <cassert>
#include <cstdio>
#include <limits>
#include <string>
using namespace doom_material_light;
using namespace doom_lighting_model;
static bool near(float a,float b){return std::abs(a-b)<1e-6f;}
int main(int argc,char **argv) {
    if(argc>1) {for(int i=1;i<argc;++i) std::printf("%s %d\n",argv[i],int(doom_adaptive_emissive_kind(argv[i])));return 0;}
    for(int i=1;i<=8;++i) {char name[9];std::snprintf(name,sizeof(name),"UACLITE%d",i);assert(doom_emissive_kind(name,0)==DOOM_EMISSIVE_NONE);assert(doom_adaptive_emissive_kind(name)==DOOM_ADAPTIVE_FIXTURE);}
    for(const char *name:{"TECHLAMP","UACLITE","LAMP_01","XXLIGHT1"})assert(doom_adaptive_emissive_kind(name)==DOOM_ADAPTIVE_FIXTURE);
    for(const char *name:{"WINLIT01","LITWIN01","WNDLIT01"})assert(doom_adaptive_emissive_kind(name)==DOOM_ADAPTIVE_WINDOW);
    for(const char *name:{"UACCOMP1","UACSCRN1","SCREEN01"})assert(doom_adaptive_emissive_kind(name)==DOOM_ADAPTIVE_DISPLAY);
    for(const char *name:{"003F","METAL01","UACGLASS","WINDOW01","LITE_OFF","DARKLAMP","UNLITWIN","DEADLAMP","FLIGHT01","SLIGHT01","SW1LITE","TOOLIGHT9","","LITEWOOD","LAMP99999"})assert(doom_adaptive_emissive_kind(name)==DOOM_ADAPTIVE_NONE);
    assert(doom_adaptive_emissive_kind(nullptr)==DOOM_ADAPTIVE_NONE);
    assert(doom_emissive_kind("LITE3",0)==DOOM_EMISSIVE_LAMP);
    assert(doom_emissive_kind("TLITE6_1",1)==DOOM_EMISSIVE_LAMP);
    assert(doom_emissive_kind("COMP1",0)==DOOM_EMISSIVE_PANEL);
    const unsigned char bright[]={240,240,240},dark[]={50,50,50},metal[]={160,160,160},red[]={200,24,10},blue[]={15,90,220};
    const int rule=doom_adaptive_pixel_rule(DOOM_ADAPTIVE_FIXTURE);
    assert(doom_emissive_pixel(rule,bright,255)==255);assert(doom_emissive_pixel(rule,dark,255)==0);
    assert(doom_emissive_pixel(rule,metal,255)==0);assert(doom_emissive_pixel(rule,bright,0)==0);
    assert(doom_emissive_pixel(rule,red,255)>0);assert(doom_emissive_pixel(rule,blue,255)>0);
    assert(doom_emissive_pixel(doom_adaptive_pixel_rule(DOOM_ADAPTIVE_DISPLAY),bright,255)==0);
    assert(doom_emissive_pixel(doom_adaptive_pixel_rule(DOOM_ADAPTIVE_DISPLAY),blue,255)>0);
    const unsigned char blackMask[4]={};assert(explicitMaskIdentity(blackMask,4,2,2)!=0);
    for(auto kind:{DOOM_ADAPTIVE_FIXTURE,DOOM_ADAPTIVE_WINDOW,DOOM_ADAPTIVE_DISPLAY}) {
        const float cap=kind==DOOM_ADAPTIVE_FIXTURE?.45f:kind==DOOM_ADAPTIVE_WINDOW?.35f:.12f;
        for(int model:{Enhanced,Hybrid,Physical})for(int peak=0;peak<=255;++peak)for(float coverage:{0.f,.001f,.02f,.25f,1.f}) {
            const float v=adaptiveStrength(kind,coverage,peak,model,1,1);
            assert(v>=0&&v<=cap+1e-6f);if(coverage==0)assert(v==0);
            assert(near(adaptiveStrength(kind,coverage,peak,model,.5f,.25f),v*.125f));
        }
        assert(near(adaptiveStrength(kind,.25f,255,Enhanced,1,1),cap*.5f));
        assert(near(adaptiveStrength(kind,.25f,255,Hybrid,1,1),cap*.875f));
        assert(near(adaptiveStrength(kind,.25f,255,Physical,1,1),cap*.975f));
        assert(adaptiveStrength(kind,.25f,0,Physical,1,1)>adaptiveStrength(kind,.25f,255,Enhanced,1,1));
        assert(adaptiveStrength(kind,.001f,255,Physical,1,1)<.002f);
    }
    assert(adaptiveStrength(DOOM_ADAPTIVE_NONE,1,255,Physical,1,1)==0);
    assert(adaptiveStrength(DOOM_ADAPTIVE_FIXTURE,std::numeric_limits<float>::quiet_NaN(),255,Physical,1,1)==0);
    assert(adaptiveRadius(DOOM_ADAPTIVE_FIXTURE)==160&&adaptiveRadius(DOOM_ADAPTIVE_WINDOW)==128&&adaptiveRadius(DOOM_ADAPTIVE_DISPLAY)==64);
    // Verify real settings default and F4 routing using the supplied headers.
    doom3d::Settings settings;doom3d::Image image;
    assert(settings.adaptiveEmissive==0&&image.adaptiveEmission==DOOM_ADAPTIVE_NONE);
    doom3d::Option option{};option.key="adaptive_emissive";auto path=doom3d::settingLocation(option,"Textures","Glow");
    assert(std::string(path.first)=="Lighting"&&std::string(path.second)=="Global illumination");
    std::puts("PASS: name classification, pixel rules, all-zero mask identity, energy caps, model retention, coverage, defaults and F4 routing");
}
