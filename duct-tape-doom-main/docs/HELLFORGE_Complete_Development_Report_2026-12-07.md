# HELLFORGE Doom — Consolidated Development Report

**Document date:** 7 December 2026, 14:05 NZDT (UTC+13, Pacific/Auckland)  
**Scope:** SRQ3, UMSR, MFC and UCAS — all four delivered development packages in this workstream.  
**Audience:** project maintainer, developers and gameplay testers.  
**Status:** implemented increments with focused regression evidence; native acceptance and deferred work distinguished below.

## 1. Executive summary

This development cycle addresses a severe solid-map performance stall and expands monster AI and weapon combat behavior. The changes are complementary but independently controlled. SRQ3 lowers the cost of geometry queries; UMSR reduces distant visual acquisition queries; MFC reduces wasted monster attacks and spreads local ranged activity; UCAS adds weapon-specific gameplay and optimizes special energy queries.

The initial incident on `oku2v31.wad` MAP01 showed a worst frame of approximately 8,032 ms, including 7,667.10 ms of solid sight processing. Volume residency saturated at 2,048 entries. Disabling bounded sight alone allowed movement but still yielded approximately 1 FPS, as reported by the user. The subsequent changes address the cause rather than reducing rendering quality or substituting incorrect visibility results.

| Package | Principal changes | Main outcome |
| --- | --- | --- |
| SRQ3 | Compact lazy ray fields, isolated collision residency, accelerated XY sampling and spatial invalidation | Standalone sampled replay 26.3× faster cold, approximately 709× faster on the second pass; no collision-volume evictions in patched replay |
| UMSR | Independent visual-acquisition range for all 18 standard combat types | Removes seven species exemptions and fixes visual acquisition bypasses without changing hearing or active pursuit |
| MFC | Same-species obstruction checks, local firing quotas, faster projectile support and instrumentation | 92.1% fewer blockmap cell visits in a synthetic comparison; two distinct shooters admitted per local four-tic window in the scheduling test |
| UCAS | 17 weapon identities, species/rarity affinities, ammunition-specific effects and energy broadphase | Distinct stock and WCF gameplay roles; focused resolver and spatial regressions passed; expanded anatomy/presentation still deferred |

### 1.1 Development and acceptance timeline

| Package | Delivery timestamp (NZDT) | Acceptance evidence |
| --- | --- | --- |
| SRQ3 | 2026-12-07 02:49:24 | User reported all tests passed after delivery. |
| UMSR | 2026-12-07 03:43:30 | User reported all tests passed after delivery. |
| MFC | 2026-12-07 04:53:36 | Focused tests passed per delivery PRD; no separate native acceptance result supplied. |
| UCAS | 2026-12-07 10:14:02 | Focused tests passed per delivery PRD; native gameplay and remaining phases not confirmed. |

The user explicitly reported successful tests for SRQ3 and UMSR. The scope of those local tests, full native build logs, FPS captures and frame-time distributions were not supplied. The MFC and UCAS delivery reports record focused tests and compilation checks, not full Windows gameplay certification. No tests were rerun for the preparation of this consolidated document.

### 1.2 Evidence and source policy

This report is based on the four uploaded patch ZIPs, their embedded PRDs, the UCAS rule header and resolver, and user-reported acceptance in the conversation. The original main-branch GitHub `README.md` was not verified during the workstream; no unofficial documentation or remote implementation source is substituted. This is a record of the delivered patches, not a comprehensive inventory of every feature in HELLFORGE or proof that the current local repository contains every change. The historical PRDs below retain their original test-time limitations even when the user subsequently reported successful tests.

## 2. Integration and operational configuration

Apply changes only to the corresponding committed local VS Code source baseline. The patches were developed sequentially against updated uploads; do not blindly reapply an older archive over a newer integrated repository because overlapping files may revert later work. Check the local diff and preserve unrelated changes. Back up saves and commit the baseline before integration.

| Control | Recommended use |
| --- | --- |
| `-solidmaps` | Enable solid maps for the original incident reproduction |
| `-nosolidboundedsight` | Diagnostic conventional cached policy; omit for primary SRQ3 testing |
| `-nosolidsightcache` | Diagnostic legacy sight path; omit for primary SRQ3 testing |
| `monster_sight_range` | 0 Off, 1 Short (512 MU), 2 Medium (1,024 MU), 3 Long (2,048 MU), 4 Extended (4,096 MU) |
| `imp_fireball_avoidance` | Existing key for Monster Firing Coordination; 1 enables the expanded policy; default off |
| `monster_weapon_vulnerabilities` | Enables UCAS balance and special enhancements |
| Enhanced Weak Points | Enables verified anatomical effects |
| Progressive Bleeding / Bolo Enhanced Bleeding | Enables the applicable severe bleeding behavior |
| ArcWire Flight Disruption / Monster Environmental Damage | Enables the applicable existing hazardous-floor interactions |
| `adaptive_sight_processing`, `large_map_attack_groups` | Set both to 0 during isolated UMSR/MFC A/B comparisons; otherwise choose independently |

Example isolated large-map test configuration (merge these values into the existing settings rather than replacing the file):

```ini
monster_sight_range 1
imp_fireball_avoidance 1
adaptive_sight_processing 0
large_map_attack_groups 0
monster_weapon_vulnerabilities 1
```

Profile each feature individually and then in combination. Use the same WAD, map, skill, starting position, route, renderer settings and measurement duration. Collect median and high-percentile frame times, simulation time, solid sight queries, cache activity, actor/projectile workload and the new MFC diagnostics. Do not infer native FPS from synthetic benchmarks or static placement counts.

## 3. UCAS implemented default balance reference

The following matrices are extracted from the actual packaged `linuxdoom-1.10/p_ucas_rules.h`, not the brainstorming tables. Values are percentage multipliers expressed as ×. The resolver applies separate execution conditions, ammunition rules and legacy `wp_` overrides. This reference describes fictional game mechanics only. Unknown attack or target profiles default to neutral. No new resistance below 1× is introduced. Species, rarity, verified anatomy and charge bonuses use the strongest applicable modifier, rather than multiplying together.

### 3.1 Stock weapons

| Monster | Fist | Saw | Pistol | SG | SSG | CG | Rocket | Plasma | BFG |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Zombieman | 1× | 1× | 1.25× | 1.25× | 1.25× | 1× | 1× | 1× | 1× |
| Shotgun Guy | 1× | 1× | 1.25× | 1.25× | 1.25× | 1× | 1× | 1× | 1× |
| Chaingunner | 1× | 1× | 1.25× | 1.25× | 1.25× | 1.25× | 1× | 1× | 1× |
| Wolfenstein SS | 1× | 1× | 1.25× | 1.25× | 1.25× | 1× | 1× | 1× | 1× |
| Imp | 1.25× | 1.25× | 1× | 1.25× | 1.5× | 1× | 1× | 1× | 1× |
| Pinky | 1.25× | 2× | 1× | 1.25× | 1.5× | 1× | 1× | 1× | 1× |
| Spectre | 1.25× | 2× | 1× | 1.25× | 1.5× | 1× | 1× | 1× | 1× |
| Lost Soul | 1.5× | 1× | 1× | 1.25× | 1.25× | 1.25× | 1× | 1× | 1× |
| Cacodemon | 1× | 1× | 1× | 1× | 1.25× | 1× | 1× | 2× | 1× |
| Pain Elemental | 1× | 1× | 1× | 1.25× | 1.25× | 1× | 1× | 2× | 1× |
| Revenant | 1.5× | 1× | 1× | 1.25× | 1.25× | 1× | 1.5× | 1.25× | 1× |
| Hell Knight | 1× | 1.25× | 1× | 1× | 1.5× | 1× | 1× | 1× | 1× |
| Baron of Hell | 1× | 1.25× | 1× | 1× | 1.5× | 1× | 1× | 1× | 1× |
| Mancubus | 1× | 1× | 1× | 1× | 1.5× | 1× | 1.5× | 1.75× | 1× |
| Arachnotron | 1× | 1× | 1× | 1× | 1× | 1× | 1× | 3× | 1× |
| Arch-vile | 1× | 1× | 1.25× | 1× | 1.25× | 1.25× | 1× | 1.25× | 1× |
| Cyberdemon | 1× | 1× | 1× | 1× | 1× | 1× | 1.5× | 1.5× | 1× |
| Spider Mastermind | 1× | 1× | 1× | 1× | 1× | 1× | 1× | 3× | 1× |

