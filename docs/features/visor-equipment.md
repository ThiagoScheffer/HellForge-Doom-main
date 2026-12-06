# Visor, equipment, HUD and controls

[Documentation index](../README.md) · [Project README](../../README.md)

**Evidence:** current uploaded source observations and historical implementation reports. Source inspection is not runtime verification.

## Unified HUD and living glass

Current HUD style choices are **Classic** and **Unified**. Classic without the immersive visor restores the original status bar according to the registry. The immersive visor uses the Unified live instruments inside the helmet. Older Modern HUD descriptions are historical; do not use them as current navigation instructions.

F4 → Visor exposes the helmet frame, independent LED intensity, peripheral curvature and glass shading, Classic/BCONT contamination artwork, dynamic blood runoff, refractive droplets, rain streaks and drying. The central aiming area is preserved by the curvature design. Quality controls limit the liquid presentation. Visor cosmetics do not themselves grant equipment or change damage.

## Modular equipment

F4 → Equipment offers the optional Stored Night Amplifier gameplay system. The registry describes PVISA0 device pickups, a 15% map-backpack MK-II chance and full recharge of an owned amplifier from backpacks. Auto, Adaptive and Classic rendering modes are exposed. MK-II spectral vision highlights bleeding monsters and biological traces in violet and Spectres in red. The health scanner has Lower center and Above ammo positions and configurable equipment/mode keys. The source has native inventory save integration; full save migration and visual acceptance are not independently verified.

## Controls and feedback

Corner peeking is available under F4 → Controls, with configurable left/right keys, collision-aware camera leaning and an altered shot origin as described in the registry. It is not just a camera cosmetic; demo and multiplayer restrictions apply. Terror Immersion exposes Off, Cinematic, Terror and Hybrid chromatic-aberration modes; Terror responds to damage and low health. Speedrun session statistics and configurable overlays remain documented in earlier reports.

## Source inspection

`platform/settings_panel.cpp`, `platform/visor_effects.h`, `platform/equipment_hud_policy.h`, `platform/screen_glass.h`, `platform/terror_immersion.h`, `platform/scene3d/scene.cpp`, `platform/scene3d/corner_peek.h`, `linuxdoom-1.10/g_game.c`. Current control declarations, scene integration references and inventory save hook inspected; not a complete input/render-path audit.

## Implementation reports and further reading

- [Immersive Visor Modular Equipment 1.0](../PRD_Immersive_Visor_Modular_Equipment_1.0.md)
- [Immersive Visor 2.0](../PRD_Immersive_Visor_2.0.md)
- [Modular Equipment 2.0 MKII Rework](../PRD_Modular_Equipment_2.0_MKII_Rework.md)
- [Modular Equipment 2.1 Lower Visor](../PRD_Modular_Equipment_2.1_Lower_Visor.md)
- [changes/SPEEDRUN-LAYOUT](../changes/SPEEDRUN-LAYOUT.md)
- [changes/HUD-BACKGROUND-OPACITY](../changes/HUD-BACKGROUND-OPACITY.md)
- [changes/F4-SETTINGS-PERSISTENCE](../changes/F4-SETTINGS-PERSISTENCE.md)

[Previous detailed README](../README-history-2026-12-02.md) — historical feature catalog, benchmarks, and limitations.
