# HELLFORGE Abyssal Monster Framework 3.1 — Living Darkness

Generated 2026-12-07 03:23:46 NZDT (Auckland).

## Baseline and scope
Apply over the user-approved Framework 3.0 Corpse Foundation (20261207-021227-NZDT), including the preceding 2.0 and combat notice patches. Compared file bytes against the two uploaded source archives plus all three overlays. This patch contains only changed/new files, under the same duct-tape-doom-main path as earlier patches. Existing nine monster asset packages are unchanged and required where applicable. Original archive code is not imported. Distribution rights remain unverified.

## Requested death changes
- ImpTrite: suppress logical frame 7 (IMHDH0); convert at native final death phase to MT_MISC71 (stock POL5A0), non-solid, non-shootable, no kill count. Deferred removal outside state-action traversal; one pile only.
- Blood Ghost: dead actor retains its identity; three-second floor-anchored compression and acid residue rendering using the existing dissolved-corpse image. AB06 stores the melt age. No actual acid damage or new hazard is applied. The original marine corpse remains intact.
- Carrionnette: remove its linked original Revenant corpse once on death, only if still dead and the expected actor. Resurrected Revenants are protected. Native actor removal handles cleanup.

## New environmental modules
| ID | Module | Rarity | HP | Default chance | Lifetime map cap | Spawn policy |
|---|---|---|---:|---:|---:|---|
| 9 | Blot | Unique | 300 | 6% | 1 | Dark accessible wall face: BODY_1, BODY_2, W102_2, WALL50_1, WALL50_2 |
| 11 | FleshWizard | Unique | 750 | 5% | 1 | Actual atmospheric night and unlit FWATER1–4 |
| 13 | SlimeWorm | Unique | 350 | 8% | 1 | NUKAGE1–3, SLIME01–08, MUD/MUD1–3 |
| 14 | SmallRat | Rare | 15 | 15% | 4 | Eligible dark marine/monster corpse, player proximity |

Environmental spawn eligibility: geometry discovered once, limited to 256 candidates per profile. Validate actual texture/flat, accessible side, floor and ceiling clearance, collision before spawning. At most eight cached candidates per profile each second. One environmental roll recorded even on failure, no repeated rerolls. Dark sites fail closed if renderer lighting data is absent, disabled, stale or rebuilding. Local sector light <=80, sampled baked light <=.08, active light contribution <=.025 and daytime direct sun visibility <=.01. Uses most recent renderer snapshot, not perfect omniscient or render-independent illumination; full GPU runtime behavior is unverified. Strictly named water/mud floors only; custom names require policy additions. No player-position proximity restriction for the three environmental site modules. Spawn emergence is cosmetic and action-gated for one second; actor starts at a validated destination, not inside a wall. Blot uses the nonempty silhouette rather than transparent eye rotations.

## Combat and support
- Blot: native ground pursuit and 20 HP melee. Doubles native movement speed for eligible nearby monsters within 384 units (excludes rat, worm and self). Refresh approximately twice per second. Grace cache lasts two seconds after last refresh; immediate source-death invalidation. Bounded 512-entry sorted cache and binary lookup; no stacking. Grace is derived runtime state and not serialized; after loading, targets are refreshed on the next pulse.
- FleshWizard: native ranged attack, neutral gray body-light enhancement. Selects up to four nearest eligible monsters within 512 units among bounded spatial candidates. Double direct attack damage once; periodic effects, acid environmental damage, oil/lava/hellfire and unrelated damage excluded. Source death immediately disables empowerment; target set rebuilt after loading. Sprite glow is not a new world-emitting dynamic light.
- SlimeWorm: native independent targeting of visible players and monsters, 15 HP acid bite and three native acid projectiles. Nearby edible original monster corpses (not protected/reserved bodies, player, bosses or acid corpses) selected within 192 units; one corpse at a time, suction within 96 units through existing collision-aware movement; two seconds at close range to consume; +25 HP capped. Feeding only uses native corpse eligibility and path checks; no new corpse physics engine. Acid damage follows native acid path, no new poison-over-time or corrosive puddle mechanic. Native infighting and visibility still apply.
- SmallRat: small collision footprint, corpse targeting and nibbling (non-consuming), defensive bite and retreat via native callbacks. No default player pursuit. Per-corpse stable roll uses map spawnpoint when available; active/previously used anchor reserved. Maximum four lifetime encounters. No separate scavenger AI animation assets.
- Azazel: existing white/native HEADSHOT missiles steer toward their original tracer, up to three degrees per tic with limited vertical adjustment; uses the existing 32-projectile budget, no new trail actors. Native momentum/angle/tracer save data and AB05 records retained. Night-only portal option (default off) rejects daytime and cancels pending portal at dawn. Explosion-resistance toggle (default off) uses existing native explosive immunity path and null-safe deflection. Both options read current settings, not new per-save snapshots.