### 3.2 Special WCF weapons

| Monster | Dual | M16 | AK47 | Bolt | Sniper | SRSG | ArcWire | NullPoint |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Zombieman | 1.5× | 1.25× | 1.25× | 1.25× | 1× | 3× | 2.5× | 1× |
| Shotgun Guy | 1.5× | 1.25× | 1.25× | 1.25× | 1× | 3× | 2.5× | 1× |
| Chaingunner | 1.5× | 1.25× | 1.25× | 1.25× | 1× | 3× | 2.5× | 1× |
| Wolfenstein SS | 1.5× | 1.25× | 1.25× | 1.25× | 1× | 3× | 2.5× | 1× |
| Imp | 1.25× | 1× | 1.25× | 1.25× | 1× | 3× | 2.5× | 1× |
| Pinky | 1× | 1× | 1× | 1.5× | 1× | 3× | 2× | 1× |
| Spectre | 1× | 1× | 1× | 1.5× | 1× | 3× | 2× | 1× |
| Lost Soul | 1× | 1× | 1× | 1× | 1× | 1× | 1× | 1× |
| Cacodemon | 1× | 1× | 1× | 1.5× | 1× | 2.5× | 2× | 1.75× |
| Pain Elemental | 1× | 1× | 1× | 1.5× | 1× | 2.5× | 2× | 1.75× |
| Revenant | 1× | 1.25× | 1.5× | 1.5× | 1× | 1× | 1.5× | 1.5× |
| Hell Knight | 1× | 1× | 1.25× | 1.5× | 1× | 2.5× | 1.5× | 1× |
| Baron of Hell | 1× | 1× | 1.25× | 1.5× | 1× | 2.5× | 1.5× | 1× |
| Mancubus | 1× | 1.25× | 1.25× | 1.75× | 1× | 3× | 2× | 1.25× |
| Arachnotron | 1× | 1.25× | 1.5× | 1.25× | 1× | 1× | 3× | 1× |
| Arch-vile | 1× | 1.25× | 1.25× | 1.5× | 1× | 2× | 1.5× | 1.5× |
| Cyberdemon | 1× | 1× | 1.25× | 1.5× | 1× | 1× | 2.5× | 1× |
| Spider Mastermind | 1× | 1.25× | 1.5× | 1.5× | 1× | 1× | 3× | 1× |

**Interpretation:** These are raw table values, not final damage guarantees. Plasma and direct rocket modifiers can be overridden by existing balance keys. The ordinary Lost Soul row is neutral for plasma, BFG, ArcWire and NullPoint in the table because execution is a separate rule in `P_WeakpointResolve()`: ordinary Lost Souls receive lethal resolved damage from conventional/charged plasma, BFG, slug, ArcWire contact and direct NullPoint. NullPoint radial damage instead uses 1.5× for ordinary Lost Souls, 1.25× for Cacodemons and Pain Elementals, and 1× for other ordinary types. Native protection and collision still apply. SRSG values represent Birdshot's close-range peak, not Bolo. Sniper values are body affinities, not headshot multipliers. The Abyssal resolver uses explicit rarity rather than automatically inheriting carrier species values.

### 3.3 WCF registry and attack profiles

| Module ID | Weapon | Distinct gameplay role |
| --- | --- | --- |
| 1 | M16 | Sustained rifle attacks |
| 2 | Bolt Rifle | Heavy penetration, verified headshot bonus, eligible bleeding and elite affinity |
| 3 | Retired Cranium Shaker | Reserved, not a registered UCAS attack |
| 4 | AK47 | Automatic multiple-monster penetration |
| 5 | Dual Berettas | Light monster effectiveness |
| 6 | UAC Sniper | Verified critical hits and ordinary low-tier/Revenant execution |
| 7 | HM1A2 ArcWire | Thermal contact, energy affinities, existing hazardous-floor grounding |
| 8 | NullPoint | Gravitational fields, hostile projectile absorption, variable charge |
| 9 | Super Riot Shotgun | Birdshot close-range organic damage and Bolo bleeding |

No separate inventory ammunition pools were added. Stock and special weapons continue to use the existing ammo system. UCAS recognizes explicit WCF identity at synchronous discharge, existing charged-plasma metadata and special ArcWire/NullPoint damage channels. Complete persistent discharge provenance for every delayed event remains deferred.

### 3.4 Rarity affinities

| Weapon | Common | Rare | Unique | Legendary |
| --- | ---: | ---: | ---: | ---: |
| Stock weapons | 1× | 1× | 1× | 1× |
| Dual Berettas / M16 | 1× | 1× | 1× | 1× |
| AK47 / SRSG | 1× | 1.25× | 1.25× | 1.25× |
| Bolt Rifle | 1× | 1.75× | 2× | 2.5× |
| UAC Sniper | 1× | 1.25× | 1.5× | 1.5× |
| ArcWire | 1× | 1.75× | 2.5× | 2.5× |
| NullPoint | 1× | 1.5× | 1.75× | 2× |

### 3.5 Special execution and ammunition rules

- Verified Sniper head/eligible face hits execute ordinary Zombiemen, Shotgun Guys, Chaingunners, Wolfenstein SS, Imps, Pinkies, Spectres and Revenants. Other supported verified critical regions use the configured or applicable critical bonus (2×–3× in the new rule). Unverified anatomy and Abyssal variants do not receive the ordinary execution rule.
- Bolt Rifle verified head hits select 3×; severe bleeding uses the existing Tier 3 state only for eligible biological targets with confirmed damage and appropriate settings.
- Birdshot's distance-dependent peak is species-specific; Bolo uses two 30-damage traces, biological affinity and deduplicated severe bleeding when enabled. Charged Ion/Thermal plasma uses existing charge metadata; the strongest applicable damage bonus wins.
- NullPoint direct and radial channels are distinct. Its field lifetime is 18 tics and already paid enhanced fields retain their stored mode. ArcWire fatalities request existing thermal presentation; full material-specific artwork and universal voxel melting are not delivered.

## 4. Consolidated regression and release checklist

| Area | Evidence already recorded | Remaining acceptance work |
| --- | --- | --- |
| SRQ3 ray equivalence | 8,346 direct comparisons, 183,900 spatial oracle comparisons, original/patched comparison digest equal, ASan/UBSan | Preserve exact behavior in native engine; quantify FPS and cold/warm frame times |
| UMSR visual range | All 18 combat types, all four presets, boundary/overflow and acquisition paths; six object compilations; sanitizers | Record native A/B results, progression, compatibility and save/reload |
| MFC prediction/scheduling | 120,000 discrete samples, 2,500 corridor searches, 64-shooter scheduling test, sanitizer and six object compilations | Verify real projectiles/hitscan, groups, fast monsters, infighting, budgets and net FPS |
| UCAS resolver/spatial index | Actual resolver harness, 2,000 spatial queries, 26,903 ordered candidate matches, sanitizers and five C translation-unit compilations | Windows/SDL build, native collision/damage, bleeding lifecycle, active-field save/load, grounding, presentation and performance |

