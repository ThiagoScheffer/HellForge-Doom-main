# HELLFORGE Abyssal Monster Framework 3.0 — Living Darkness: Corpse Foundation

Timestamp: 20261207-021227-NZDT (Pacific/Auckland). **Partial implementation, not full 3.0 acceptance.**

## Baseline

Reconstructed from duct-tape-doom-main(2).zip and platform(20261206-105657).zip, then overlaid approved Abyssal Monster Framework 2.0 Foundation and Combat Notification Names 2.0.1. Apply this patch over that accepted baseline. No GitHub or launcher changes were made.

## Scope and status

All seven supplied local resource packs were inspected, separated and registered. Native controllers for Blood Ghost, Carrionnette and ImpTrite are integrated. The four environmental controllers are intentionally disabled; the attempted environmental implementation is not included because integrated lighting, buff ownership, movement and consumption validation is incomplete. The existing five built-in monsters and two external modules retain their stable IDs and behavior. No original DECORATE/ZScript gameplay code is imported.

| ID | Creature | Status | HP | Probability | Lifetime map limit |
|---:|---|---|---:|---:|---:|
| 8 | Blood Ghost | Native corpse controller | 180 | 10% per eligible map corpse | 2 |
| 9 | Blot | Staged, disabled | 300 | 6% proposed | 1 |
| 10 | Carrionnette | Native revenge controller | 250 | 8% per eligible Revenant death | 2 |
| 11 | FleshWizard | Staged, disabled | 750 | 5% proposed | 1 |
| 12 | ImpTrite | Native confirmed-gib controller | 35 | 12% per eligible Imp extreme death | 4 |
| 13 | SlimeWorm | Staged, disabled | 350 | 8% proposed | 1 |
| 14 | SmallRat | Staged, disabled | 15 | 15% proposed | 4 |

Staged values are metadata, not active encounter settings. The existing master Abyssal switch, availability gates and compatibility restrictions remain authoritative.

## Implemented behavior

- Blood Ghost: original map-placed marine corpse decorations MT_MISC62/68/69 only; within 512 units of live player, one-second delay; native floating Cacodemon host, compact collision dimensions 16x56, melee 15 and native projectile. Original corpse remains. Player corpse excluded. No additional native kill count.
- Carrionnette: original Revenant confirmed death; existing corpse encounter reservations respected; one-second delay; killer preferred when alive. Native Imp host, radius16/height64, melee 40 and native projectile. Speed target18. Leap and custom emergence visuals are not implemented.
- ImpTrite: original Imp confirmed extreme-death state (not merely damage amount); one-second delay; native melee demon host, radius20/height24, speed target14; 6 HP native acid damage per bite, no extra DOT. Native acid rules remain in force.
- Native placement probe and revalidation, independent seeded RNG, 16 explicit instance records shared by new controllers, 32 shared custom-projectile slots retained. Per-corpse reservation and map caps prevent duplicate encounters. Additional spawned monsters do not modify original map kill count.
- AB06 variable records and projectile references, AB05 compatibility retained. Missing asset restoration schedules new actors and their associated unavailable module projectiles for removal after save footer references restore, before simulation thinkers. Existing replacement fallback remains unchanged. Full native savegame pipeline needs local gameplay verification.
- Three new enabled/chance setting pairs exposed in F4. Force flags: -forcebloodghost, -forcecarrionnette, -forceimptrite. They set chance 100 only when module enabled; original eligible anchors, asset and placement conditions remain required. Settings affect future maps. Four staged modules have no runtime F4 controls in this delivery.
- Registry names integrate with the previously approved combat notice naming path. Native host health thresholds are not changed by this delivery.

## Resources and provenance

Seven new archives: 347 sprite resources, 39 logical sound definitions and 960 mapped directional frame entries. Combined nine packages: 526 sprites, 47 sound definitions, 1,488 mapped frame/rotation entries. FleshWizard source PWAD inspected; original teleportation code excluded; approved gray nocturnal water caster and empowerment remain outstanding. Six authored transparent one-pixel Blot frames had no grAb; a neutral offset chunk was added without changing their pixels. Credits and SHA-256 retained for each new archive. Public distribution permissions are not established, especially third-party sound assets; packages are local development only. Asset preparation tool included.

## Outstanding approved work

- Blot: exact five wall textures, validated dark/no-sun wall emergence, collision-aware path, 2x movement aura and cleanup.
- FleshWizard: night + unlit water eligibility, gray glow, up to four 2x damage targets and source-owned buff lifecycle.
- SlimeWorm: mud/slime classification, independent aggression, acid ranged attack, collision-aware corpse suction and consumption.
- SmallRat: dark/no-sun corpse feeding, scavenging, defensive behavior.
- Carrionnette leap, dedicated manifestation visuals, full controller modularization, remaining Azazel seeking, ground fire, nighttime and explosion-resistance settings. The old two-module controller is still retained alongside the new pool. No full 3.0 completion claim.
- Existing five original creature module migration, advanced custom anatomy, complete launcher bundling and settings catalogue parity remain unverified or unimplemented. No renderer or audio runtime benchmark.

