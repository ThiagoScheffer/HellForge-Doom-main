#ifndef DOOM_DROPITEMS_VISUALS_H
#define DOOM_DROPITEMS_VISUALS_H
#include <array>
namespace doom_dropitems {
inline constexpr std::array<float,3> color(int rarity,bool accent){
    switch(rarity){case 1:return {.62f,.30f,.92f};case 2:return {1.f,.58f,.22f};case 3:return accent?std::array<float,3>{1.f,.68f,.23f}:std::array<float,3>{.88f,.12f,.22f};default:return {.70f,.75f,.76f};}
}
}
#endif