Recommended release gates:

- [ ] Verify the current local committed source contains the intended four patches without older-file overwrites.
- [ ] Build the complete native engine and launcher/UI using the existing VS Code workflow.
- [ ] Re-run each focused test against the integrated local source (commands in the PRDs below).
- [ ] Record repeatable `oku2v31.wad` A/B captures, including a cold start and sustained movement.
- [ ] Check doors, destructible geometry, damage persistence, MAP30 progression, boss encounters and disabled-feature behavior.
- [ ] Check all relevant UCAS weapon/ammunition paths, stock and Abyssal targets, both rendering representations and active-energy-field save/load.
- [ ] Record native results, build identification, local commit IDs and any regressions; keep pre-patch saves until compatibility is established.

## 5. Deferred development roadmap

The remaining UCAS work was approved conceptually but was not delivered in the tested increment. Do not describe these features as implemented:

| Work item | Next decision / acceptance requirement |
| --- | --- |
| Generalized persistent discharge and ammunition identity | Define lifetime and save/load semantics for all delayed effects |
| Complete per-Abyssal biological/anatomical profiles | Verify explicit monster traits rather than infer from stock carrier |
| Component masks and localized injuries | Establish reliable head, limb, cannon and mechanical component regions; validate status lifecycle |
| Temporary grounding for elite flyers | Define recovery and cooldown, persistence, hazards and native protections |
| Material-specific melt presentation and full voxel coverage | Reuse death attribution without removing required native corpses/actions; bound presentation work |
| Expanded combat feedback | Deduplicate by discharge and respect visual budgets |
| Legacy/Balanced/Tactical/Custom profiles and optional resistances | Design migration, configuration and balance tests; preserve existing WAD compatibility |
| Native performance and regression validation | Measure before extending workload or declaring full release readiness |

## 6. Original technical records

The following four sections preserve the full embedded PRDs from the delivered archives, including their historical status, exact file references, diagnostics, test methodology, risks, rollback procedures and suggested commit messages. Heading levels are adjusted to fit this consolidated document. These records supersede earlier brainstorming where the final implementation differs.

### 6.1 SRQ3 — Solid Sight Field Cache and Cold Reconstruction Optimization

**Original record:** `PRD_SRQ3_Solid_Sight_Performance.md` in `HELLFORGE_SRQ3_Solid_Sight_Performance_Patch.zip`.

**Project:** HELLFORGE Doom  
**Status:** Implemented and validated in standalone C++17 geometry tests; Windows engine integration/playtest pending.  
**Commit:** `Fix solid sight reconstruction thrashing with compact ray fields`  
**Last modified:** 2026-12-07T02:49:24+13:00 NZDT (`Pacific/Auckland`)

#### 1. Problem and evidence

The supplied performance incident attributed 7,667.10 ms of an approximately 8,032 ms frame to solid sight. The subsequent volume-index log shows a 2,048-entry resident cache, 35,601 misses and 33,553 evictions by simulation tic 9. Between tics 3 and 4 alone there were 19,684 evictions. The user reported that `-nosolidboundedsight` allowed movement but still ran at about 1 FPS.

Source inspection of the uploaded `HellForge-Doom-main.zip` confirms that `MapWorld::rayMesh()` previously returned null when the bounded mesh budget expired, causing `MapWorld::ray()` to retrieve and reconstruct full collision volumes without an equivalent residency safeguard. Even the unbounded cached path reconstructed cold volumes through the collision cache. The legacy visibility algorithm performs three target-height samples in the uploaded runtime adapter; classic BSP/REJECT processing is bypassed by active solid sight. This PR intentionally does not alter that visibility contract.

The original XY grid generation additionally evaluated each relevant sector outline independently at every grid node. On maps with large/disconnected sector outlines this is expensive on cold cache misses. The old 16,384 ray-tile count ceiling is too small for the measured MAP01 ray working set.

**Evidence classification:** diagnostic timings and counters are user-supplied log/trace evidence; the execution path, thresholds and implementation are source-verified; the benchmark measures the actual WAD topology through a standalone workload; improvement to native game FPS is not yet verified. The remote main README was unavailable, so no documentation claims are attributed to it. No remote source code was used.

#### 2. Requirements and non-goals

- Eliminate pristine sight-query pollution of the 2,048-volume collision cache.
- Keep exact original tetrahedral surfaces, triangle order, float values, normals and intersection tests; do not return a false visibility answer merely because an optimization budget is exhausted.
- Retain compact ray geometry under the existing 64–256 MiB configured ray-cache byte limit; allow larger sparse working sets without an arbitrary 16,384-entry ceiling.
- Preserve cut replay, edited-volume protection, sector movement, reset, load, and existing save formats.
- Avoid scanning the enlarged ray cache for every local sector mover.
- No AI throttling, distance cutoff, REJECT-table substitution, change to three sight samples, renderer change, changes to cut geometry, new threads, or changes to save/gameplay settings.

#### 3. Implementation

| File | Change |
|---|---|
| `map_source.h`, `map_source.cpp` | Narrow-band XY grid sampling using the original even/odd crossings and exact edge projection/hypot arithmetic. Skip edges incapable of changing the clamped result. Preserve the complete old traversal for unusual coordinates. Cache each column's min/max signed distance and prove uniform air/solid ray-only tiles before allocating a 17³ volume. `rayTile()` can return an unmeshed field or an empty uniform sentinel. Normal collision tiles still have their complete density/base arrays. |
| `volume.h`, `volume.cpp` | Extract one shared cell tessellator from `Volume::rebuildImpl()`. `RayMesh::buildField()` stores exact deduplicated 17-float rows, row IDs and air masks. Mixed cells intersecting the ray's conservatively padded slab are tessellated on demand in original z/y/x order, using the existing triangle intersection arithmetic. Uniform tiles store no triangles or field rows. The conventional compact triangle/BVH path is retained. Unsupported field layouts or coordinates use the existing exact volume path. |
| `map_world.h`, `map_world.cpp` | After bounded sight's four-build/2 ms soft optimization budget is exhausted, construct and retain the compact field rather than repeatedly retrieving a full collision volume. For cold pristine tiles, detach ray reconstruction from collision residency and support revisions. Possible cut overlap retains existing replay and edited-tile behavior. Existing byte limit remains; tile-count cap is 131,072. The sorted ray-key index limits height-change invalidation to overlapping footprints and retains swept-Z/moving-cut conditions. Index maintained on insertion, eviction, invalidation and clear. |
| `ray_mesh_tests.cpp` | Exercise the new entry limit and existing byte budget. |
| `solid_ray_srq3_test.cpp` | Focused regression for exact ray results, density sampling, uniform proof, saturated collision cache, warm reuse, mutation, reset and load. |
| `solid_ray_srq3_benchmark.cpp` | Optional standalone WAD MAP01 replay; supports stride, policy and pass count; prints exact hit-data digest, times, cache statistics. Can compile against the pre-patch source as well. |

##### Policy behavior

- Default `BoundedSight`: full compact mesh builds remain subject to the existing soft budget. After exhaustion, new tiles use reusable lazy fields. The soft budget controls *optional mesh construction*, not visibility correctness or a hard frame-time deadline.
- `Cached` (`-nosolidboundedsight`): retains its full compact-mesh behavior; uses accelerated XY sampling and detached pristine reconstruction but not the lazy-field fallback. Do not use this flag for the initial SRQ3 gameplay validation.
- `Adaptive`: existing first-touch promotion and budget fallback policy remains; its cached ray entries can reuse SRQ3 fields, and pristine compact builds are detached. `Legacy` and `ReuseResident` retain existing fallback semantics.
- `RayWork.volumeMisses`/`volumeNs` include detached ray reconstruction; `VolumeCacheStats` reports real collision-cache residency. `meshBuilds` remains full mesh builds only. `budgetFallbacks` now includes newly built compact fields, not repeated volume retrieval for each tile touch. Interpret counters accordingly. No public runtime adapter ABI or save-format change.
- `rayMeshStats().bytes` is an accounting estimate, including conservative container overhead, not full process RSS. Both entry types and the new key-index metadata share the byte budget. The larger count cap is not a larger byte budget.

