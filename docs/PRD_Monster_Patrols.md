# HELLFORGE — Monster Patrols

**Implementation record:** 2026-12-03 08:40:30 NZDT (+1300) — Pacific/Auckland  
**Status:** Implemented in supplied source; focused native checks pass. Full Windows build, real WAD playtesting and performance validation remain pending.  
**Configuration:** `monster_patrols` (0/1), default 0.  
**Suggested commit:** `Add optional bounded monster patrols`

## 1. Objective and scope

Introduce procedural, local, pre-combat guard routes that vary across new map sessions without relocating WAD-authored monster starts, requiring map edits or replacing native combat AI. Only Zombieman (MT_POSSESSED), Shotgun Guy (MT_SHOTGUY), Chaingunner (MT_CHAINGUY) and Pinky (MT_SERGEANT) may patrol. Spectres and all other types are excluded. The root Git README is the project overview; implementation was developed from the supplied linuxdoom-1.10.zip and platform.zip snapshots, not Git source. The FluidMonsters.pk3 reference does not become a runtime dependency.

## 2. Approved functional requirements

- Off by default; F4 > Monster AI > Navigation > Monster Patrols. Persist via the existing graphics.cfg registry. Arcade locks the option.
- Single-player only. No patrols on Nightmare, Arcade, LAN/multiplayer/deathmatch, or demos (recording or playback). Nightmare is blocked at map initialization and at runtime. The setting preference itself is retained across maps/modes.
- Fewer than 300 original monsters on the selected skill. Exactly 300 disables patrol for the whole level. Count original THINGS that pass the native skill/game filters, including deferred Original Monster Streaming entries, before ED_DeferOriginal. The definition matches the existing population classifier: MF_COUNTKILL or MT_SKULL. No live-count threshold or reactivation when monsters die.
- Original spawn positions remain unchanged. Only eligible living, unalerted, stable original-placement actors can begin patrol. MF_AMBUSH and original MTF_AMBUSH both exclude an actor. Additional dynamic actors without a map spawnpoint are excluded.
- Each guard pause is randomly selected from 350–700 game tics (10–20 seconds at TICRATE 35). The first pause is staggered. Route planning and the next native idle action can delay actual departure beyond the nominal timer; no time-based suppression of native awareness.
- Guarding uses native idle A_Look (so Swarm may reuse valid negative sight results). Walking uses native run sprites/cadence and native sight, sound, flashlight and invisibility rules. Witnessed attacks also recognize walking guards. Acquisition/damage retires the patrol record and native combat takes over. A retired actor does not resume patrol during the same session; respawn/removal creates a fresh lifecycle.
- Safe movement is mandatory. Do not use doors, trigger switches or cross special lines during patrol. Confined, unsafe or obstructed actors fall back to ordinary idle behavior. Hazard escape, normal combat and physical knockback keep their existing behavior independently of the patrol option.
- FluidMonsters ON and OFF use the same guarded movement path; ON uses the existing native interpolation wrapper and weakpoint-adjusted movement speed. Cancel outstanding patrol movement at interruptions and stops.
- Save normal actor position, health, combat state, target references, spawnpoint and world state using the existing format. Normalize only a serialized copy of a walking, unalerted guard to its spawn/idle state, with no pending patrol movement. No route, pause, planner, private RNG or patrol substep state is written. Loading restores the normal saved position, then eligible actors initialize new patrols after the native world restore and a fresh guard pause. Existing saved combat states are preserved. Off or excluded maps/modes never restart patrols.

## 3. Technical design and constraints

### Local navigation

The planner uses a 33 x 33 grid with 32-unit edges and a 512-unit Manhattan radius from the authored spawn. It discovers at most 320 nodes and stores at most 33 path points. A private random target guides the incremental search using Manhattan distance. Desired displacement is 96?192 units (50%), 192?320 units (35%), or 320?512 units (15%); this is displacement, not path length. If the target cannot be reached, the furthest validated endpoint at least 96 units away is retained. Two guard stops share a reversible cardinal path. Every edge is sampled in both directions with floor, headroom, dropoff, sector and line checks. If no meaningful route exists, the actor retires; a failed search that observed a living solid monster obstruction may retry once after a guard pause. Movement blocked after planning still retires immediately.

