# HELLFORGE — Smart AI: sight and large-map attack admission

**Implementation revision:** 2026-12-03, Pacific/Auckland (NZDT, UTC+13)

## Scope and provenance

Implemented against the user-uploaded updated `linuxdoom-1.10.zip` and `platform.zip`, not remote Git files. The project README was the earlier design reference; implementation claims here come from the supplied source. All three options default OFF. This revision does not modify the global `P_CheckSight()` function, `p_sight.c`, map geometry, combat damage, actor structures, state IDs, normal RNG calls, or save format. Monster Patrols, including its Nightmare exclusion, is unchanged. Smart AI itself is not restricted by difficulty.

## Product requirements

F4 > Monster AI > Smart AI:

| Option / config key | Values | Behaviour |
|---|---|---|
| Monster Sight Range / `monster_sight_range` | 0 Off, 1 Short 512 MU, 2 Medium 1024 MU, 3 Long 2048 MU, 4 Extended 4096 MU | Limits ordinary idle visual acquisition, including flashlight and patrol awareness. |
| Adaptive Sight Processing / `adaptive_sight_processing` | 0/1 | Throttles distant idle visual queries. |
| Large-map Attack Groups / `large_map_attack_groups` | 0/1 | Soft admission quota for distant ranged attacks on maps with >1000 original monsters. |

Settings are independent, live and persisted by the canonical settings registry. Arcade, LAN, multiplayer, deathmatch, demos, and patched monster definitions disable the policies. Special/boss/progression species are conservatively excluded. Arbitrary WAD scripting cannot be inferred from monster type alone; unusual map progression must be tested with options enabled.

## Sight policy

Distance is the horizontal Euclidean radius in DOOM map units, with an inclusive boundary. Fixed-point deltas are widened before subtraction; bounding checks precede squared distance to avoid overflow at extreme map coordinates. Approximate human-scale reference: 32 MU ~ 1 metre, not an official conversion.

Adaptive intervals: <=512 MU native cadence; >512–1024 4 tics; >1024–2048 8; >2048–4096 16; >4096 35. Initial attempts are staggered, subsequent deadlines are based on elapsed tics (not modulo equality), and the near band is immediately eligible. Existing native state action cadence is never increased; actual observation can be later than the nominal interval. The bounded direct-mapped schedule fails open on collisions. Same-tic flashlight/normal checks can proceed together; native negative reuse still applies. An adaptive or group deferral is not a geometry-negative result and must not enter Swarm's negative idle cache. Settings changes invalidate existing negative cache entries. Static range rejection can be cached under existing unchanged-position/world keys.

Ordinary idle acquisition is the only sight-policy call site. Sound activation (including ambush sound LOS), witnessed-attack events, damage retaliation, active chase/reacquisition, melee/missile LOS, infighting and generic engine sight remain normal. Eligible sight species: Zombieman, Shotgun Guy, Chaingunner, Wolfenstein SS, Imp, Pinky, Spectre, Cacodemon, Hell Knight, Revenant, Lost Soul. Cyberdemon, Spider Mastermind, Baron, Mancubus, Arachnotron, Arch-vile, Pain Elemental and other special types are excluded conservatively.

## Large-map attack admission