#### 4. Validation performed

Environment: Linux standalone GCC C++17, `-O2 -DNDEBUG`, original and patched uploaded geometry sources. No native Windows executable was built. Tests were run directly, not inferred from source.

| Suite | Outcome |
|---|---|
| `solid_ray_srq3_test.cpp` | PASS — 8,346 direct exact hit comparisons including large coordinates, long rays, grazing, boundaries, moving door, damage, crumble, reset/load, XY density equivalence and 2,048-entry collision cache isolation. |
| Same focused suite, ASan + UBSan | PASS, exit 0 (with leak detection). |
| `ray_mesh_tests.cpp` | PASS — exact conventional meshes, warm reuse, destruction, movers, reset, save/load, crumble and bounded storage. |
| `map_source_tests.cpp` | PASS — topology, holes, concavity, tile boundaries, moving planes, protected floor behavior. |
| `map_world_tests.cpp` | PASS — destruction, capsules, anchors, save/load, liquid protection and malformed-save atomicity. |
| `spatial_regression_test.cpp` | PASS — 183,900 indexed-predicate oracle comparisons and mutation lifecycle. |
| `tests.cpp` | PASS — volume/scene meshes, collision, moving doors, local edits and persistence. |
| `solid_world_comparison_test.cpp` | Original and patch both produced digest `9289f2c000f3b832` for the existing seeded workload. |

##### Reproducible WAD benchmark

Input: user-supplied `oku2v31.wad`, MAP01. Classic map lumps are read directly; sector outlines reproduce the runtime adapter's exclusion of self-referencing linedefs. The sample uses medium-skill, non-multiplayer monster placements and the last player-1 start, approximate eye heights, and all three target-height rays. A fresh four-build batch starts every 512 sampled actors. The second pass shifts the target by two units to exercise geometry reuse rather than identical result caching. No monster AI, gameplay, frame loop, renderer, sound, or visibility-result cache is simulated. This is an intentionally separate geometry workload, not a measured FPS or engine-tic test.

**Identical sampled workload (stride 128, bounded, 2 passes, 182 placements / 546 rays per pass):**

| Metric | Original cold | SRQ3 cold | Original second | SRQ3 second |
|---|---:|---:|---:|---:|
| Elapsed ms | 3808.17 | 144.932 | 3488.21 | 4.91995 |
| Collision-volume misses | 5052 | 0 | 5047 | 0 |
| Collision-volume evictions | 3004 | 0 | 5047 | 0 |
| Cold ray reconstructions | 5052 | 5052 | 5047 | 4 |
| Ray hit digest | 746c48deeb568d1d | 746c48deeb568d1d | ad816a81cd58fd39 | ad816a81cd58fd39 |

Measured ~26.3x faster cold and ~709x faster on the second sampled pass. These ratios are workload-specific and sensitive to timing/CPU/cache state; the initial intermediate patch benchmark reported a smaller improvement. Equal digests support equivalence of the observed hit/miss, distance, point and normal results; direct comparisons in the regression test provide additional evidence.

**Full placement replay (stride 1, bounded, 2 passes, 23,216 placements / 69,648 rays per pass; final patch):**

| Metric | First pass | Second pass |
|---|---:|---:|
| Elapsed ms | 2100.72 | 366.51 |
| Ray reconstructions | 85898 | 39 |
| Resident ray tiles | 85898 | 85937 |
| Ray-cache accounted bytes | 46977232 | 47376080 |
| Ray-cache evictions (cumulative) | 0 | 0 |
| Collision-volume misses / evictions | 0 / 0 | 0 / 0 |
| Ray hit digest | 2c778477780776c2 | af99f28676db0a27 |

A larger original bounded workload (stride 8, 2 passes) did not complete within a 120-second run limit. No original full-placement timing or digest is available; do not extrapolate a full-map speedup from the sampled comparison. Final replay still has a synchronous cold cost and is not a guarantee of smooth native FPS.

#### 5. Local VS Code integration and tests

Apply the archive to the local committed HELLFORGE repository root matching the supplied archive's file layout. It contains only changed/new files, not external dependencies, WADs, binaries or build outputs. Preserve the local build settings and compile the normal Windows engine target using the repository's existing workflow. Do not replace unrelated local source with remote GitHub files.

Standalone reproducible commands from the repository root (use local `g++` or equivalent C++17 compiler):

```sh
g++ -std=c++17 -O2 -DNDEBUG solid_ray_srq3_test.cpp map_world.cpp map_source.cpp volume.cpp -o srq3_test
./srq3_test
g++ -std=c++17 -O2 -DNDEBUG ray_mesh_tests.cpp map_world.cpp map_source.cpp volume.cpp -o ray_mesh_tests
./ray_mesh_tests
g++ -std=c++17 -O2 -DNDEBUG solid_ray_srq3_benchmark.cpp map_world.cpp map_source.cpp volume.cpp -o srq3_benchmark
./srq3_benchmark /path/to/oku2v31.wad 128 bounded 2
./srq3_benchmark /path/to/oku2v31.wad 1 bounded 2
```

Windows MSVC developer terminal example (run the existing engine build separately):

```bat
cl /nologo /std:c++17 /EHsc /O2 /fp:precise /Fe:srq3_test.exe solid_ray_srq3_test.cpp map_world.cpp map_source.cpp volume.cpp
srq3_test.exe
```

MSVC command is provided for local verification, not a command executed in this environment. The new standalone test files define their own `main()`; add them only to test/benchmark targets, not to the engine link target.

#### 6. Native playtest and acceptance criteria

1. Use the same DOOM2.WAD, `oku2v31.wad`, MAP01, skill, starting position, renderer settings and `-solidmaps` as the incident. Remove `-nosolidboundedsight` and `-nosolidsightcache` for the primary run. Record cold and warm gameplay with the same detailed profiler used for the initial incident; optional existing switches: `-profilesolidvolumeindex`, `-profilesolidraycache`, `-profilesolidraywork`.
2. Compare frame/tic times, `SolidSight` time, ray volume reconstruction time, actual collision volume misses/evictions, ray-cache residency/evictions, and player movement. Verify the extreme reconstruction/eviction spike is eliminated or materially reduced. Measure at least 30 seconds, including cold first movement and later warm motion. Avoid changing other settings during the A/B.
3. Confirm destruction opens visibility, doors/lifts invalidate only appropriate geometry, floor shields and collision still work, save/load restores damage, and ordinary maps have no regression. Check combat/projectile/environment rays as secondary callers.
4. Native acceptance: no recurring multi-second freezes from the sight cache; responsive movement, materially lower solid sight times, bounded ray-cache accounting, no new LOS/collision or persistence regression. Record actual FPS and frame-time percentiles rather than claiming a fixed FPS target from standalone replay.

#### 7. Risks and rollback

