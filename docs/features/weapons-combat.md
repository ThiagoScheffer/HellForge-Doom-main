# Weapons and combat

[Documentation index](../README.md) · [Project README](../../README.md)

**Evidence:** current uploaded source observations and historical implementation reports. Source inspection is not runtime verification.

## Weapon Categories Framework

The native registry contains seven modules: M16, Bolt Rifle, AK47 Assault Rifle, Dual Berettas, UAC Sniper Rifle, Arcwire and Nullpoint. They are optional in single-player Doom and reuse native weapon categories and ammunition. Individual modules, alternative map pickup probability and the independent Dual Berettas backpack bonus are exposed in **F4 → Weapon Categories**. The menu describes stable map-pickup conversion and unchanged stock monster drops. The retired Cranium Shaker module ID must not be reused.

Native pickup, selection, map lifecycle and save/load hooks are present. The original weapon remains part of the category framework; module acquisition and availability are not equivalent to replacing every stock weapon. See the historical framework reports and the current registry for individual restrictions. The older expansion report is not a complete description of subsequent module additions.

## Fluid Weapons

The current **Fluid Weapons → Fluid Ammunition** registry includes Slug and Hellfire reserves, alternate ammunition selection and backpack/shell-box bonuses. Hellfire (Dragon's Breath) is fictional thermal ammunition for the Super Shotgun in Doom II. Optional burning, temporary thermal blindness, charred presentation, steam in rain and colored HUD indicators are exposed. It changes gameplay when enabled.

Infernal Particle FX offers Classic, Cinematic, Fireballs and Hybrid presentations. The miniature fireballs are cosmetic, not independently damaging projectiles; the registry explicitly preserves hitscan damage. Thermal wall impacts are cosmetic. Fluid Plasma's documented Ion/Thermal charge profiles and associated audio/visual presentation remain covered in the earlier reports. Use F4 Find for the current settings rather than relying on historical menu paths.

## Combat feedback

Kinetic Combat Feedback exposes render-only camera kick, stronger living hit flinches and positional material-aware audio. The registry explicitly separates these from damage and simulation. Critical parts, weak points, elemental damage and injury effects have separate gameplay policies.

## Source inspection

`weapons/registry.h` and seven module `definition.h` files; `linuxdoom-1.10/p_weapon_categories.inc`, `p_ammunition.cpp`, `p_hellfire.inc`, `p_fluid_plasma.cpp`, `p_inter.c`, `p_user.c`, `g_game.c`; `platform/settings_panel.cpp`, `platform/scene3d/weapon_categories.inc`, `infernal_fx.inc` and `hellfire_impacts.inc`. Registry and native integration call sites checked; detailed per-module behavior and complete build compatibility remain outside this documentation audit.

## Implementation reports and further reading

- [Weapon Categories 1.0 M16](../PRD_Weapon_Categories_1.0_M16.md)
- [Weapon Categories 1.1 Independent Pickups](../PRD_Weapon_Categories_1.1_Independent_Pickups.md)
- [Weapon Categories 1.2 1.3 Bolt Rifle Cranium Shaker](../PRD_Weapon_Categories_1.2_1.3_Bolt_Rifle_Cranium_Shaker.md)
- [Weapon Categories 1.4 Cranium Removal](../PRD_Weapon_Categories_1.4_Cranium_Removal.md)
- [changes/WEAPON-CATEGORIES-EXPANSION-1.0](../changes/WEAPON-CATEGORIES-EXPANSION-1.0.md)
- [changes/Fluid-Ammunition-1.0](../changes/Fluid-Ammunition-1.0.md)
- [Fluid Ammunition 2.0 Dragons Breath](../PRD_Fluid_Ammunition_2.0_Dragons_Breath.md)
- [changes/Fluid-Plasma-1.0](../changes/Fluid-Plasma-1.0.md)
- [Infernal Particle FX 1.0 Dragons Breath](../PRD_Infernal_Particle_FX_1.0_Dragons_Breath.md)
- [Infernal Particle FX 1.1 Micro Fireballs](../PRD_Infernal_Particle_FX_1.1_Micro_Fireballs.md)
- [Infernal Particle FX 1.2 Thermal Impacts](../PRD_Infernal_Particle_FX_1.2_Thermal_Impacts.md)
- [Kinetic Combat Feedback 1.0](../PRD_Kinetic_Combat_Feedback_1.0.md)
- [changes/CRITICAL-PARTS](../changes/CRITICAL-PARTS.md)
- [changes/ELEMENTAL-DAMAGE-2](../changes/ELEMENTAL-DAMAGE-2.md)

[Previous detailed README](../README-history-2026-12-02.md) — historical feature catalog, benchmarks, and limitations.