- Count original THINGS after native skill/mode/nomonsters filtering, before `ED_DeferOriginal`. Includes `MF_COUNTKILL` and Lost Souls, including deferred originals. Exactly 1000 is OFF; 1001 is ON when configured. The gate is fixed per map session and does not decrease on kills.
- Group by the original map spawn coordinates in 1024 x 1024 MU cells. Signed mapthing coordinate range fits a fixed 64 x 64 table. This is a spatial approximation, not a room/LOS cluster. Boundary cells can split an apparent group. Count only eligible original stock ranged actors in each cell (Zombieman, Shotgun Guy, Chaingunner, Wolfenstein SS, Imp, Cacodemon, Hell Knight, Revenant), excluding map-authored ambush flags. Group admission additionally verifies matching original spawn type and missile state. Dynamically spawned/nonmatching replacements fail open.
- Per-cell quota = ceil(initial eligible group population / 4), at least one for a nonempty group; 100 eligible originals = 25 slots. A slot is reserved only after normal missile eligibility and imp-fireball checks succeed, immediately before entering the missile state. It is retained across normal attacks, released on death/removal/target loss, near or non-player target bypass, or after 10 seconds without starting a fresh attack when the actor returns to normal chase. Lease expiry imposes a 2-second retry cooldown. Slots are not a cap on individual bullets or projectiles. Existing refire/attack sequences are not interrupted.
- When a quota is full, unalerted eligible actors defer ordinary visual acquisition without polluting idle cache; sound still wakes them. Already-alerted waiting actors retain their target and normal state, but skip ordinary tactical/chase/attack work at the chase decision. Their native walking frames may continue in place; no new animation states or save fields are introduced. Physics, pain, hazards, state timers and thinker processing remain enabled. FluidMonsters does its existing state-entry overlap probe; a waiting chase performs no move and therefore schedules no new walking substeps.
- Bypass quota within 512 MU, against non-player targets, for directly player-damaged actors for 2 seconds, for special/ambush actors and weakpoint frenzy/blind/feeding paths. Retaliation is recorded on a damage event rather than relying on a persistent MF_JUSTHIT flag, which enhanced combat code may not consume. No hard cap on firing: exceptions, in-progress attacks (including at live enable/load), table overflow and special attack paths may exceed the quota. Admission slots are intentionally not serialized; rebuilding after load or a setting change is lazy. An arbitrary scripted WAD can still be affected by optional waiting behaviour.
- Storage is bounded, with four-way attack records (8192 buckets) and fixed-size tables, no per-query allocations or RNG. No map-wide search per actor. Collision/overflow fails open rather than blocking untracked actors. Leases are checked on normal chase return, not by scanning all thinkers. The policy cannot guarantee a precise total concurrent shooter count or FPS improvement.

## Source changes

| Path | Responsibility |
|---|---|
| `linuxdoom-1.10/p_smartai.inc` | New policy, range and scheduling, group quotas, bounded transient records, counters. Included by `p_enemy.c` to avoid root build-system edits. |
| `linuxdoom-1.10/p_enemy.c` | Idle-only visual policy integration (ordinary and flashlight); cache-safe deferrals; group waiting and admission at normal chase/attack boundaries. |
| `linuxdoom-1.10/p_local.h` | Native API and diagnostic structure. |
| `linuxdoom-1.10/p_setup.c` | Reset transient state and population at level setup. |
| `linuxdoom-1.10/p_mobj.c` | Count skill-filtered originals before streaming; remove actor records. |
| `linuxdoom-1.10/p_inter.c` | Release on death and register direct player damage bypass. |
| `linuxdoom-1.10/p_swarm.c` | Optional once-per-second diagnostic line in existing Swarm debug output. |
| `platform/scene3d.h` | Default-off settings fields. |
| `platform/settings_panel.h` | Arcade option locking. |
| `platform/settings_panel.cpp` | Smart AI options, warnings, canonical persisted keys. |
| `platform/scene3d/scene.cpp` | Apply settings at early startup, scene init and live update. |
| `tests/smart_ai_test.c`, `tests/run_smart_ai_tests.py` | Focused regression fixture and runner. |
| `docs/PRD_Smart_AI.md` | This traceability and acceptance document. |

## Validation performed