- Lazy cell culling uses conservative padded slab intervals and identical triangle arithmetic. Direct tests cover representative ordinary and long/grazing rays, but are not a formal proof for every possible floating-point/degenerate mesh case. The Windows compiler, actual engine flags and game runtime remain to be validated.
- The first cold query can still be synchronous, and other systems (AI, adaptive non-sight fallback, renderer, audio) may remain expensive on slaughter maps. The original legacy/non-sight fallback is intentionally not redesigned in this patch.
- The larger ray entry cap could increase metadata use or invalidation pressure; byte accounting includes conservative extra index overhead, and local mover invalidation now uses the ordered keys. Test sustained movement in dense maps with many movers.
- If regressions occur, keep the user-provided logs, benchmark digests and before/after capture. `-nosolidboundedsight` tests the conventional compact-mesh policy; `-nosolidsightcache` tests the legacy sight path (may be slow). These do not revert the shared XY optimization. Full rollback is reverting this commit in the local repository.

### 6.2 UMSR — Universal Monster Sight Range

**Original record:** `PRD_Universal_Monster_Sight_Range.md` in `HELLFORGE_Universal_Monster_Sight_Range_Patch.zip`.

**Status:** Implemented; focused native C tests passed; full Windows gameplay acceptance pending.  
**Date:** 2026-12-07 03:43:30 NZDT (+1300), Pacific/Auckland  
**Source baseline:** User-uploaded updated `duct-tape-doom-main.zip` and `platform.zip` (the latter mapped to repository `platform/`). No remote implementation source used.  
**Commit:** `Apply sight range to all combat monster visual acquisition`

#### Problem and objective

The old `smartSightType()` whitelist limited the range option to 11 of the 18 stock combat types. The `deferred` argument additionally gated the range in `P_LookForPlayersImpl`, so public target reacquisition did not respect it. Ambush sound-assisted LOS and witnessed stealth attacks bypassed the range. In large maps these paths can unnecessarily invoke classic LOS or the solid geometry ray workload. The approved feature is an independent, optional **new visual player acquisition** range gate, not a global LOS restriction or an active attack-distance limit.

#### Requirements and behavior

- Preserve setting key `monster_sight_range`, numeric values and defaults: Off=0, Short=1 (512 MU), Medium=2 (1024 MU), Long=3 (2048 MU), Extended=4 (4096 MU). Invalid values normalize to Off as before. No settings migration or new persisted fields.
- Use exact horizontal squared distance in existing fixed-point units. Radius boundary is inclusive; height is deliberately ignored. The existing axis bounds prevent signed overflow before squaring.
- All 18 stock combat monsters, including Baron, Mancubus, Arachnotron, Arch-vile, Pain Elemental, Cyberdemon, Spider Mastermind, and Lost Soul, receive the same range gate. Use live actor capabilities (nonplayer, positive health, shootable, valid info and see state, not corpse/missile), not MF_COUNTKILL or a species whitelist. Native variants using ordinary visual acquisition inherit the policy.
- Explicit progression exemptions: MT_BOSSSPIT, MT_BOSSBRAIN, MT_BOSSTARGET, MT_KEEN. The Icon of Sin activation controller must not stall map progression.
- Restrict ordinary idle and patrol player visual detection, public visual target search (including spawned monsters and reacquisition), flashlight awareness, ambush sound-assisted sight, witnessed stealth attacks, and new player targets in the Slimeworm's specialized visual scan.
- Keep ordinary hearing, damage retaliation, existing target pursuit, attacks/refire, monster infighting, special ability targeting, scripted summons and progression unchanged. Slimeworm's own scan radius and pursuit of its existing target are unchanged. The feature is not an absolute aggression radius.
- Preserve the existing compatibility guard for DeHackEd actor/state/pointer patches, Arcade, multiplayer/LAN/deathmatch, demo playback/recording. This limitation is deliberate per approved initial scope; do not silently enable patched definitions. Future independent DeHackEd support requires a separate compatibility review.
- Keep original adaptive sight whitelist and attack-group eligibility/quotas. Public reacquisition, ambush sight, witnessed attacks and Slimeworm visual search receive range-only gating; do not enroll them in the idle scheduler or attack-group policy.
- Avoid geometry and flashlight work for out-of-range candidates. Never store a range rejection as a negative geometric ray result. The existing idle-search memoization keys include actor/player positions and settings configuration already calls `P_SwarmWorldChanged()` to invalidate old search results. Adaptive/group deferrals still mark their existing deferred flag; exact range rejections do not.

#### Implementation and dependencies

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

#### Evidence and limitations

**Source verified:** previous whitelist, missing public-search range, ambush/stealth bypasses, Slimeworm specialized visual acquisition, existing compatibility guard, setting application, and all modified functions.  
**Documentation:** authoritative GitHub main `README.md` could not be retrieved; no other README used.  
**Hypothesis:** reducing geometric LOS work will reduce CPU frame time on large maps; actual savings depend on player position, alert state, hearing, forced targeting, map geometry, other AI systems and rendering. No full-game FPS prediction is claimed.

#### Verification performed

- GCC native C compilation of complete `p_enemy.c` and `p_mobj.c` translation units, with `DOOM_PORTABLE`, with and without each of `DOOM_MONSTER_PROFILING` and `DOOM_MONSTER_BENCHMARK`: all six compilations passed.
- Focused test driver (normal and ASan+UBSan): passed. Uses actual `info.c` stock mobjinfo table, the current `p_smartai.inc`, and extracted actual functions from `p_enemy.c` and `p_abyssal_environment.inc`. Mocked world LOS counts verify no LOS calls for distant visual candidates in either classic/solid mode branch. This is not a full game simulation.
- Tests cover all 18 species, all four radii, inclusive boundary and one fixed-point increment outside, negative coordinates, diagonal boundary, vertical independence, extreme fixed-point coordinate rejection, Off, invalid setting, non-countkill variant, progression exemptions, public target search, ordinary visual wake, flashlight, ambush hearing/LOS, ordinary hearing, stealth witnesses, patrol wrapper, false LOS reuse, range changes, compatibility guard and independent scheduling/attack-group policy. Specialized Slimeworm path and forced Abyssal target behavior checked. Active combat/retaliation implementation is unchanged, not simulated by this test harness.
- Static WAD analysis of previously uploaded `oku2v31.wad`, MAP01 THINGS, medium-skill non-multiplayer combat placements: 23,216 total. Across all 27 type-1 player start placements, Short excludes 23,212–23,216 placements by distance alone; 2,889–2,893 of those are from newly covered species. Placement analysis is not a count of actual runtime LOS queries or FPS. It does not account for sound wakes, progression, actor state, encounter streaming or movement.
- Full Windows engine linking, SDL settings UI build, actual classic/solid map gameplay, save/reload and full FPS acceptance are pending: the uploaded source snapshots omit the complete repository build root and local native dependencies. The UI change is a string literal only.

#### Run and acceptance

From local repository root, run `python tests/monster_sight_range_test.py` with GCC or Clang in PATH (or `CC` set). Use `--sanitize` on a compiler/runtime supporting ASan+UBSan. The driver extracts current source bodies into a temporary file; if the source structure changes substantially, update extraction anchors, not the expected behavior. No commercial IWAD is necessary for this test. It is not registered into the engine build.

1. Extract only the seven delivered files over the updated repository; retain all other existing source, including the previously accepted SRQ3 patch. Build using the normal VS Code workflow.
2. Run `oku2v31.wad` MAP01 with `-solidmaps`. Disable Adaptive Sight Processing and Large-map Attack Groups for the first isolated comparison. Set Monster Sight Range=Short. Repeat with Off, identical WAD, skill, position, and settings.
3. Enable Performance Tracer (Detailed) and Swarm diagnostics if desired. Compare `SMART AI ... range rejects`, solid sight call/time counters, AI time, frame pacing and responsive movement. The range-reject counter counts rejected candidate attempts, not unique monsters or exact saved rays.
4. Test boss and common monster outside/inside each radius, with clear and blocked LOS; in an ambush encounter verify that out-of-range sound does not cause visual acquisition, while ordinary nonambush hearing and retaliation still work. Ensure active pursuit continues when a previously acquired target exits the radius. Test MAP30 controller activation and spawned monster acquisition. Test settings changes during play, Off, save/reload, and compatibility guards.
5. Accept only if no unintended activation/target loss is observed and performance improves for the intended workload. If monsters wake beyond the radius, determine whether hearing, retaliation, existing pursuit, special scripted targeting or a compatibility guard caused it before diagnosing a bypass.

