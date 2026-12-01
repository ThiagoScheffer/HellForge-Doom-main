#ifndef HELLFORGE_CELESTIAL_TRANSMISSION_H
#define HELLFORGE_CELESTIAL_TRANSMISSION_H
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstddef>
namespace doom3d {
// The optional CPU and GPU layers each cost this many bytes at most.
// Keep very large maps on their previous static glass path instead of
// risking another full atlas allocation. The base bake remains unchanged.
constexpr size_t solarTransmissionBudget=128ull*1024*1024;
inline constexpr bool solarTransmissionFits(size_t flat,size_t wall) {
    return flat<=solarTransmissionBudget&&wall<=solarTransmissionBudget-flat;
}
// Source-neutral RGB is stored at half scale, matching the existing bake.
// The live celestial tint and energy are applied after decoding (GLSL uses
// the same UNORM decode). Do not store weather or cloud state in the cache.
inline uint8_t encodeSolarTransmission(float value) {
    return static_cast<uint8_t>(std::lround(std::clamp(value*0.5f,0.0f,1.0f)*255.0f));
}
inline float decodeSolarTransmission(uint8_t value) {return value*(2.0f/255.0f);}
inline float solarTransmissionEnergy(uint8_t value,float tint,float energy,float cloud=1.0f) {
    return decodeSolarTransmission(value)*tint*energy*cloud;
}
// Indirect solar coefficients are source-neutral. A hit contributes at most
// 1 unit of direct exposure plus 2 units of decoded glass transmission;
// encode at quarter scale to leave headroom without clipping that range.
constexpr float celestialBounceRange=4.0f;
inline uint8_t encodeCelestialBounce(float coefficient) {
    return static_cast<uint8_t>(std::lround(std::clamp(coefficient/celestialBounceRange,0.0f,1.0f)*255.0f));
}
inline float decodeCelestialBounce(uint8_t coefficient) {
    return coefficient*(celestialBounceRange/255.0f);
}
inline float celestialBounceEnergy(uint8_t coefficient,float tint,float energy,float cloud) {
    return decodeCelestialBounce(coefficient)*tint*energy*cloud;
}
inline float weatherCelestialTint(float tint,int channel,float cold) {
    constexpr float ice[3]={.70f,.83f,1.f};
    return tint*(1.0f-cold)+ice[channel]*cold;
}
}
#endif
