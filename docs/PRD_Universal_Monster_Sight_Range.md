# PRD — Universal Monster Sight Range (UMSR)

**Status:** Implemented; focused native C tests passed; full Windows gameplay acceptance pending.  
**Date:** 2026-12-07 03:43:30 NZDT (+1300), Pacific/Auckland  
**Source baseline:** User-uploaded updated `duct-tape-doom-main.zip` and `platform.zip` (the latter mapped to repository `platform/`). No remote implementation source used.  
**Commit:** `Apply sight range to all combat monster visual acquisition`

## Problem and objective

The old `smartSightType()` whitelist limited the range option to 11 of the 18 stock combat types. The `deferred` argument additionally gated the range in `P_LookForPlayersImpl`, so public target reacquisition did not respect it. Ambush sound-assisted LOS and witnessed stealth attacks bypassed the range. In large maps these paths can unnecessarily invoke classic LOS or the solid geometry ray workload. The approved feature is an independent, optional **new visual player acquisition** range gate, not a global LOS restriction or an active attack-distance limit.

## Requirements and behavior

- Preserve setting key `monster_sight_range`, numeric values and defaults: Off=0, Short=1 (512 MU), Medium=2 (1024 MU), Long=3 (2048 MU), Extended=4 (4096 MU). Invalid values normalize to Off as before. No settings migration or new persisted fields.
- Use exact horizontal squared distance in existing fixed-point units. Radius boundary is inclusive; height is deliberately ignored. The existing axis bounds prevent signed overflow before squaring.
- All 18 stock combat monsters, including Baron, Mancubus, Arachnotron, Arch-vile, Pain Elemental, Cyberdemon, Spider Mastermind, and Lost Soul, receive the same range gate. Use live actor capabilities (nonplayer, positive health, shootable, valid info and see state, not corpse/missile), not MF_COUNTKILL or a species whitelist. Native variants using ordinary visual acquisition inherit the policy.
- Explicit progression exemptions: MT_BOSSSPIT, MT_BOSSBRAIN, MT_BOSSTARGET, MT_KEEN. The Icon of Sin activation controller must not stall map progression.
- Restrict ordinary idle and patrol player visual detection, public visual target search (including spawned monsters and reacquisition), flashlight awareness, ambush sound-assisted sight, witnessed stealth attacks, and new player targets in the Slimeworm's specialized visual scan.
- Keep ordinary hearing, damage retaliation, existing target pursuit, attacks/refire, monster infighting, special ability targeting, scripted summons and progression unchanged. Slimeworm's own scan radius and pursuit of its existing target are unchanged. The feature is not an absolute aggression radius.
- Preserve the existing compatibility guard for DeHackEd actor/state/pointer patches, Arcade, multiplayer/LAN/deathmatch, demo playback/recording. This limitation is deliberate per approved initial scope; do not silently enable patched definitions. Future independent DeHackEd support requires a separate compatibility review.
- Keep original adaptive sight whitelist and attack-group eligibility/quotas. Public reacquisition, ambush sight, witnessed attacks and Slimeworm visual search receive range-only gating; do not enroll them in the idle scheduler or attack-group policy.
- Avoid geometry and flashlight work for out-of-range candidates. Never store a range rejection as a negative geometric ray result. The existing idle-search memoization keys include actor/player positions and settings configuration already calls `P_SwarmWorldChanged()` to invalidate old search results. Adaptive/group deferrals still mark their existing deferred flag; exact range rejections do not.

## Implementation and dependencies

| Path | Change |
| --- | --- |
| `linuxdoom-1.10/p_smartai.inc` | Add `P_SmartAIVisualRange()` capability gate, reuse `smartWithin()`, increment existing `rangeRejected` counter; rename adaptive whitelist to `smartAdaptiveSightType()` and run range before independent optional scheduling. |
| `linuxdoom-1.10/p_local.h` | Declare the range-only public gate so the Abyssal acquisition code can share it. No struct changes. |
| `linuxdoom-1.10/p_enemy.c` | Apply the gate on public target search even without deferred bookkeeping; gate ambush LOS before target assignment or negative LOS record; gate witnessed stealth acquisition. Existing flashlight/patrol paths inherit through `smartVisual`/`P_LookAction`. |
| `linuxdoom-1.10/p_abyssal_environment.inc` | Gate only new player targets in `ldWormTarget()` before LOS; existing targets and nonplayer prey retain prior behavior. |
| `platform/settings_panel.cpp` | Update tooltip to explain universal combat coverage, performance intent, hearing/retaliation/pursuit exceptions and compatibility guards. |
| `tests/monster_sight_range_test.py` | Standalone focused C test driver compiling actual selected acquisition function bodies, real stock actor metadata and the live Smart AI include against mocked LOS/wake/world dependencies. |
| `PRD_Universal_Monster_Sight_Range.md` | This document. |