#### Rollback

Restore the five modified source files from the uploaded baseline or revert the corresponding commit; remove the two newly created files. No config or save migration is required. Off also restores native unrestricted visual acquisition (the other Smart AI settings remain independent).

### 6.3 MFC — Monster Firing Coordination

**Original record:** `PRD_Monster_Firing_Coordination.md` in `HELLFORGE_Monster_Firing_Coordination_Patch.zip`.

Status: implementation and focused tests complete; native gameplay acceptance pending.

#### Objective
Reduce wasted monster ranged attacks against living same-species allies and spread local groups' ranged attack work over simulation tics. Mixed species can still attack and infight. This is an opt-in gameplay/performance policy, not a change to the collision engine, SRQ3 or Universal Monster Sight Range. Preserve the existing `imp_fireball_avoidance` configuration key, default off, and single-player compatibility guard (disabled in network/LAN/deathmatch, demo playback/recording and arcade mode).

#### Source basis
Updated user-uploaded `duct-tape-doom-main.zip` and `platform.zip`. Native firing actions, missile spawn and XY movement, blockmap iterator, Abyssal species matching, special attack call sites, configuration and performance recording were inspected. The authoritative main GitHub README was not verified; no external source is included. The archive omits the existing `weapons/` dependency; compile-only checks used that dependency from a previous user-uploaded source base, unchanged and excluded from this patch.

#### Requirements and implementation
- Cover the 13 stock ranged combat types: Zombieman, Shotgun Guy, Chaingunner, Wolfenstein SS, Imp, Cacodemon, Baron, Hell Knight, Revenant, Mancubus, Arachnotron, Cyberdemon and Spider Mastermind. Include the known Bloody Lost Soul, Hell Revenant, Demon Marine, Abaddon, Azazel, Blood Ghost, Carrionnette, Fleshwizard and Slimeworm ranged actions. Melee, charge, summons, Arch-vile direct damage and progression controllers are not ordinary projectile/hitscan firing and are excluded. Ordinary intentional infighting, frenzy/fury and non-player-directed attacks bypass the coordination policy.
- Use existing species equivalence (`P_AbyssalModuleSpeciesMatch` and native species rules, including Baron/Knight equivalence). Reject predicted interception by a living same-species ally before player contact; preserve useful rocket splash near player, mixed-species interception and ambiguous ties. Hitscan suppression uses the native aim result before firing, without another aim trace. Random pellet scatter is not forecast.
- Separate group attack-start and actual-discharge admissions; each permits two distinct shooters in a 256 x 256 MU XY cell and 128 MU vertical band per four simulation tics. Group keys deliberately exclude species. Preserve a permitted shooter's native multi-shot/burst behavior. Give newcomers priority in the first half of the next window after contention. This is bounded local spatial scheduling, not global clustering or strict round-robin fairness. Adjacent groups are independent and a burst can emit multiple projectiles; it is not a global projectile cap. Hash-table saturation fails open.
- Predict native projectile spawn half-step, horizontal substeps, vertical movement and collision overlap using current actor occupancy. Support fast projectiles up to MAXMOVE (30 MU/tic); include native Mancubus post-spawn spread and near-launch homing/special paths. Revenant and Azazel prediction is limited to near launch. Preserve actual spawn API contracts and recheck before launch. Unsupported/ambiguous aiming (e.g. shadow, tactical target override, injury offsets, unusual projectile physics), altered species infighting and exhausted budgets fail open for obstruction. Patched actor/state definitions bypass the native precheck; explicitly hooked launches remain guarded where supported. World obstacles and future actor movement are not predicted.
- Radius-expanded blockmap corridor search with earliest-hit clipping; no full thinker traversal, extra LOS/solid rays, heap allocation or new save fields. Per-query caps: 256 cells, 1,024 candidate visits, 1,024 estimated flight tics. Aggregate per-tic caps: 8,192 cells, 16,384 actor visits, 2,048 forecast attempts. Do not return a false blocked verdict from incomplete scans.
- Two-tic retry delay after a confirmed blocked start/launch, not a stale geometry-result cache. Actual launch revalidates. At most 16 lateral reposition attempts per tic, using native movement after confirmed preattack obstruction; excludes special/tactical/aggressive/persistent, hazard, float/no-clip and immobilized cases. No new RNG calls in policy; altered attack/movement behavior can change downstream RNG sequence when enabled.
- Fixed 8,192-slot four-probe group tables for each phase and bounded retry table; reset on level/thinker initialization and toggle, forget retry identity on actor removal. No actor pointers dereferenced after expiry. Existing feature off bypasses added policy. Quota constants are implementation defaults, not separate settings.

#### Files
- `linuxdoom-1.10/p_monster_fire.inc`: new policy, prediction, corridor traversal, scheduling and counters.
- `linuxdoom-1.10/p_enemy.c`: native action and chase integration, same-species hitscan aim check, bounded reposition.
- `linuxdoom-1.10/p_imp_avoidance.h`: shared compatibility API and coordination declarations.
- `linuxdoom-1.10/p_tick.c`, `p_mobj.c`: lifecycle reset/forget.
- `linuxdoom-1.10/p_abyssal_modules.inc`, `p_abyssal_harbingers.inc`, `p_abyssal_bloody.inc`: supported special ranged launch hooks.
- `platform/settings_panel.cpp`: renamed Monster Firing Coordination, legacy setting key retained.
- `platform/performance_engine.h`, `platform/performance_trace.cpp`: exclusive time phase and counters.
- `tests/monster_firing_coordination_test.c`, `tests/monster_firing_coordination_test.py`: actual policy and native action-body regression harness.

#### Validation performed
`python tests/monster_firing_coordination_test.py` and `python tests/monster_firing_coordination_test.py --sanitize` passed using GCC-compatible tools. The tests compile actual policy code, extracted native attack action bodies and engine tables with mock blockmap and side effects. 120,000 discrete collision-sample comparisons and 2,500 full corridor searches agree with reference scans. The corridor visited 7,595 cells vs 96,529 for the bounding rectangles in the same synthetic workload (92.1% fewer visits). A 64-shooter mixed group admitted two starts and two distinct discharging shooters per window; tested burst reuse, rotation bias, locality and reset. Native hitscan side effects, melee, rocket, tracer and Mancubus volley checks passed. ASan/UBSan passed. Three engine TUs (p_enemy, p_tick, p_mobj) compiled in normal and DOOM_MONSTER_PROFILING modes (six object compilations), using the unchanged previously uploaded weapons dependency noted above. Full Windows engine linking, SDL UI compilation, actual gameplay and FPS are not verified. Synthetic scan work is not a gameplay speedup measurement. No strict fairness, absolute suppression or exact world-impact prediction is claimed.

#### Acceptance and profiling
Merge patch paths into the existing local repository and build normally. Enable `imp_fireball_avoidance 1` (Monster Firing Coordination). Compare off/on on identical map, skill, spawn position and settings; disable Large-map Attack Groups for isolated measurement. Test dense same-species and mixed groups, Fast Monsters/Nightmare, solid maps on/off, multi-shot attacks, boss encounters and infighting. Verify player-directed ranged attacks are spread while native bursts/melee/progression and explicit infighting remain available. Check blocked launches, budget and overflow counts, projectile/actor population, simulation timings and frame pacing in Detailed Performance Tracer. New CSV fields: `engine_monster_fire_exclusive_ms` and `engine_monster_fire_` counters (`queries`, `cells`, `candidates`, `blocked_starts`, `blocked_launches`, `start_deferred`, `launch_deferred`, `budget_exhaustions`, `unsupported`, `group_reuses`, `retry_deferrals`, `group_overflows`, `repositions`, `blocked_hitscan`). Forecast timing is available in basic and detailed modes; scheduling timing is detail-only. Net CPU/FPS benefit requires native A/B measurement. Quota may make combat less intense; fail-open cases or cell boundaries can permit more attacks than expected.

