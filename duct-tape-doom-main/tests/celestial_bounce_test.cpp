#include "../platform/celestial_bounce.h"
#include "../platform/celestial_lighting.h"
#include <cassert>
#include <cmath>
#include <iostream>
#include <random>

using namespace doom3d;
static bool near(float a,float b,float tolerance=2e-6f) { return std::abs(a-b)<=tolerance; }

int main() {
    // Check all representable values and endpoint/saturation behaviour.
    for(int code=0;code<256;++code)
        assert(encodeCelestialBounce(decodeCelestialBounce(static_cast<uint8_t>(code)))==code);
    assert(encodeCelestialBounce(-1.f)==0);
    assert(encodeCelestialBounce(5.f)==255);
    assert(decodeCelestialBounce(255)==4.f);
    assert(solarTransmissionFits(128ull*1024*1024,0));
    assert(!solarTransmissionFits(128ull*1024*1024,1));
    assert(!solarTransmissionFits(129ull*1024*1024,0));
    assert(near(weatherCelestialTint(.50f,0,.30f),.56f));
    assert(near(weatherCelestialTint(.50f,1,.30f),.599f));
    assert(near(weatherCelestialTint(.50f,2,.30f),.65f));
    std::mt19937 random(20261201);
    std::uniform_real_distribution<float> unit(0.f,1.f);
    for(auto source:{CelestialSource::Sun,CelestialSource::Moon,CelestialSource::Eclipse,CelestialSource::BloodEclipse}) {
        const auto profile=celestialProfile(source);
        for(int n=0;n<5000;++n) {
            float a[3],lamp[3],glass[3],sun[3],reference[3],split[6],fallback[6];
            const float visible=unit(random),sector=unit(random),level=unit(random)*profile.energy;
            for(int c=0;c<3;++c) {
                a[c]=unit(random);lamp[c]=2.f*unit(random);glass[c]=2.f*unit(random);
                if(n%5==0)lamp[c]=0;
                if(n%7==0)glass[c]=0;
                sun[c]=profile.tint[c]*level;
                reference[c]=lamp[c]+glass[c]*sun[c];
            }
            // Independent reconstruction of the actual pre-split 2.7 path.
            fillHeadroom(reference,sector);
            for(int c=0;c<3;++c)reference[c]=a[c]*(sun[c]*visible+reference[c]);
            splitBounceRadiance(a,lamp,glass,sun,visible,sector,true,split);
            splitBounceRadiance(a,lamp,glass,sun,visible,sector,false,fallback);
            for(int c=0;c<3;++c) {
                assert(near(fallback[c],reference[c]));
                assert(fallback[c+3]==0.f);
                assert(near(split[c]+split[c+3]*sun[c],reference[c]));
                assert(split[c]>=0.f&&split[c+3]>=0.f&&split[c+3]<=3.f+1e-6f);
                const uint8_t encoded=encodeCelestialBounce(split[c+3]);
                const float full=celestialBounceEnergy(encoded,profile.tint[c],level,1.f);
                assert(near(full,split[c+3]*sun[c],2.f/255.f+1e-6f));
                assert(near(celestialBounceEnergy(encoded,profile.tint[c],level*.4f,.5f),full*.2f));
                assert(celestialBounceEnergy(encoded,profile.tint[c],0.f,1.f)==0.f);
                // Runtime attenuation never changes the baked lamp term.
                const float off=split[c]+celestialBounceEnergy(encoded,profile.tint[c],0.f,1.f);
                assert(off==split[c]);
            }
        }
    }
    float white[3]={1,1,1},zero[3]={},lamp[3]={.8f,.3f,.1f},out[6];
    splitBounceRadiance(white,lamp,zero,zero,0.f,.4f,true,out);
    for(int c=0;c<3;++c)assert(out[c+3]==0.f);
    splitBounceRadiance(white,zero,zero,white,1.f,.4f,true,out);
    for(int c=0;c<3;++c)assert(out[c]==0.f&&out[c+3]==1.f);
    std::cout<<"PASS: 20,000 radiance comparisons, all four celestial profiles, 256 quantization round trips, weather isolation, tint and memory budget.\n";
}