Per level, cap records at 299 and use a 512-slot fixed sidecar table. Planning is capped at four candidate edges per game tic (at most 32 patrol collision probes for route search, not counting native movement checks). No patrol-specific geometry queries during guard pauses beyond native idle behavior; full validation occurs at departure, while planning, and on actual steps. The private xorshift RNG is seeded per level with time, clock and session serial; no P_Random/M_Random calls for routes or timers. Gameplay RNG can naturally diverge once enabled because moving monsters change actual encounters. No new state IDs, no mobj_t fields and no added build translation unit. This avoids collisions with the existing extended DeHackEd state space.

### Map mechanism policy

During map setup snapshot authored nonzero linedef specials and tagged/unsafe-special sectors before P_SpawnSpecials. Reject both original and current special lines, original/current tagged or unsafe-special sectors, current sector specialdata and floordata and known native acid/lava flat families. A scoped check in P_CheckPosition/PIT_CheckLine protects route samples and every committed movement. P_TryPatrolMove uses P_TryMove but never P_Move's blocked-door fallback, rejects special-hit lists before committing and suppresses crossed-special dispatch in the patrol scope. Scope is restored on every exit. Ordinary movement uses the original code path. Lighting-only specials 1, 2, 3, 8, 12, 13 and 17 are allowed; all other full special values, including Boom extension combinations, remain excluded. Arbitrary remote switches and scripted progression cannot be proven safe from geometry alone; guards may patrol inside a large enclosed safe room without opening its door, but never use its mechanism themselves. Complex WAD and destructible/SOLID geometry require real-engine validation.

### Compatibility decisions made during implementation

- Use an included implementation file (p_patrol.inc) in the already-built p_enemy.c rather than introducing a .c file or reserving state IDs. Root build files were not supplied, and the actual DeHackEd tables allow extended state IDs. A sidecar-driven action override dispatches A_Patrol only on the native A_Chase action for a walking guard. Existing chase state IDs, info tables and save version remain untouched.
- Conservatively disable patrol for patched Thing/Frame/CodePtr definitions detected by P_SwarmDefinitionsPatched. This is an additional safety restriction beyond the approved difficulty/population rules; it avoids interpreting modified actor definitions as the stock whitelist. WADs with ordinary unmodified actor definitions need no special waypoint data.
- Use two guard stops, the lower bound of the approved 2–4 range, to minimize route planning and memory. On blockage retire instead of repeated replans; this prioritizes conservative CPU use and map integrity.
- No launcher file or root CMake modification: neither was supplied. The existing settings registry provides graphics.cfg read/write automatically; launcher catalogue parity must be handled separately in the complete local repository if required.

## 4. Source changes and dependencies

| File | Change |
| --- | --- |
| linuxdoom-1.10/p_patrol.h | C/C++-compatible patrol API and setting declaration. |
| linuxdoom-1.10/p_patrol.inc | Transient sidecars, eligibility/mode gate, population snapshot, private RNG, bounded route search, walking/pauses, retirement and save normalization. |
| linuxdoom-1.10/p_local.h | Include the shared patrol API. |
| linuxdoom-1.10/p_enemy.c | Native idle/wake/awareness and witnessed attack integration; includes patrol implementation. |
| linuxdoom-1.10/p_mobj.c | Override action only for active walking guard; actor tick/cleanup; original count before streaming. |
| linuxdoom-1.10/p_setup.c | Reset before level zone release; finalize map count and snapshot after THINGS, before special initialization. |
| linuxdoom-1.10/p_map.c | Scoped geometry policy, nonactivating probe and actual movement, protected crossing dispatch. |
| linuxdoom-1.10/p_fluid.c | Recognize A_Patrol, tag its interpolation entries, route each substep through the protected patrol step, avoid stale entries on recursive wake/arrival. |
| linuxdoom-1.10/p_inter.c | Retire patrol before native positive-damage handling. |
| linuxdoom-1.10/p_saveg.c | Normalize serialized copy before converting state/target pointers to save IDs. |
| platform/scene3d.h | New default-off setting field. |
| platform/settings_panel.cpp | F4 checkbox and warning; canonical persistence key. |
| platform/settings_panel.h | Arcade option lock. |
| platform/scene3d/scene.cpp | Apply runtime setting; extend existing live toggle test driver. |
| tests/monster_patrol_test.c | Focused native collision/Fluid/planner fixture. |
| tests/run_monster_patrol_tests.py | Standalone Linux/WSL regression runner. |

Relevant unchanged dependencies: p_pursuit.inc (navigation approach only), p_swarm.c (idle cache), p_population.inc/p_encounter.cpp (streaming count convention), info.c/info.h (native animation states), g_game.c (level setup then save restore), p_maputl.c (blockmap collision), p_spec.c/p_hazard.h (hazard classification), p_weakpoints.h/p_fluid_plasma.h (injury and stun), platform/scene3d/config.cpp (registry persistence).

