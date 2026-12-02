#include "../platform/atmospheric_skylight.h"
#include "../platform/scene3d/sky_atmosphere.h"
#include <cassert>
#include <cmath>
#include <iostream>
using namespace doom3d;
static bool near(float a,float b) {return std::abs(a-b)<.0001f;}
int main() {
    assert(skyFillKind(0,true,false)==SkyFillKind::E1Cloudy);
    assert(skyFillKind(2,false,false)==SkyFillKind::Deimos);
    assert(skyFillKind(1,false,false)==SkyFillKind::Inferno);
    assert(skyFillKind(3,false,true)==SkyFillKind::Brown);
    assert(skyFillKind(4,false,false)==SkyFillKind::City);
    assert(skyFillKind(5,false,false)==SkyFillKind::Blood);
    assert(near(daylightProfileScale(true,0),0.f));
    assert(near(daylightProfileScale(true,1),1.f));
    assert(near(daylightProfileScale(true,2),.42f));
    for(int v=0;v<=2;++v)assert(near(daylightProfileScale(false,v),1.f));
    assert(skyFillKind(0,false,false,true)==SkyFillKind::E4Cloudy);
    assert(skyFillKind(2,true,false,true)==SkyFillKind::Deimos);
    assert(atmosphericPresetEligible(false,true,false,false));
    assert(atmosphericPresetEligible(false,false,true,false));
    assert(atmosphericPresetEligible(true,false,false,true));
    assert(atmosphericPresetEligible(true,false,false,false,true));
    assert(!atmosphericPresetEligible(false,false,false,false,true));
    assert(!atmosphericPresetEligible(true,true,true,false));
    assert(!atmosphericPresetEligible(false,false,false,true));
    assert(!atmosphericPresetEligible(false,false,false,false));
    assert(duskElevationDegrees>9.3f&&duskElevationDegrees<=15.f);
    int stormChecks=0;
    for(int w=0;w<=100;++w) {
        float weather=.35f+.65f*w/100.f,previous=weather;
        for(int r=0;r<=100;++r) {
            float storm=r/100.f;
            float direct=celestialBeamTransmission(weather,true,storm);
            assert(direct>=0&&direct<=weather&&direct<=previous+1e-6f);
            if(storm<=.25f)assert(near(direct,weather));
            if(storm>=.85f)assert(near(direct,0));
            assert(near(celestialBeamTransmission(weather,false,storm),weather));
            previous=direct;++stormChecks;
        }
    }
    std::array<float,3> art{.8f,.8f,.8f};
    int samples=0;
    for(int k=0;k<8;++k)for(int c=0;c<4;++c)for(int v=0;v<3;++v)for(int w=0;w<=16;++w) {
        float wet=float(w)/16.f;
        auto a=atmosphericSkylight(SkyFillKind(k),CelestialSource(c),art,v,1.f-.65f*wet,wet,wet,true,true);
        auto off=atmosphericSkylight(SkyFillKind(k),CelestialSource(c),art,v,1.f-.65f*wet,wet,wet,true,false);
        assert(a.strength>0&&a.strength<=.6f&&off.strength==0);
        for(float ch:a.tint)assert(ch>=0&&ch<=1);
        assert(atmosphericFill(a.strength,0,false,true,2)==0);
        assert(atmosphericFill(a.strength,1,true,false,2)==0);
        assert(atmosphericFill(a.strength,1,false,false,0)==0);
        assert(atmosphericFill(a.strength,1,false,false,1)>0);
        ++samples;
    }
    auto e1=atmosphericSkylight(SkyFillKind::E1Cloudy,CelestialSource::Sun,art,0,1,0,0,true,true);
    auto rain=atmosphericSkylight(SkyFillKind::E1Cloudy,CelestialSource::Sun,art,0,.35f,0,1,true,true);
    assert(e1.tint[2]>e1.tint[0]);assert(rain.strength<e1.strength&&rain.strength/e1.strength>.35f);
    auto ice=atmosphericSkylight(SkyFillKind::Deimos,CelestialSource::Sun,art,0,.5f,1,1,true,true);
    auto hell=atmosphericSkylight(SkyFillKind::Inferno,CelestialSource::Eclipse,art,0,.8f,0,0,true,true);
    assert(ice.tint[2]>ice.tint[0]);assert(hell.tint[0]>hell.tint[1]&&hell.tint[1]>hell.tint[2]);
    for(int i=0;i<256;++i)assert(near(unpackSkyVisibility(uint8_t(i)),float(i>>4)/15.f));
    for(int sky=0;sky<=1;++sky)for(int win=0;win<=1;++win)for(int q=2;q<=8;++q)for(int cl=0;cl<=16;++cl)for(int tint=0;tint<=16;++tint) {
        float packed=packAtmosphericControls(true,sky,win,q*.25f,tint/16.f,cl/16.f);
        assert(atmosphericOutdoorEnabled(packed)==bool(sky));
        assert(near(atmosphericWindowStrength(packed),win?q*.25f:0));
        assert(near(atmosphericSkyCast(packed),tint/16.f));
        assert(near(atmosphericCloudScale(packed),cl/16.f));
    }
    assert(packAtmosphericControls(false,true,true,1,1)==-1.f);
    assert(near(brownCloudProjectionScale(1,0),.125f));
    assert(near(brownCloudProjectionScale(1,1),1.f));
    assert(near(brownCloudProjectionScale(0,0),1.f));
    SkyAtmosphereProfile original;original.kind=SkyAtmosphereKind::DuskStorm;
    original.horizon={.6f,.4f,.2f};original.zenith={.3f,.2f,.1f};original.coverage=.75f;original.paintedSky=.5f;
    auto clear=brownSkyAtmosphere(original,1,0),storm=brownSkyAtmosphere(original,1,1),dusk=brownSkyAtmosphere(original,2,0);
    assert(clear.zenith[2]>clear.zenith[0]&&clear.coverage<original.coverage);
    assert(storm.horizon==original.horizon&&storm.zenith==original.zenith&&near(storm.coverage,original.coverage)&&near(storm.paintedSky,original.paintedSky));
    assert(dusk.horizon[0]>dusk.horizon[2]&&dusk.zenith[2]>dusk.zenith[0]);
    for(auto kind:{SkyAtmosphereKind::DuskStorm,SkyAtmosphereKind::DoomMountains,SkyAtmosphereKind::DoomOrange,SkyAtmosphereKind::BurningCityDusk}) {
        original.kind=kind;original.nearAltitude=2130;original.nearScale=8030;original.horizonFade=.12f;
        assert(supportsCloudSkyPreset(kind));
        for(int variant=1;variant<=2;++variant)for(int bin=0;bin<=16;++bin) {
            const auto profile=brownSkyAtmosphere(original,variant,bin/16.f);
            assert(profile.kind==kind&&profile.nearAltitude==original.nearAltitude&&profile.nearScale==original.nearScale);
            assert(profile.horizonFade==original.horizonFade);
            assert(profile.coverage>=0&&profile.coverage<=1);
            if(variant==1&&bin==16)assert(profile.horizon==original.horizon&&profile.zenith==original.zenith&&profile.paintedSky==original.paintedSky);
        }
    }
    for(auto kind:{SkyAtmosphereKind::DoomDeimos,SkyAtmosphereKind::DoomInferno,SkyAtmosphereKind::InfernalAbyss,SkyAtmosphereKind::Legacy}) {
        original.kind=kind;
        assert(!supportsCloudSkyPreset(kind));
        for(int variant=1;variant<=2;++variant)assert(brownSkyAtmosphere(original,variant,0).horizon==original.horizon);
    }
    for(auto kind:{SkyFillKind::E1Cloudy,SkyFillKind::E4Cloudy,SkyFillKind::Brown}) {
        const auto cloudy=atmosphericSkylight(kind,CelestialSource::Sun,art,0,1,0,0,true,true);
        const auto clearStorm=atmosphericSkylight(kind,CelestialSource::Sun,art,1,1,0,1,true,true);
        assert(cloudy.strength>0&&cloudy.strength==clearStorm.strength);
        for(int c=0;c<3;++c)assert(near(cloudy.tint[c],clearStorm.tint[c]));
        assert(atmosphericFill(cloudy.strength,.5f,false,true,1.f)>0);
        assert(atmosphericSkylight(kind,CelestialSource::Sun,art,0,1,0,0,true,false).strength==0);
    }
    std::cout<<samples<<" atmosphere combinations; "<<stormChecks<<" storm cases; packed controls, all sky nibbles, three sky preset families passed\n";
}
