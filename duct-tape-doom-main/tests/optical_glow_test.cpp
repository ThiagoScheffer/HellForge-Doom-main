#include "../platform/optical_glow.h"
#include "../platform/optical_bloom.h"
#include <cstdio>
#include <cstdlib>
#include <limits>

using namespace doom3d;

static void require(bool value,const char *message) {
    if(value)return;
    std::fprintf(stderr,"FAIL Optical Glow: %s\n",message);
    std::exit(EXIT_FAILURE);
}

int main() {
    for(int bloom=0;bloom<=2;++bloom)for(bool glow:{false,true}) {
        auto policy=makeOpticalPassPolicy(true,bloom,.65f,glow,.35f);
        require(policy.bloomMode==bloom&&policy.bloomActive()==(bloom!=0),"Bloom mode and activation");
        require(policy.glowActive()==glow&&policy.active()==(glow||bloom!=0),"independent Glow activation");
    }
    require(!makeOpticalPassPolicy(false,2,.65f,true,.35f).active(),"master exclusion");
    require(!makeOpticalPassPolicy(true,2,0,true,0).active(),"zero intensities");
    require(opticalGlowStrength(-1)==0&&opticalGlowStrength(3)==1.5f,"intensity bounds");
    require(opticalGlowStrength(std::numeric_limits<float>::infinity())==0&&
            opticalGlowStrength(std::numeric_limits<float>::quiet_NaN())==0,"nonfinite intensity");
    require(opticalGlowPixelWeight(1,1,1,1,true,false)==1,"white-hot core");
    require(opticalGlowPixelWeight(.1f,.3f,1,1,true,false)>0,"saturated luminous art");
    require(opticalGlowPixelWeight(1,1,1,0,true,false)==0,"transparent pixels");
    require(opticalGlowPixelWeight(1,1,1,1,true,true)==0,"eye pixels");
    require(opticalGlowPixelWeight(1,1,1,1,false,false)==0,"ineligible fullbright art");
    using K=doom_material_light::Kind;
    require(opticalBloomWeight(K::Glass,0,false)==0,"glass exclusion");
    require(opticalBloomWeight(K::Fixture,0,false)==.65f&&
            opticalBloomWeight(K::Fixture,1,false)==.325f,"existing material strength and coverage");
    std::puts("PASS Optical Glow policies and pixel masks");
}