- `python3 tests/run_smart_ai_tests.py`: PASS.
- `python3 tests/run_smart_ai_tests.py --sanitize`: PASS (AddressSanitizer, UndefinedBehaviorSanitizer and leak detection configured).
- Test fixture includes actual `p_enemy.c` and links `p_maputl.c`. Unrelated functions are discarded with linker garbage collection; LOS is substituted by a call-counting stub. Tests cover actual idle acquisition prefilter, original chase reacquisition bypass, all distance boundaries, diagonal/extreme coordinate safety, all compatibility gates, adaptive intervals and near bypass, 1000/1001 threshold, 25-of-100 admissions and all 75 denied, group visual deferral, death/removal cleanup, near/damage/infighting/ambush/boss bypass, independent cells, expired leases, cooldown, target loss and settings/reset. These are policy and acquisition tests, not full chase, renderer, savegame or WAD integration tests.
- All five changed C translation units (`p_enemy`, `p_inter`, `p_mobj`, `p_setup`, `p_swarm`) compiled as GNU C11 objects in normal and `DOOM_MONSTER_PROFILING` + `DOOM_MONSTER_BENCHMARK` configurations. No root executable linking performed.
- Existing CRLF/LF style preserved; `git -c core.whitespace=cr-at-eol diff --check` passed for tracked modifications.
- Full Windows build, F4 UI runtime, launcher settings parity, real map profiling and combined gameplay integration are not verified. Uploaded platform archive lacks SDL3, referenced shader headers and root build configuration. Do not characterize this as release-certified or claim measured FPS improvement.

## Local acceptance checklist

1. Apply the ZIP to the exact local committed source matching the updated archives. Review diff; build Windows x64 normally and with profiling. Run focused tests under WSL/Linux if available. Verify no C++/settings or linker errors and launcher compatibility if applicable.
2. F4 Smart AI: all options initially OFF. Toggle each separately, restart, verify graphics.cfg values and live engine behaviour. Test OFF baseline for unchanged RNG/AI and existing demos. Test multiplayer/LAN/Arcade/demos compatibility gates.
3. Use a controlled map with unobstructed stock idle monsters at 511/512/513, 1024, 2048 and 4096 MU. Confirm selected range and normal walls/facing/stealth, flashlight, sound and damage wake paths. Test range increase while stationary after a negative cache result. With adaptive enabled verify delayed distant checks eventually occur without player movement, immediate near eligibility and no permanent deferred-cache suppression.
4. Test maps at 1000 and 1001+ original monsters (including Lost Souls and Original Monster Streaming). A controlled 100 eligible actors in one cell should reserve 25 distant slots; other groups remain independent. Kill admitted actors and confirm released slots are reused. Move within 512 MU, damage waiting actors, test infighting, ambush/boss exceptions. Ensure maps finish correctly, including narrow corridors and scripted encounters. Test save/load during ongoing attacks; slot assignments may change after restoration. Toggle while fighting and verify normal ongoing attack chains finish.
5. Test all combinations with Advanced Tactics, Aggressive AI, Persistent Pursuit, FluidMonsters, Monster Patrols and hazard/weakpoint effects. In particular validate refire, stunned/blocked holders, damage retaliation with enhanced combat, and waiting animation. Nightmare patrol exclusion must remain intact.
6. Enable the existing Swarm debug option and capture `SMART AI` counters (original population, cumulative range rejects, adaptive deferrals, group waits, admissions, active slots, overflow). Use existing monster profiler to compare identical map/route runs with each option independently and combined; compare game-tic CPU time, p95/p99, LOS/BSP counts, chase/tactics and Fluid work. Avoid comparing runs with different encounter populations or graphical settings. The group limiter changes combat, so comparable scripted benchmarks should use the same input and report behavioural differences.

## Decisions and limitations

The 1024-MU cell, 512-MU near override, 10-second inactive lease, 2-second cooldown/retaliation grace and conservative species lists are implementation tuning choices, not measured optima. Long-range sight cuts and group waiting are explicitly gameplay-altering. The optional group limiter deliberately does not freeze physics/thinkers, interrupt projectile sequences, or override global LOS. No additional third-party dependency is introduced. All modified/new archive entries have Pacific/Auckland local timestamps.