## Verification performed

- `sh tests/run_abyssal_modules_test.sh`: PASS optimized native 2.0 and 3.0 corpse fixture; PASS UBSan; PASS C++ presentation 1488 entries; PASS asset archive checks for all nine, including staged gates, CRC/offsets and SHA256.
- `sh tests/run_combat_notice_names_test.sh`: PASS optimized and UBSan.
- `cc -std=gnu11 -fsyntax-only -Ilinuxdoom-1.10 -Iplatform linuxdoom-1.10/p_mobj.c linuxdoom-1.10/p_inter.c linuxdoom-1.10/p_enemy.c linuxdoom-1.10/p_tick.c`: PASS.
- `c++ -std=c++17 -fsyntax-only -Ilinuxdoom-1.10 -Iplatform platform/mod_soundbank.cpp`: PASS.
- Fixture verifies legacy encounter constraints, spawn/corpse reservations, proximity, native acid call, placement rejection, cap, AB06 round-trip and deferred missing-package cleanup. Fixtures stub surrounding engine functions; not full gameplay or Windows validation. Full MSVC/Vulkan/SDL3 build, asset decoding/audio playback, real map behavior and save/load remain pending due to incomplete parent build tree and dependencies. No shader edits.

## Local acceptance

Apply patch to accepted 2.0.1 source, preserving directory paths. Run Build-Hellforge-V2.bat. Keep module assets under monsters/ next to weapons/ (resource root or -monsters-root parent). Enable master and desired new creature, use force flags on maps with matching eligible corpse/death. Verify original corpse remains for Blood Ghost; Carrionnette follows killer; ImpTrite only appears after a confirmed gib. Test normal deaths, blocked locations, missing package before startup, active save/load and missing package on load. Four staged modules must remain unavailable. Do not flip the registry implementation gate manually.

## Changed files (53, including this report)

- `linuxdoom-1.10/p_abyssal.h`
- `linuxdoom-1.10/p_abyssal.inc`
- `linuxdoom-1.10/p_abyssal_bloody.inc`
- `linuxdoom-1.10/p_abyssal_living.inc`
- `linuxdoom-1.10/p_abyssal_modules.inc`
- `linuxdoom-1.10/p_enemy.c`
- `linuxdoom-1.10/p_feeding.inc`
- `linuxdoom-1.10/p_inter.c`
- `linuxdoom-1.10/p_tick.c`
- `monsters/PACKAGING.md`
- `monsters/blood_ghost/ASSET_SHA256.txt`
- `monsters/blood_ghost/CREDITS.md`
- `monsters/blood_ghost/assets.pk3`
- `monsters/blood_ghost/definition.h`
- `monsters/blot/ASSET_SHA256.txt`
- `monsters/blot/CREDITS.md`
- `monsters/blot/assets.pk3`
- `monsters/blot/definition.h`
- `monsters/carrionnette/ASSET_SHA256.txt`
- `monsters/carrionnette/CREDITS.md`
- `monsters/carrionnette/assets.pk3`
- `monsters/carrionnette/definition.h`
- `monsters/fleshwizard/ASSET_SHA256.txt`
- `monsters/fleshwizard/CREDITS.md`
- `monsters/fleshwizard/assets.pk3`
- `monsters/fleshwizard/definition.h`
- `monsters/imptrite/ASSET_SHA256.txt`
- `monsters/imptrite/CREDITS.md`
- `monsters/imptrite/assets.pk3`
- `monsters/imptrite/definition.h`
- `monsters/monster_definition.h`
- `monsters/presentation.h`
- `monsters/registry.h`
- `monsters/slimeworm/ASSET_SHA256.txt`
- `monsters/slimeworm/CREDITS.md`
- `monsters/slimeworm/assets.pk3`
- `monsters/slimeworm/definition.h`
- `monsters/smallrat/ASSET_SHA256.txt`
- `monsters/smallrat/CREDITS.md`
- `monsters/smallrat/assets.pk3`
- `monsters/smallrat/definition.h`
- `platform/i_sdl_sound.c`
- `platform/mod_soundbank.cpp`
- `platform/scene3d/geometry.cpp`
- `platform/scene3d/monster_modules.inc`
- `platform/scene3d/scene.cpp`
- `platform/scene3d.h`
- `platform/settings_panel.cpp`
- `tests/abyssal_assets_test.py`
- `tests/abyssal_modules_test.c`
- `tests/abyssal_presentation_test.cpp`
- `tools/prepare_living_darkness_assets.py`
- `docs/changes/HELLFORGE-Abyssal-Monster-Framework-3.0-Corpse-Foundation-20261207-021227-NZDT-PRD.md`