Rollback: turn the setting off (`imp_fireball_avoidance 0`), or revert these source changes and remove the new files. No configuration or save migration needed.

Git title: Monster Firing Coordination — Same-Species Avoidance and Local Attack Scheduling

Commit: `Coordinate monster ranged attacks and avoid wasted friendly fire`

Patch timestamp: 2026-12-07T04:53:36+13:00 (Pacific/Auckland).

### 6.4 UCAS — Unified Combat Affinity System

**Original record:** `PRD_UCAS_Weapon_Affinities.md` in `HELLFORGE_UCAS_Weapon_Affinity_Patch.zip`.

#### Delivery status

Implementation increment covering the core affinity resolver, WCF identities, special weapon gameplay changes and energy broadphase. This is not completion of every approved future anatomy, presentation and balance-profile feature. Native Windows integration and gameplay acceptance are required.

Source baseline: the latest user-supplied `duct-tape-doom-main.zip` and `platform.zip`, including `weapons/` and `monsters/`. The GitHub main README could not be retrieved; no alternate remote source was used. All code changes were made to the uploaded source. Timestamp: 2026-12-07 10:14:02 NZDT (Pacific/Auckland).

#### Requirements and implementation

* Existing `monster_weapon_vulnerabilities` enables UCAS. No new inventory ammunition pools, no actor layout changes. Existing independent alternative ammunition modes and their configuration remain. UCAS is restricted to local single-player outside Arcade, demo, network and LAN sessions.
* `p_ucas_rules.h`: 18 explicit standard monster profiles, 17 stock and WCF weapon identities. Stable WCF registry IDs 1,2,4,5,6,7,8,9; 3 remains retired. Neutral default for unknown target/attack. Existing `wp_` plasma and rocket values override the proposed corresponding defaults. No resistance below 1x. Species, rarity, verified anatomy and charged-plasma bonuses choose the strongest valid modifier, never multiply together. Native hit protections still apply. Species bonuses do not require sprite rendering; verified criticals do. Existing legacy anatomical/injury rules retained.
* `p_weakpoints.cpp`, `.h`: capture WCF identity at synchronous discharge start; explicit ArcWire contact and NullPoint direct/radial kinds, independent of equipped slot at impact. Existing charged plasma projectile metadata remains authoritative. Fist now has its own damage kind. Native immunity/deflection, target health changes and kill callbacks still run through native damage handling. Standard Lost Soul executions include conventional/charged plasma, BFG, slug, ArcWire and direct NullPoint, not automatic execution of Abyssal carriers.
* AK47: at most three confirmed monster impacts, 100/75/50% game damage retention. Bolt Rifle: at most six, 100/90/80/65/50/35%. Native hit traversal remains authoritative, no extra line attack per victim. Stop on non-monsters, no confirmed damage, obstruction, exhausted count or nested traversal. Shared traversal serial detects invalidation; do not claim complete native callback reentrancy. All penetration needs gameplay validation on sprite/voxel/classic/solid geometry.
* Sniper: verified standard humanoid/Imp/Pinky/Spectre/Revenant head/eligible face hits execute; other verified head/eye/brain hits select 2x–3x, subject to existing balance modifiers. Ordinary body hits retain base 105 damage. Abyssal actors cannot inherit ordinary-species execution. Unverified anatomy never triggers execution. Bolt verified head hits select 3x and confirmed nonfatal biological hits apply severe tier-3 bleeding if Progressive Bleeding is enabled. Existing bloodless/mechanical protections retained; Abyssal flesh variants explicitly allowlisted rather than inferred from carrier.
* Rarity minimums for rare/unique/legendary: AK47 1.25/1.25/1.25; Bolt 1.75/2/2.5; Sniper 1.25/1.5/1.5; SRSG 1.25/1.25/1.25; ArcWire 1.75/2.5/2.5; NullPoint 1.5/1.75/2. Others neutral. Abyssal rarity and body type are distinct; carrier species values are not automatically applied. Existing native NullPoint Legendary doubling is replaced by the UCAS rule while enabled, not stacked.
* SRSG Birdshot: up to 3x close-range ordinary organic-target affinity, decaying through 64/96/128/192/256/320 MU; actual peak is per species. Bolo: base 60 total (two 30-damage traces), 1.5x eligible flesh affinity, immediate tier-3 bleeding when Bolo Enhanced Bleeding and Progressive Bleeding are enabled. Deduplicate severe bleeding per discharge and target. Legacy base 45 and existing escalation when UCAS off.
* NullPoint: tap-release after one sampled attack tic fires a 60-damage shot, charging to 240 at 42 tics, 8–20 cells, 64–192 MU radius, radial maximum 60 at full charge, up to 4x native pull steps with mass falloff. Tap cooldown 8 tics; native 18-tic field lifetime. Absorb hostile missiles crossing the inner radius during attraction; preserve geometry checks and native missile ownership validation. Bosses become eligible for mass-reduced pull, not full-strength teleportation; held actors excluded. Paid fields store expanded mode in previously reserved WE02 word. Old zero-valued fields retain legacy power/radius. Save/load integration and downgrade compatibility not yet tested; use disposable saves for acceptance.
* ArcWire: retain existing distance curve, pair and contact limits. Low tiers up to 2.5x, Arachnotron/Spider Mastermind 3x, Cyberdemon 2.5x, rarity minimums above. All confirmed ArcWire fatalities request the existing thermal melt presentation while retaining ordinary native death actions (forced xdeath callback still limited to previously supported low tiers). Bounded body records increased 64 to 256; visual coverage is subject to renderer eligibility, record capacity and native actor lifetime. Existing permanent Cacodemon/Pain Elemental hazardous-floor grounding retained with its protections; temporary grounding of Abyssal/elite flyers is not implemented.

#### Performance design

* O(1) indexed affinity lookup; integer percentages. No extra sight checks for the affinity rules themselves. Native sprite critical tracing still has its existing cost.
* EndShot exits without global traversal when no affected actors; UCAS processes only accumulated affected actors in first-impact order. This can change reaction RNG ordering relative to legacy single-player behavior; not enabled in multiplayer/demos.
* `p_wcf_spatial.inc`: lazy per-energy-phase actor membership/index pass (one full thinker scan in normal case), fixed bounded storage for 65,536 native actors. Use native blockmap broadphase plus explicitly collected unlinked/out-of-bounds actors; swept ArcWire rectangle inflated by maximum actor radius plus contact tolerance. NullPoint uses local field radius. Sort candidates into original thinker order, then run original exact geometric tests. Membership validates missile owner without per-missile global scan when index is valid. If actor relinking, new thinker insertion, capacity limit or invalid blockmap defeats the snapshot, rebuild on next query or resume native traversal from last visited actor. This is a broadphase optimization, not complete removal of all global work. Native callbacks changing eligibility without link mutation remain a risk; full gameplay stress test needed. No full-game performance results claimed.

#### Reproduction

From repository root on a GCC/Clang Linux or WSL toolchain:

```
python tests/ucas_test.py
python tests/ucas_test.py --sanitize
```

