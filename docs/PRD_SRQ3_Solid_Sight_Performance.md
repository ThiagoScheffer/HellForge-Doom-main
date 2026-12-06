# PRD — SRQ3: Solid Sight Field Cache and Cold Reconstruction Optimization

**Project:** HELLFORGE Doom  
**Status:** Implemented and validated in standalone C++17 geometry tests; Windows engine integration/playtest pending.  
**Commit:** `Fix solid sight reconstruction thrashing with compact ray fields`  
**Last modified:** 2026-12-07T02:49:24+13:00 NZDT (`Pacific/Auckland`)

## 1. Problem and evidence

The supplied performance incident attributed 7,667.10 ms of an approximately 8,032 ms frame to solid sight. The subsequent volume-index log shows a 2,048-entry resident cache, 35,601 misses and 33,553 evictions by simulation tic 9. Between tics 3 and 4 alone there were 19,684 evictions. The user reported that `-nosolidboundedsight` allowed movement but still ran at about 1 FPS.

Source inspection of the uploaded `HellForge-Doom-main.zip` confirms that `MapWorld::rayMesh()` previously returned null when the bounded mesh budget expired, causing `MapWorld::ray()` to retrieve and reconstruct full collision volumes without an equivalent residency safeguard. Even the unbounded cached path reconstructed cold volumes through the collision cache. The legacy visibility algorithm performs three target-height samples in the uploaded runtime adapter; classic BSP/REJECT processing is bypassed by active solid sight. This PR intentionally does not alter that visibility contract.

The original XY grid generation additionally evaluated each relevant sector outline independently at every grid node. On maps with large/disconnected sector outlines this is expensive on cold cache misses. The old 16,384 ray-tile count ceiling is too small for the measured MAP01 ray working set.

**Evidence classification:** diagnostic timings and counters are user-supplied log/trace evidence; the execution path, thresholds and implementation are source-verified; the benchmark measures the actual WAD topology through a standalone workload; improvement to native game FPS is not yet verified. The remote main README was unavailable, so no documentation claims are attributed to it. No remote source code was used.

## 2. Requirements and non-goals

- Eliminate pristine sight-query pollution of the 2,048-volume collision cache.
- Keep exact original tetrahedral surfaces, triangle order, float values, normals and intersection tests; do not return a false visibility answer merely because an optimization budget is exhausted.
- Retain compact ray geometry under the existing 64–256 MiB configured ray-cache byte limit; allow larger sparse working sets without an arbitrary 16,384-entry ceiling.
- Preserve cut replay, edited-volume protection, sector movement, reset, load, and existing save formats.
- Avoid scanning the enlarged ray cache for every local sector mover.
- No AI throttling, distance cutoff, REJECT-table substitution, change to three sight samples, renderer change, changes to cut geometry, new threads, or changes to save/gameplay settings.

## 3. Implementation

| File | Change |
|---|---|
| `map_source.h`, `map_source.cpp` | Narrow-band XY grid sampling using the original even/odd crossings and exact edge projection/hypot arithmetic. Skip edges incapable of changing the clamped result. Preserve the complete old traversal for unusual coordinates. Cache each column's min/max signed distance and prove uniform air/solid ray-only tiles before allocating a 17³ volume. `rayTile()` can return an unmeshed field or an empty uniform sentinel. Normal collision tiles still have their complete density/base arrays. |
| `volume.h`, `volume.cpp` | Extract one shared cell tessellator from `Volume::rebuildImpl()`. `RayMesh::buildField()` stores exact deduplicated 17-float rows, row IDs and air masks. Mixed cells intersecting the ray's conservatively padded slab are tessellated on demand in original z/y/x order, using the existing triangle intersection arithmetic. Uniform tiles store no triangles or field rows. The conventional compact triangle/BVH path is retained. Unsupported field layouts or coordinates use the existing exact volume path. |
| `map_world.h`, `map_world.cpp` | After bounded sight's four-build/2 ms soft optimization budget is exhausted, construct and retain the compact field rather than repeatedly retrieving a full collision volume. For cold pristine tiles, detach ray reconstruction from collision residency and support revisions. Possible cut overlap retains existing replay and edited-tile behavior. Existing byte limit remains; tile-count cap is 131,072. The sorted ray-key index limits height-change invalidation to overlapping footprints and retains swept-Z/moving-cut conditions. Index maintained on insertion, eviction, invalidation and clear. |
| `ray_mesh_tests.cpp` | Exercise the new entry limit and existing byte budget. |
| `solid_ray_srq3_test.cpp` | Focused regression for exact ray results, density sampling, uniform proof, saturated collision cache, warm reuse, mutation, reset and load. |
| `solid_ray_srq3_benchmark.cpp` | Optional standalone WAD MAP01 replay; supports stride, policy and pass count; prints exact hit-data digest, times, cache statistics. Can compile against the pre-patch source as well. |