## 5. Verification performed on supplied snapshot

Run from repository root in Linux/WSL (GCC, Python 3):

```sh
python3 tests/run_monster_patrol_tests.py
python3 tests/run_monster_patrol_tests.py --sanitize
```

Both passed in the supplied-source environment. The fixture includes the real p_patrol.inc, links real p_map.c, p_maputl.c, p_fluid.c and m_fixed.c, and substitutes a controlled map, native action dispatch harness and missing/unrelated game systems. Its awareness stub is not a real player-sight integration test. Assertions include type whitelist, ambush exclusion, OFF/live enable, 299/300 gate including Lost Souls, Nightmare and multiplayer/demo/Arcade/patched modes, original special line barrier even after its special is consumed, normal movement still triggering specials, tagged/moving/hazard sectors, confined geometry, bounded shared planner and no endless retries, Fluid ON/OFF outbound and reverse movement, pauses, blocked substep, target wake/retirement, damage retirement, runtime disable, save-copy normalization, restored actor with fresh sidecar, and no gameplay RNG calls in the fixture. ASan and UBSan (including leak detection) passed.

Additionally compiled p_enemy.c, p_mobj.c, p_fluid.c, p_map.c, p_setup.c, p_saveg.c and p_inter.c to GCC objects in normal and DOOM_MONSTER_PROFILING + DOOM_MONSTER_BENCHMARK builds (14 objects; pass). C++17 syntax check of the actual updated Settings/settings_panel header passed. Registry wiring and save/restore call order inspected in the supplied source. No actual Windows executable was built; SDL3 development headers, platform/audio, root build files and other dependencies are not included in the uploads. The newly added DOOM_TEST_DRIVER live-toggle check is not executed here.

## 6. Local acceptance checklist (pending)

1. Merge the ZIP from the repository root, preserving paths. Review git diff; ensure no newer local changes were overwritten. Build the project's actual Windows x64 configuration with VSCode using its existing build workflow, including DOOM_TEST_DRIVER if available. Confirm F4 shows the toggle, default OFF, config survives restart and no effect on Nightmare/Arcade/LAN/demos.
2. Run actual WAD fixtures on selected skill with 299 vs 300 total original monsters (including streaming and Lost Souls). Verify counts do not change after kills. Test a stock map and several Boom maps. Observe initial authored positions, independent 10–20 s timer values, endpoint pauses, eligible types, ambush and confined actors.
3. Verify player sight, sound, flashlight, invisibility and retaliation take over native combat; no patrol after damage/wake. Verify normal combat can still use doors and specials as before. Test closed doors, walkover triggers, teleport lines, tagged lifts, stairs/dropoffs, destructible/SOLID geometry and dynamic obstructions with Fluid ON and OFF; confirm no patrol special activation.
4. Save during a walk and during combat, reload with setting ON and OFF, restart level, transition levels, use non-Nightmare respawn if configured. Check save position/health/target preservation, original spawnpoint and no stale substeps/sidecars. Repeat with Encounter Director/Original Monster Streaming, Advanced Tactics, Aggressive AI, Persistent Pursuit and hazard options.
5. Measure identical stock/complex maps with 0, typical and 299 monsters and Fluid ON/OFF using the existing monster profiling tools: game-tic latency distribution, MP_POSITION/MP_TRYMOVE, visibility/cache counters and spikes during initial planning; compare with feature OFF. Verify guard pauses preserve cache eligibility. Probe-count bounds are verified; CPU-time savings and real WAD performance are not yet measured. Do not certify production stability before these checks pass.

## 7. Temporary E1M1 diagnostics and validation status

Inspect `patrolDiag` in the debugger after map setup and during play: `populationGate` and `patchedDefinitions` record setup exclusions; `ambush` counts excluded idle observations, `unsafeSector` counts initial actor rejections, `failedProbes` counts failed collision samples, `failedRoutes` counts searches without a meaningful endpoint, and `successfulPatrols` counts validated routes. Counters reset at level reset and are diagnostic events, not unique actor totals. They do not establish the E1M1 cause until observed in a runtime session.

The focused fixture now includes lighting specials, full Boom-style special values, floor movement, extended displacement, fallback and per-tic collision budgets with Fluid on and off. These changes have not been built or tested in this revision, as requested. Runtime E1M1 and real-map validation remain pending.