Dependencies inspected: `p_swarm.c/.h` (idle cache epoch, positions and counters), `p_gameplay_effects.h` (compatibility), `d_deh.c` (patched-definition flag), `p_patrol.inc` (shared look action), `info.c/.h` (actor metadata), `p_abyssal*.inc` (specialized/forced targeting), `p_weakpoints.cpp` (special ability targets), `p_enemy.c` (Icon of Sin spawned monster initial search, active chase), `platform/scene3d/scene.cpp` and `platform/scene3d.h` (existing settings wiring). No change to classic `P_CheckSight`, solid `SV_Sight`, SRQ3, save schema, RNG, renderer or geometry cache.

## Evidence and limitations

**Source verified:** previous whitelist, missing public-search range, ambush/stealth bypasses, Slimeworm specialized visual acquisition, existing compatibility guard, setting application, and all modified functions.  
**Documentation:** authoritative GitHub main `README.md` could not be retrieved; no other README used.  
**Hypothesis:** reducing geometric LOS work will reduce CPU frame time on large maps; actual savings depend on player position, alert state, hearing, forced targeting, map geometry, other AI systems and rendering. No full-game FPS prediction is claimed.

## Verification performed

- GCC native C compilation of complete `p_enemy.c` and `p_mobj.c` translation units, with `DOOM_PORTABLE`, with and without each of `DOOM_MONSTER_PROFILING` and `DOOM_MONSTER_BENCHMARK`: all six compilations passed.
- Focused test driver (normal and ASan+UBSan): passed. Uses actual `info.c` stock mobjinfo table, the current `p_smartai.inc`, and extracted actual functions from `p_enemy.c` and `p_abyssal_environment.inc`. Mocked world LOS counts verify no LOS calls for distant visual candidates in either classic/solid mode branch. This is not a full game simulation.
- Tests cover all 18 species, all four radii, inclusive boundary and one fixed-point increment outside, negative coordinates, diagonal boundary, vertical independence, extreme fixed-point coordinate rejection, Off, invalid setting, non-countkill variant, progression exemptions, public target search, ordinary visual wake, flashlight, ambush hearing/LOS, ordinary hearing, stealth witnesses, patrol wrapper, false LOS reuse, range changes, compatibility guard and independent scheduling/attack-group policy. Specialized Slimeworm path and forced Abyssal target behavior checked. Active combat/retaliation implementation is unchanged, not simulated by this test harness.
- Static WAD analysis of previously uploaded `oku2v31.wad`, MAP01 THINGS, medium-skill non-multiplayer combat placements: 23,216 total. Across all 27 type-1 player start placements, Short excludes 23,212–23,216 placements by distance alone; 2,889–2,893 of those are from newly covered species. Placement analysis is not a count of actual runtime LOS queries or FPS. It does not account for sound wakes, progression, actor state, encounter streaming or movement.
- Full Windows engine linking, SDL settings UI build, actual classic/solid map gameplay, save/reload and full FPS acceptance are pending: the uploaded source snapshots omit the complete repository build root and local native dependencies. The UI change is a string literal only.

## Run and acceptance

From local repository root, run `python tests/monster_sight_range_test.py` with GCC or Clang in PATH (or `CC` set). Use `--sanitize` on a compiler/runtime supporting ASan+UBSan. The driver extracts current source bodies into a temporary file; if the source structure changes substantially, update extraction anchors, not the expected behavior. No commercial IWAD is necessary for this test. It is not registered into the engine build.

1. Extract only the seven delivered files over the updated repository; retain all other existing source, including the previously accepted SRQ3 patch. Build using the normal VS Code workflow.
2. Run `oku2v31.wad` MAP01 with `-solidmaps`. Disable Adaptive Sight Processing and Large-map Attack Groups for the first isolated comparison. Set Monster Sight Range=Short. Repeat with Off, identical WAD, skill, position, and settings.
3. Enable Performance Tracer (Detailed) and Swarm diagnostics if desired. Compare `SMART AI ... range rejects`, solid sight call/time counters, AI time, frame pacing and responsive movement. The range-reject counter counts rejected candidate attempts, not unique monsters or exact saved rays.
4. Test boss and common monster outside/inside each radius, with clear and blocked LOS; in an ambush encounter verify that out-of-range sound does not cause visual acquisition, while ordinary nonambush hearing and retaliation still work. Ensure active pursuit continues when a previously acquired target exits the radius. Test MAP30 controller activation and spawned monster acquisition. Test settings changes during play, Off, save/reload, and compatibility guards.
5. Accept only if no unintended activation/target loss is observed and performance improves for the intended workload. If monsters wake beyond the radius, determine whether hearing, retaliation, existing pursuit, special scripted targeting or a compatibility guard caused it before diagnosing a bypass.

## Rollback

Restore the five modified source files from the uploaded baseline or revert the corresponding commit; remove the two newly created files. No config or save migration is required. Off also restores native unrestricted visual acquisition (the other Smart AI settings remain independent).