Executed both commands successfully in the implementation environment. Actual `P_WeakpointResolve` linked with isolated game globals and stubbed Abyssal registry lookup, random function and renderer eligibility: table coverage, Lost Soul execution, stock bonuses, special damage channels, immutable synchronous module identity, verified Sniper headshots, absence of unverified execution, rarity, Birdshot falloff, Bolo biological affinity, disabled/network behavior. Pure game-rule tests for penetration, NullPoint charge/radius/cost/pull/absorption. Actual spatial include tested with native-style synthetic blockmap/thinker list, 2,000 randomized query rectangles/sweeps and 26,903 ordered candidate matches, plus snapshot invalidation on move/append and disabled fallback. ASan/UBSan passed both harnesses. `p_map.c`, `p_maputl.c`, `p_pspr.c`, `p_user.c`, `p_inter.c` compiled with GCC; actual resolver compiled and linked with G++17. No full engine/Windows/SDL link, native gameplay, full penetration collision trace, live bleeding lifecycle, save/load round trip, or FPS measurement has been performed.

#### Integration and acceptance checklist

1. Commit local baseline; extract ZIP at repository root. Compile with normal VS Code workflow. Retain existing WCF and fluid ammunition dependencies. Do not overwrite the entire repository.
2. Enable Monster Weapon Vulnerabilities, Enhanced Weak Points for verified anatomy, Progressive Bleeding and Bolo Enhanced Bleeding; enable ArcWire Flight Disruption and Monster Environmental Damage for hazard grounding. Ensure appropriate weapons/modules are available. Off should restore legacy damage/special weapon behavior, except bounded visual cache capacity and no-hit bookkeeping improvements; check live toggle and old saves.
3. Validate Sniper standard Revenant head execution versus torso and Legendary Hell Revenant; verify an unknown/voxel anatomical hit does not execute. Check ordinary Lost Soul plasma kill in sprite and voxel modes. Test UAC Sniper and Bolt with all relevant angles/artwork.
4. Test AK47/Bolt in a row of monsters, with walls, moving doors, solid geometry, noncombat actors and an actor death which spawns or traces. Compare expected retention before affinity; ensure no duplicate hit or through-wall damage. Test actual Bolo/Bolt bleeding on organic, bloodless, mechanical and explicitly eligible Abyssal targets, reapplication once per discharge, expiry and save/load.
5. Test NullPoint 1-tic tap, full charge, low ammo, rapid taps, weapon switch/cancel, boss displacement, wall separation and hostile projectile absorption. Test old and new save/reload with active fields; do not load a new save into a previous binary until compatibility is established.
6. Test ArcWire all native species and Abyssal kills, native death actions/drops/map progression, thermal visual saturation, ordinary hazardous-floor grounding and no grounding on raised solid support. Verify thermal death behavior with each rendering representation.
7. Compare `oku2v31.wad` using identical settings/route and Detailed Performance Tracer, particularly actor processing, ray work and frame pacing during multiple ArcWire pairs/NullPoint fields. No claim of FPS improvement until measured.

#### Deferred approved scope

Full generalized delayed discharge ID/ammunition provenance (explicit special attack family attribution is implemented; ArcWire pairs/NullPoint fields do not yet carry a persistent shared discharge ID); full data-driven per-Abyssal biological/anatomical tables; expanded component masks and injury mechanics; temporary elite flying-monster grounding; new material-specific melt artwork and full voxel melt coverage; new combat-feedback notifications and deduplication across all attacks; user-selectable Legacy/Balanced/Tactical/Custom balance profiles, editable complete table and optional resistances. Existing presentation/status systems are reused rather than replaced. These are deliberately not claimed as complete. Native integration must establish correctness before extending these subsystems.

#### Rollback

Disable `monster_weapon_vulnerabilities` to disable UCAS balance and special enhancements (existing visual/status behavior still depends on its switches); already paid enhanced fields retain their stored expanded mode. For exact source rollback restore modified files from the local baseline commit and remove newly added files/tests/PRD. Keep pre-patch save backups.

Suggested commit: `Add UCAS weapon affinities and special attack mechanics`

## 7. Delivered file manifest

The archive lists below are read directly from the delivered ZIP files. Shared paths may have been changed in more than one sequential package. This report is documentation only; no engine source has been modified or recompiled while preparing it.

### SRQ3 — 10 files

Archive: `HELLFORGE_SRQ3_Solid_Sight_Performance_Patch.zip`

- `map_source.h`
- `map_source.cpp`
- `volume.h`
- `volume.cpp`
- `map_world.h`
- `map_world.cpp`
- `ray_mesh_tests.cpp`
- `solid_ray_srq3_test.cpp`
- `solid_ray_srq3_benchmark.cpp`
- `PRD_SRQ3_Solid_Sight_Performance.md`

### UMSR — 7 files

Archive: `HELLFORGE_Universal_Monster_Sight_Range_Patch.zip`

- `linuxdoom-1.10/p_smartai.inc`
- `linuxdoom-1.10/p_local.h`
- `linuxdoom-1.10/p_enemy.c`
- `linuxdoom-1.10/p_abyssal_environment.inc`
- `platform/settings_panel.cpp`
- `tests/monster_sight_range_test.py`
- `PRD_Universal_Monster_Sight_Range.md`

### MFC — 14 files

Archive: `HELLFORGE_Monster_Firing_Coordination_Patch.zip`

- `linuxdoom-1.10/p_enemy.c`
- `linuxdoom-1.10/p_imp_avoidance.h`
- `linuxdoom-1.10/p_tick.c`
- `linuxdoom-1.10/p_mobj.c`
- `linuxdoom-1.10/p_abyssal_modules.inc`
- `linuxdoom-1.10/p_abyssal_harbingers.inc`
- `linuxdoom-1.10/p_abyssal_bloody.inc`
- `linuxdoom-1.10/p_monster_fire.inc`
- `platform/settings_panel.cpp`
- `platform/performance_engine.h`
- `platform/performance_trace.cpp`
- `tests/monster_firing_coordination_test.c`
- `tests/monster_firing_coordination_test.py`
- `PRD_Monster_Firing_Coordination.md`

### UCAS — 19 files

Archive: `HELLFORGE_UCAS_Weapon_Affinity_Patch.zip`

- `PRD_UCAS_Weapon_Affinities.md`
- `linuxdoom-1.10/p_arcwire_thermal.inc`
- `linuxdoom-1.10/p_inter.c`
- `linuxdoom-1.10/p_local.h`
- `linuxdoom-1.10/p_map.c`
- `linuxdoom-1.10/p_maputl.c`
- `linuxdoom-1.10/p_pspr.c`
- `linuxdoom-1.10/p_ucas_energy_rules.h`
- `linuxdoom-1.10/p_ucas_rules.h`
- `linuxdoom-1.10/p_wcf_energy.h`
- `linuxdoom-1.10/p_wcf_energy.inc`
- `linuxdoom-1.10/p_wcf_spatial.inc`
- `linuxdoom-1.10/p_weakpoints.cpp`
- `linuxdoom-1.10/p_weakpoints.h`
- `platform/scene3d/scene.cpp`
- `platform/settings_panel.cpp`
- `tests/ucas_affinity_test.cpp`
- `tests/ucas_spatial_test.c`
- `tests/ucas_test.py`

## 8. Suggested Git commit history

```text
Fix solid sight reconstruction thrashing with compact ray fields
Apply sight range to all combat monster visual acquisition
Coordinate monster ranged attacks and avoid wasted friendly fire
Add UCAS weapon affinities and special attack mechanics
```

These are the suggested commit messages recorded in the delivery documents, not verified local Git commits. The repository owner should record actual hashes after integration.

---

**End of consolidated report.** All dates in the release timeline use Pacific/Auckland. Historical measurements are preserved with their original workload and limitations.
