// Standalone regression test for Optical Bloom & Glow 2.0.
// From repository root: c++ -std=c++17 -Wall -Wextra -Werror -pedantic tests/optical_halo_policy_test.cpp -o /tmp/optical_halo_test && /tmp/optical_halo_test
#include "../platform/optical_glow.h"
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>

using doom_material_light::Kind;
using namespace doom3d;
static int checks=0;
static void check(bool ok,const char *message) {
    ++checks;
    if(!ok){std::cerr<<"FAIL: "<<message<<'\n';std::exit(1);}
}
static bool close(float a,float b){return std::abs(a-b)<1e-6f;}
int main() {
    const Kind compact[]={Kind::Indicator,Kind::ArtworkIndicator,Kind::ConsoleDot,
        Kind::MiniIndicator,Kind::GreenPixel,Kind::Signal,Kind::ConsolePulse,
        Kind::ArtworkAccent,Kind::SecurityStrip};
    for(Kind k:compact) {
        check(close(opticalBloomWeight(k,.05f,false),1.f),"compact source nominal Bloom");
        check(close(opticalGlowMaterialWeight(k,.05f,false),1.f),"compact source nominal Glow");
    }
    check(close(opticalBloomWeight(Kind::Fixture,.05f,false),.85f),"fixture Bloom");
    check(close(opticalGlowMaterialWeight(Kind::Fixture,.05f,false),.75f),"fixture Glow");
    check(close(opticalBloomWeight(Kind::Diffuser,.05f,false),.35f),"diffuser Bloom");
    check(close(opticalGlowMaterialWeight(Kind::Diffuser,.05f,false),.25f),"diffuser Glow");
    check(close(opticalBloomWeight(Kind::Display,.05f,false),.25f),"display Bloom");
    check(close(opticalGlowMaterialWeight(Kind::Display,.05f,false),.18f),"display Glow");
    check(close(opticalBloomWeight(Kind::Indicator,1.f,false),.5f),"dense Bloom attenuation");
    check(close(opticalGlowMaterialWeight(Kind::Indicator,1.f,false),.35f),"dense Glow attenuation");
    check(close(opticalBloomWeight(Kind::Custom,.05f,true),1.f),"signal override Bloom");
    check(close(opticalGlowMaterialWeight(Kind::Custom,.05f,true),1.f),"signal override Glow");
    const Kind all[]={Kind::None,Kind::Indicator,Kind::Display,Kind::Fixture,Kind::Diffuser,
        Kind::Glass,Kind::Fire,Kind::Liquid,Kind::Custom,Kind::Signal,Kind::ArtworkIndicator,
        Kind::ArtworkDiffuser,Kind::ArtworkLowerDiffuser,Kind::ArtworkStep,Kind::ArtworkAccent,
        Kind::ConsoleDot,Kind::ConsolePulse,Kind::GreenPixel,Kind::ExitDoor,Kind::Bookshelf,
        Kind::SecurityStrip,Kind::MiniIndicator,Kind::ScreenText};
    for(Kind k:all)for(bool signal:{false,true}) {
        float oldB=opticalBloomWeight(k,0.f,signal),oldG=opticalGlowMaterialWeight(k,0.f,signal);
        for(int i=0;i<=100;++i) {
            float c=i*.01f,b=opticalBloomWeight(k,c,signal),g=opticalGlowMaterialWeight(k,c,signal);
            check(std::isfinite(b)&&b>=0.f&&b<=1.f&&b<=oldB+1e-6f,"bounded monotonic Bloom");
            check(std::isfinite(g)&&g>=0.f&&g<=1.f&&g<=oldG+1e-6f,"bounded monotonic Glow");
            if(k==Kind::Glass)check(b==0.f&&g==0.f,"glass never gains halo from material policy");
            oldB=b;oldG=g;
        }
        for(float invalid:{std::numeric_limits<float>::quiet_NaN(),std::numeric_limits<float>::infinity(),-std::numeric_limits<float>::infinity()}) {
            check(close(opticalBloomWeight(k,invalid,signal),oldB),"nonfinite coverage conservative Bloom");
            check(close(opticalGlowMaterialWeight(k,invalid,signal),oldG),"nonfinite coverage conservative Glow");
        }
    }
    for(int mode=0;mode<=2;++mode)for(bool glow:{false,true}) {
        const auto a=makeOpticalPassPolicy(true,mode,.65f,glow,.35f);
        check(a.bloomActive()==(mode!=0)&&a.glowActive()==glow,"independent pass toggles");
        check(a.active()==(mode!=0||glow),"combined pass activation");
        check(!makeOpticalPassPolicy(false,mode,1.f,glow,1.f).active(),"disabled pass gate");
    }
    auto p=makeOpticalPassPolicy(true,2,0.f,true,1.f);
    check(!p.bloomActive()&&p.bloomMode==0&&p.glowActive(),"Glow-only aliases Bloom allocation safely by policy");
    p=makeOpticalPassPolicy(true,1,2.f,true,-1.f);
    check(p.bloomActive()&&p.bloomIntensity==1.5f&&!p.glowActive(),"intensity bounds");
    check(!makeOpticalPassPolicy(true,1,std::numeric_limits<float>::quiet_NaN(),true,0.f).active(),"nonfinite intensity gate");
    check(opticalGlowPixelWeight(1.f,1.f,1.f,1.f,false,false)==0.f,"ineligible bright pixels stay excluded");
    check(opticalGlowPixelWeight(1.f,1.f,1.f,1.f,true,true)==0.f,"eye exclusion unchanged");
    check(opticalGlowPixelWeight(1.f,1.f,1.f,0.f,true,false)==0.f,"transparent pixels excluded");
    check(close(opticalGlowPixelWeight(1.f,1.f,1.f,1.f,true,false),1.f),"eligible white source");
    std::cout<<"PASS: "<<checks<<" optical policy checks\n";
}
