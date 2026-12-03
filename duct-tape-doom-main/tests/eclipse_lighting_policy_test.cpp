// Focused tests of the eclipse profile and public ABI; no SDL3 required.
#include "../platform/scene3d.h"
#include "../platform/atmospheric_skylight.h"
#include <cassert>
#include <cstddef>
#include <iostream>
using namespace doom3d;
static bool same(CelestialProfile a,CelestialProfile b) {
    return a.energy==b.energy&&a.ambient==b.ambient&&a.sky==b.sky&&a.shade==b.shade&&a.gain==b.gain&&a.tint==b.tint;
}
int main(){
    static_assert(sizeof(Uniforms)==432);
    static_assert(offsetof(Uniforms,eclipseLight)==416);
    Settings s;
    assert(s.eclipsePresentation==1&&s.eclipseLivingCorona==1&&s.hellBloodEclipse==0);
    unsigned count=0;
    for(auto source:{CelestialSource::Sun,CelestialSource::Moon,CelestialSource::Eclipse,CelestialSource::BloodEclipse}) {
        for(int mode=0;mode<=2;++mode)for(int i=-10;i<=40;++i) {
            float gain=i*.05f;
            auto p=celestialProfile(source,mode,gain),base=celestialProfile(source);
            if(!isEclipse(source)||mode==0)assert(same(p,base));
            else {
                assert(p.energy==(mode==1?.72f:.78f)*std::clamp(gain,.5f,1.5f));
                assert(p.ambient<base.ambient&&p.sky<base.sky&&p.shade>base.shade&&p.gain>base.gain);
                assert(p.tint[0]==1&&p.tint[0]>p.tint[1]&&p.tint[1]>p.tint[2]);
            }
            ++count;
        }
    }
    for(auto source:{CelestialSource::Eclipse,CelestialSource::BloodEclipse}) {
        auto a=atmosphericSkylight(SkyFillKind::Inferno,source,{1,.3f,.2f},0,1,0,0,true,true);
        auto b=atmosphericSkylight(SkyFillKind::Inferno,source,{1,.3f,.2f},0,1,0,0,true,true,1);
        auto c=atmosphericSkylight(SkyFillKind::Inferno,source,{1,.3f,.2f},0,1,0,0,true,false,2);
        assert(b.strength<a.strength&&c.strength==0&&a.tint!=b.tint);
        ++count;
    }
    assert(eclipseAngles(CelestialSource::Eclipse)==(std::array<float,2>{0,29}));
    assert(eclipseAngles(CelestialSource::BloodEclipse)==(std::array<float,2>{-52,23}));
    std::cout<<"PASS: "<<count<<" profile/skylight cases; canonical direction, defaults and Camera ABI\n";
}