### Policy behavior

- Default `BoundedSight`: full compact mesh builds remain subject to the existing soft budget. After exhaustion, new tiles use reusable lazy fields. The soft budget controls *optional mesh construction*, not visibility correctness or a hard frame-time deadline.
- `Cached` (`-nosolidboundedsight`): retains its full compact-mesh behavior; uses accelerated XY sampling and detached pristine reconstruction but not the lazy-field fallback. Do not use this flag for the initial SRQ3 gameplay validation.
- `Adaptive`: existing first-touch promotion and budget fallback policy remains; its cached ray entries can reuse SRQ3 fields, and pristine compact builds are detached. `Legacy` and `ReuseResident` retain existing fallback semantics.
- `RayWork.volumeMisses`/`volumeNs` include detached ray reconstruction; `VolumeCacheStats` reports real collision-cache residency. `meshBuilds` remains full mesh builds only. `budgetFallbacks` now includes newly built compact fields, not repeated volume retrieval for each tile touch. Interpret counters accordingly. No public runtime adapter ABI or save-format change.
- `rayMeshStats().bytes` is an accounting estimate, including conservative container overhead, not full process RSS. Both entry types and the new key-index metadata share the byte budget. The larger count cap is not a larger byte budget.

## 4. Validation performed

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

### Reproducible WAD benchmark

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

## 5. Local VS Code integration and tests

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

## 6. Native playtest and acceptance criteria

1. Use the same DOOM2.WAD, `oku2v31.wad`, MAP01, skill, starting position, renderer settings and `-solidmaps` as the incident. Remove `-nosolidboundedsight` and `-nosolidsightcache` for the primary run. Record cold and warm gameplay with the same detailed profiler used for the initial incident; optional existing switches: `-profilesolidvolumeindex`, `-profilesolidraycache`, `-profilesolidraywork`.
2. Compare frame/tic times, `SolidSight` time, ray volume reconstruction time, actual collision volume misses/evictions, ray-cache residency/evictions, and player movement. Verify the extreme reconstruction/eviction spike is eliminated or materially reduced. Measure at least 30 seconds, including cold first movement and later warm motion. Avoid changing other settings during the A/B.
3. Confirm destruction opens visibility, doors/lifts invalidate only appropriate geometry, floor shields and collision still work, save/load restores damage, and ordinary maps have no regression. Check combat/projectile/environment rays as secondary callers.
4. Native acceptance: no recurring multi-second freezes from the sight cache; responsive movement, materially lower solid sight times, bounded ray-cache accounting, no new LOS/collision or persistence regression. Record actual FPS and frame-time percentiles rather than claiming a fixed FPS target from standalone replay.

## 7. Risks and rollback

- Lazy cell culling uses conservative padded slab intervals and identical triangle arithmetic. Direct tests cover representative ordinary and long/grazing rays, but are not a formal proof for every possible floating-point/degenerate mesh case. The Windows compiler, actual engine flags and game runtime remain to be validated.
- The first cold query can still be synchronous, and other systems (AI, adaptive non-sight fallback, renderer, audio) may remain expensive on slaughter maps. The original legacy/non-sight fallback is intentionally not redesigned in this patch.
- The larger ray entry cap could increase metadata use or invalidation pressure; byte accounting includes conservative extra index overhead, and local mover invalidation now uses the ordered keys. Test sustained movement in dense maps with many movers.
- If regressions occur, keep the user-provided logs, benchmark digests and before/after capture. `-nosolidboundedsight` tests the conventional compact-mesh policy; `-nosolidsightcache` tests the legacy sight path (may be slow). These do not revert the shared XY optimization. Full rollback is reverting this commit in the local repository.
