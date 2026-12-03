#pragma once

#include <cstdint>

namespace doom_reactive_decor {

enum class Material : uint8_t { None, Organic, Electrical };
enum class Family : uint8_t {
    None, HangingTwitch, HangingRemains, ImpaledBody, FloorLamp, TallTechLamp, ShortTechLamp,
    HangingGOR2, HangingGOR3, HangingGOR5, HangingHDB1, HangingHDB2, HangingHDB3,
    HangingHDB4, HangingHDB5, HangingHDB6, LivingImpaled, GroundBody, GroundFlesh
};
enum class Stage : uint8_t { Damaged, Critical, Destroyed };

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
    case Family::HangingGOR2: case Family::HangingGOR3:
    case Family::HangingGOR5:    return {Material::Organic,30,5,0,true};
    case Family::HangingHDB1: case Family::HangingHDB2: case Family::HangingHDB3:
    case Family::HangingHDB4: case Family::HangingHDB5: case Family::HangingHDB6:
                                return {Material::Organic,45,6,0,true};
    case Family::LivingImpaled: return {Material::Organic,45,6,0,false};
    case Family::GroundBody:    return {Material::Organic,25,5,0,false};
    case Family::GroundFlesh:   return {Material::Organic,12,3,0,false};
    default:                     return {};
    }
}

constexpr bool ground(Family f) { return f==Family::GroundBody || f==Family::GroundFlesh; }
constexpr bool vocal(Family f) { return f==Family::HangingTwitch || f==Family::LivingImpaled; }
constexpr Stage stage(int remaining,int initial) {
    return remaining<=0?Stage::Destroyed:remaining*2<=initial?Stage::Critical:Stage::Damaged;
}
// Stock decorative actors have 1000 health and are not MF_SHOOTABLE.
// Use their otherwise untouched positive health field for persistent integrity.
// Preserve native save record layout; do not mark decorations dead or resurrectable.
// One additional value marks a destroyed prop whose remains have been emitted.
constexpr int stockHealth=1000;
constexpr int encodedHealth(int remaining,int initial,bool emitted=false) {
    return stockHealth-initial+remaining-(remaining==0 && emitted?1:0);
}
constexpr bool encoded(int health,int initial) {
    return initial>0 && health<stockHealth && health>=stockHealth-initial-1;
}
constexpr int remaining(int health,int initial) {
    return health<=stockHealth-initial?0:health-(stockHealth-initial);
}
constexpr bool emitted(int health,int initial) {
    return health==stockHealth-initial-1;
}
constexpr int damageIntegrity(int remaining,int damage) {
    return damage<=0?remaining:damage>=remaining?0:remaining-damage;
}
constexpr float rollLimit=.20944f; // 12 degrees, identical hit/render transform.
constexpr int maxImpactEffects=24;
constexpr int maxActiveRemains=128;
} // namespace doom_reactive_decor
