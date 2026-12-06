# Monsters, physical bodies and reactive world

[Documentation index](../README.md) · [Project README](../../README.md)

**Evidence:** current uploaded source observations and historical implementation reports. Source inspection is not runtime verification.

## Monster AI

HELLFORGE's documented survival AI includes injuries, feeding, retreat, pursuit, retaliation and encounter randomization. Enhanced invisibility changes idle acquisition when the player has the power. Flashlight awareness and Imp avoidance are optional rules. Monster Patrols adds native idle patrol behavior: `P_PatrolIdle`, awareness and retirement call sites are present, and the system resets during map setup. The patrol report describes eligibility, navigation and local acceptance requirements.

Smart AI exposes optional sight range, adaptive distant sight processing and large-map attack groups. These can change when monsters notice the player or attack; they are not exact-equivalence performance optimizations. The settings describe a regional distant attack admission policy for maps above 1,000 original monsters, with close encounters, special monsters and retaliation exemptions. Patched monster definitions and unsupported sessions are restricted. See the PRD for limitations.

## Physical world

The historical README documents Kinetic Horror, physical sprite ragdolls, wounds, recognizable giblets, corpse decomposition, species-aware effects, corrosive and incendiary barrels, breakable geometry, reactive decorations and environmental corpse reactions. Visual ragdoll poses do not necessarily coincide with gameplay actors. Resource limits and supported sprite artwork matter.

Reactive Organic Decorations 2.0 extends decoration damage and organic remains. The current F4 feeding control requires accelerated rendering, reactive decorations, destructible organic decorations and monster feeding; eligible injured Cacodemons and Pinkies can consume verified settled remains, subject to recovery limits. This is an optional gameplay interaction, separate from cosmetic debris.

## Source inspection

`linuxdoom-1.10/p_enemy.c`, `p_patrol.inc`, `p_smartai.inc`, `p_inter.c`, `p_setup.c`; `platform/settings_panel.cpp`, `platform/scene3d/reactive_decorations.cpp`, `ragdoll.cpp`, `decoration_ambience.cpp`, `environment_reactions.inc`. Native patrol and Smart AI include/call sites and the organic feeding menu dependency checked. Historical systems are described from the supplied previous README and reports, not newly runtime-certified.

## Implementation reports and further reading

- [Monster Patrols](../PRD_Monster_Patrols.md)
- [Smart AI](../PRD_Smart_AI.md)
- [Reactive Organic Decorations 2.0](../PRD_Reactive_Organic_Decorations_2.0.md)
- [changes/REACTIVE-DECORATIONS-1](../changes/REACTIVE-DECORATIONS-1.md)
- [changes/MONSTER-SURVIVAL-AI](../changes/MONSTER-SURVIVAL-AI.md)
- [changes/SURVIVAL-ESCAPE-AND-FRENZY-RETALIATION](../changes/SURVIVAL-ESCAPE-AND-FRENZY-RETALIATION.md)
- [changes/ENCOUNTER-DIRECTOR](../changes/ENCOUNTER-DIRECTOR.md)
- [changes/FLASHLIGHT-MONSTER-AWARENESS](../changes/FLASHLIGHT-MONSTER-AWARENESS.md)
- [changes/IMP-FIREBALL-AVOIDANCE](../changes/IMP-FIREBALL-AVOIDANCE.md)
- [changes/EYE-INJURIES](../changes/EYE-INJURIES.md)
- [changes/ENVIRONMENTAL-CORPSE-REACTIONS](../changes/ENVIRONMENTAL-CORPSE-REACTIONS.md)
- [changes/CORROSIVE BARRELS FINAL REPORT](../changes/CORROSIVE_BARRELS_FINAL_REPORT.md)
- [changes/INCENDIARY BARRELS DESIGN](../changes/INCENDIARY_BARRELS_DESIGN.md)
- [physical-bodies-validation](../physical-bodies-validation.md)
- [kinetic-horror-3-validation](../kinetic-horror-3-validation.md)
- [advanced-gore-2-validation](../advanced-gore-2-validation.md)

[Previous detailed README](../README-history-2026-12-02.md) — historical feature catalog, benchmarks, and limitations.
