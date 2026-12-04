# HELLFORGE — Infernal Particle FX 1.2: Thermal Impacts

## Scope and baseline
Root-relative incremental patch for Infernal Particle FX 1.1. Reconstructed from the latest supplied linuxdoom-1.10.zip and platform.zip and the delivered Fluid Ammunition 2.0, Infernal FX 1.0 and 1.1 patches. No later local changes were available. Back up or merge locally edited files before extraction.

## Gameplay
- Five native Hellfire traces remain; range 192 -> 384 horizontal map units; base damage 200 -> 320. Damage remains hitscan and deduplicated per victim per discharge. Existing susceptibility multipliers, two-shell consumption, temporary blindness and burn refresh rules are preserved.
- Burn damage tiers 0/5/12/22/25 -> 0/8/20/36/40 per one-second tick. Default duration remains five seconds. A stock 600 HP Mancubus receives 320 direct damage per confirmed discharge and 36 per burn tick (180 over an uninterrupted five seconds). Two confirmed full-effect discharges suffice, even without burn. Misses, custom monster health and other gameplay modifiers can change the result.
- FA02 validation accepts the new maximum burn damage 40; existing lower-value saved statuses remain valid, and stored active damage is not retroactively rescaled. No save layout changes.
- Hellfire-specific damage bypasses the severe health-loss blood burst as well as the existing ordinary pellet wound path. Native pain/death, kill accounting, normal blood effects for other attacks and prior wounds remain intact.

## Presentation
- Supported original linedef wall contacts route to the existing Mancubus MT_FATSHOT thermal-wall-melt profile, including clipped molten marks, drips, cooling and local flash. Honor the existing Thermal Wall Impacts and Hellfire visual switches. Avoid duplicate conventional bullet marks when thermal handling succeeds. No additional gameplay wall destruction beyond existing native policy.
- Confirmed monster damage records a local body mark attached to the sprite. The DECAL shader samples the existing sprite coverage and draws a hot irregular patch that cools into charcoal over twelve seconds. Additive hot overlay and short local flash supply impact emphasis; the existing Infernal particle system supplies contact flames and smoke. Retain thermal charred material after burning while its native status record survives. Body marks are cosmetic and not serialized. Native death sprites and existing gore may still contain blood. Unsupported voxel, ragdoll, or edited geometry paths retain their existing fallback; this is not actual melting geometry or a new full volumetric system.
- Bounded body records: 48, one per actor, 12,288 extra overlay vertices per frame, 4,096 source vertices per mark. Reuse existing wall, light, particle and heat budgets. No new texture, vertex layout, uniform or full-screen pass. Clear body records on level reset and actor removal/revival. No additional native missile actors.
- Fireball travel visualization remains cosmetic; extends playback limit to accommodate longer native traces. Contact clouds and ignition cores use existing particle capacity. Trail and vapor density settings influence Fireballs mode.

## Factory defaults
Fireballs (style 2), flame density 40, turbulence 45, smoke density 20, thermal emission 40. Existing saved preferences are preserved: reset these settings or change them manually in F4. Existing feature enable switches remain authoritative.

## Installation and acceptance
Extract into repository root at 1.1, regenerate embedded shaders (shadow.frag and vertex_modes.h changed), clean build. Run `python tests/validate_infernal_fx.py --ubsan --mesa` in a suitable Linux/GCC/Mesa environment. The included log records focused native/renderer fixtures and actual adapted DECAL shader execution. Tests use isolated services and are not full game execution.

In game, enable Hellfire and Thermal Wall Impacts. Confirm defaults (or manually reset), test two confirmed shots on a stock full-health Mancubus, five traces and 384-unit range, direct and burning damage, normal SSG and slug, FA02 save/load during burn, supported wall impact melt and cooling, sprite body overlay with no new ballistic wound marks, door and open-sector contacts, normal Mancubus impacts, other weapon blood effects, and all four visual styles. Test with SOLID, voxel monsters, weather and various custom WADs; measure performance on hardware.

## Limitations
Full SDL3 renderer build, generated embedded shaders, IWAD/PK3 assets and external map-world headers are unavailable in this environment. Native executable, live SOLID geometry, exact artwork, end-to-end save migration and hardware performance are not verified. Edited mesh surfaces, unsupported wall spans and non-sprite monsters can use existing fallback impacts instead of the new molten mark. Body overlay is not a separate optical-extraction pass. The body mark is cosmetic; thermal gameplay is independent of visual settings. Older clients may reject newer saved burn records above the old 25 limit.