## Compatibility and fallback
AB01–AB06 layouts unchanged; new instance state fits existing explicit IDs and delay fields. Existing active and spent records preserved; missing-package modules removed using deferred cleanup. Support aura caches rebuilt after save/load. Existing single-player, demo and LAN compatibility policy retained. Registry now marks all nine packages implemented, provided assets validate. No assets or shaders changed. F4 Monster Modules adds enable/chance for the four creatures, Azazel options. Force arguments: -forceblot, -forcefleshwizard, -forceslimeworm, -forcesmallrat; respect asset, geometry and darkness eligibility. No new launcher changes.

## Verified
Executed `sh tests/run_abyssal_modules_test.sh` (optimized GCC and UBSan fixture, 1,488 presentation entries, all nine asset archive checks) and `sh tests/run_combat_notice_names_test.sh` (optimized and UBSan). All passed. New fixture exercises missing/invalid shade rejection, daylight Wizard rejection, exact site categories, spawn cap, aura caps and expiration, source-death invalidation, feeding and acid dispatch, rat save/fallback, all three deaths, Azazel night cancellation and bounded steering with tracer removal. C syntax checks passed for p_mobj.c, p_enemy.c, p_inter.c, p_map.c; C++ syntax passed p_weakpoints.cpp. Fixture uses adapters for BSP/collision, blockmap, lighting and damage, not full gameplay. Renderer syntax attempts for scene.cpp and geometry.cpp blocked by missing SDL3/SDL.h. Full Windows/MSVC, Vulkan, audio, real map traversal, complete save/load and F4 persistence remain unverified locally. No FPS claims.

## Outstanding scope (not a complete acceptance of every 3.0 ability)
- Carrionnette dedicated leap controller remains unimplemented.
- Azazel persistent ground-fire hazard remains unimplemented.
- Legacy Abaddon/Azazel record architecture has not been consolidated into the new instance controller. Existing five legacy controllers retained.
- SlimeWorm pulls one corpse at a time, not two; rat nibbles without removing corpses; gray glow is sprite illumination, not a physical light. No extra puddle damage.
- Exact real-world light admission, appearance and effect balancing need local acceptance. Tests do not establish perfect rendering or all monster movement behavior.
- No redistribution clearance or launcher bundle automation provided.

## Local acceptance
1. Apply on the approved baseline and rebuild with Build-Hellforge-V2.bat; no shader recompilation.
2. Confirm the three death fixes, save during Blood Ghost melt and after ImpTrite death, resurrect a linked Revenant before Carrionnette dies.
3. Set forced module arguments, test Blot on a listed wall in a dark room and bright equivalent; test sunlight disabled and missing packages. For FleshWizard, enable atmospheric night, sun and baked lights, use unlit FWATER pool; daytime/lit pools must reject. Check gray sprite and cap four nearby targets, damage and source removal. Test SlimeWorm on actual slime/mud vs SLIME09–16; watch movement, acid and corpse pull/consumption without crossing barriers. Test SmallRat around dark corpses and no repeated spawning. Save/reload each module, then remove its archive to verify fallback.
4. Test Azazel's seeking shots, night-only and explosion-resistance options, default unchanged portal restrictions. Test large and custom maps and normal gameplay without the modules.

## Changed files
- `linuxdoom-1.10/p_abyssal.h`
- `linuxdoom-1.10/p_abyssal.inc`
- `linuxdoom-1.10/p_abyssal_bloody.inc`
- `linuxdoom-1.10/p_abyssal_environment.inc`
- `linuxdoom-1.10/p_abyssal_living.inc`
- `linuxdoom-1.10/p_abyssal_modules.inc`
- `linuxdoom-1.10/p_enemy.c`
- `linuxdoom-1.10/p_inter.c`
- `linuxdoom-1.10/p_map.c`
- `linuxdoom-1.10/p_weakpoints.cpp`
- `monsters/registry.h`
- `platform/scene3d.h`
- `platform/scene3d/geometry.cpp`
- `platform/scene3d/scene.cpp`
- `platform/settings_panel.cpp`
- `tests/abyssal_modules_test.c`
- `tests/run_abyssal_modules_test.sh`
