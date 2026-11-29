#pragma once

#include <cstdint>

namespace doom_reactive_decor {

enum class Material : uint8_t { None, Organic, Electrical };
enum class Family : uint8_t {
    None, HangingTwitch, HangingRemains, ImpaledBody, FloorLamp, TallTechLamp, ShortTechLamp
};
enum class Stage : uint8_t { Damaged, Destroyed };

struct Profile {
    Material material;
    uint16_t integrity;
    uint8_t fragments, sparks;
    bool hanging;
};

constexpr Profile profile(Family family)
{
    switch(family) {
    case Family::HangingTwitch:   return {Material::Organic,35,6,0,true};
    case Family::HangingRemains:  return {Material::Organic,25,4,0,true};
    case Family::ImpaledBody:     return {Material::Organic,45,6,0,false};
    case Family::FloorLamp:       return {Material::Electrical,20,0,10,false};
    case Family::TallTechLamp:
    case Family::ShortTechLamp:   return {Material::Electrical,25,0,12,false};
    default:                     return {};
    }
}

} // namespace doom_reactive_decor
