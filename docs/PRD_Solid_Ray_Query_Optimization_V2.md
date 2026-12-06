# PRD — Solid Ray Query Optimization V2 (SRQ2)

**Modified:** 2026-12-06 21:31 NZDT (Pacific/Auckland, UTC+13)  
**Baseline:** uploaded SRQ1 implementation package (all 24 files verified byte-identical to the working baseline), supplied root geometry and engine source, V3 plus include hotfix.  
**Commit:** `perf: localize solid ray invalidation and bound cold sight builds`

## Problem and acceptance goals

The supplied post-SRQ1 report recorded 5,001 unique retained gameplay frames, P95 26.99 ms, P99 69.59 ms, worst 261.25 ms. Earlier V3 capture: P95 50.42 ms, P99 172.63 ms. Rain/wear requested about 1.83 million rays. In frames containing geometry mutations, the exact environmental result hit rate was about 4.31%, compared with 78.27% in other frames. A sight incident at frame 1827 involved 237 mesh construction attempts and 188.22 ms of build time. These are retained-frame observations, not equivalent deterministic replays; settings and route differed.

Goals: retain exact geometry and ray outputs, remove unnecessary global wear invalidation, limit synchronous compact mesh builds, retain the existing configured mesh capacity, preserve simulation/update cadence, and use loading time for bounded warmup. Targets for comparable MAP14 runs: P95 <=20 ms, P99 <=33.33 ms, worst <=50 ms, no >100 ms frames, and materially improved cache hit rate during localized mutations. These are targets, not guaranteed measurements.

## Implemented architecture

### Spatial mutation journal

`solid_spatial_revision.h`, `map_world.h`, `map_world.cpp`:

- Replace the semantic generation storage with a monotonic mutation-only serial and fixed 256-event journal. Each event holds up to eight conservative XY rectangles. Overlapping rectangles are merged; excess rectangles merge into the final rectangle, which may create false invalidations but cannot drop dependencies. Invalid/unrepresentable bounds conservatively become global. The legacy render revision, column stamps, support/skin stamps, save format and existing cache capacities are unchanged.
- Sector height mutations publish the sector's XY bounds with narrow-band collar. Include every existing cut's conservative replay footprint, because replay depth and permission decisions can depend on distant regions. Old/new anchored-cut positions share XY because they move only vertically. Successful blasts and crumble publish cut footprints; normalized/zero normals have a conservative doubled influence bound, while uncertain normals/bounds fall back to global invalidation. Failed operations do not advance the semantic revision beyond original SRQ1 rules. Reset and successful save restoration invalidate globally. Mesh construction/eviction and volume reconstruction do not mutate the journal.
- Query dependencies deliberately ignore Z. Fraction rays include both XY endpoints plus 80-unit collar (64-unit tile, narrow field band, numerical slack). Edited-point checks include an 8-unit collar. Exact result reuse never depends on approximate ray intersection. Invalid inputs take a conservative path. Journal overflow or full-world mutation forces authoritative reevaluation; validated entries advance their serial. A broad dependency can cause conservative false misses. This is not a spatial hash of geometry and not a per-tile version stamp.

### Environmental and wear caches

`duct-tape-doom-main/platform/solid_environment_ray_cache.h`, `solid_runtime.cpp`, `scene3d/wear.cpp`:

- Keep fixed-capacity 8,192-entry exact six-float ray keys and complete fraction outputs. The optional validation callback consults the journal only when the serial changed. Existing generation-only API remains available and tested. Eligibility remains mapped wear, fraction-only, no point/normal or owner outputs. Other trace callers do not acquire approximate caching. Independent sight result cache stays unchanged.
- Each cached wear support validation (portal, puddle, leak, window drip, runoff, roof) records the actual ray/edited dependencies reached through short-circuit execution and retains the two original sector height pairs. Record exact line flags, sidedef indices/textures and adjacent sector IDs/heights for wallSpan and intersecting barrier lines. Transparent self-referencing lines are recorded too, so a previously transparent intersecting line can become blocking. Static nonintersecting lines need not be tracked. At most eight line metadata records per support entry; overflow makes that validator recompute instead of dropping dependencies. Recheck metadata and original sector heights before local reuse. Global fallback remains for unmapped modes or opt-outs. Outer weather/pane/floor eligibility, glass state, moisture evolution, updates and draw safety checks are not bypassed. Some support sites with many metadata inputs or broad XY dependencies may see limited benefit.

### Cold sight processing and prewarm

`map_world.h`, `map_world.cpp`, `platform/solid_runtime.cpp`, `scene3d/scene.cpp`:

- Add `BoundedSight` policy. Default mapped sight uses resident compact meshes immediately and can build missing ones only within the shared allowance with adaptive general rays: at most four build attempts between `SV_Tick` replenishments and a soft aggregate 2 ms construction/reconstruction allowance. Existing bool overload and explicit `Cached` policy remain compatible. The adaptive demand threshold and original exact volume fallback remain; no skipped queries, approximate LOS, deferred gameplay decisions or scheduler changes. One synchronous build may exceed 2 ms, and exact fallback may still reconstruct cold volumes. The soft budget is not an end-to-end frame deadline.
- Loading-only `SV_PrewarmRays()` called once at the existing `startLevel()` scene boundary. Prioritize player-near XY/Z tiles, then already resident nonempty volumes. Cap 16 build attempts and soft 12 ms total, including reconstruction; log attempts and elapsed milliseconds. No background worker or new persistent cache. Uses existing configured 256 MiB (or lower configured budget) and 16,384 mesh entry cap. Warmup may do little work if a single cold build is expensive; does not promise full MAP14 prewarm.
- Narrow mesh invalidation only when the world contains no cuts and sector bounds are known: use the swept floor/ceiling vertical bands plus 8-unit collar within the original XY footprint. Damaged maps retain original broad all-Z mesh invalidation. This restriction is deliberate; replayed damage and depth/permission interactions need stronger proof before narrower mesh eviction is safe. Existing volume invalidation and rendering paths unchanged.

### V3 diagnostics and controls

Keep schema_version 3, set srq_version 2. Existing SRQ1 fields remain. New detailed CSV counters use the existing `engine_` prefix:

- `engine_srq_environment_local_hits`, `engine_srq_environment_local_invalidations`, `engine_srq_environment_global_invalidations`, `engine_srq_environment_journal_overflows`: status of matching exact environmental keys after a generation change. These are not all cache hits/misses; use the original `srq_result_hits`/`srq_result_misses` for total eligible requests.
- `engine_srq_wear_support_validations`, `engine_srq_wear_support_reuses`, `engine_srq_wear_portal_calls`, `engine_srq_wear_runoff_calls`, `engine_srq_wear_puddle_calls`, `engine_srq_wear_roof_calls`, `engine_srq_wear_leak_calls`, `engine_srq_wear_window_calls`: support cache evaluations/reuses; per-category calls count validator executions, not individual rays.
- `engine_srq_sight_mesh_builds`, `engine_srq_adaptive_mesh_builds`: query-attributed build attempts (the latter groups non-sight general rays); `engine_srq_mesh_budget_fallbacks`: missing-mesh visits when shared allowance is exhausted. These counts exclude loading-only warmup. Basic/invalid frames export blank new detail fields. Existing exclusive timings still account for main-thread work without double-counting.
- Prewarm cost is reported at the loading boundary in `last-game.log`: `[SOLID RAY SRQ2] prewarm_builds=... prewarm_ms=...`, not in retained gameplay CSV. This avoids treating loading cost as gameplay latency.
- Retained/export storage estimate tested at 30,036,480 bytes (~28.65 MiB), inside existing 32 MiB static bound. Existing history and incident limits unchanged. Spatial journal/metadata arrays are bounded additional bookkeeping outside the tracer storage estimate. No change to the configured mesh memory budget.

Startup reports `[SOLID RAY SRQ2] spatial=1 bounded_sight=1 shared_builds=4 soft_budget_ms=2 narrow_invalidation=1` under normal optimized settings. Existing SRQ1 flags remain. SRQ2 opt-outs:

- `-nosolidspatialraydependencies`: return to global-generation result and support validation, with no local metadata tracking.
- `-nosolidboundedsight`: restore original unbounded sight mesh policy and count-only general adaptive budget.
- `-nosolidrayprewarm`: disable loading prewarm.
- `-nosolidnarrowrayinvalidation`: retain broad mesh invalidation on height mutations.

All four provide an SRQ1-like policy comparison with the new executable. Not byte-identical V1: journal recording and new instrumentation remain. Existing `-nosolidsemanticrevision` disables spatial dependency use and `-nosolidsightcache` disables mesh acceleration/prewarm as before. Master opt-out disables the new runtime optimizations. No build-system changes required for the header-only addition.

## Validation performed

Using uploaded implementations with g++ C++17/gcc C11, no external repository source:

- `tests/solid_ray_optimization/test.cpp`: existing semantic generation, exact adaptive parity, cache eviction, exact keys and global invalidation regressions passed. Count-only batch test explicitly disables the time allowance for deterministic assertions.
- New `tests/solid_ray_optimization/spatial_test.cpp`: journal current/local/global/overflow states, rectangle capacity fallback, nonfinite bounds, distant/local height and blast changes, retained exact fractions, cache residency, reset/load invalidation, cut-free vertical-slice retention, exact hit/miss/distance/point/normal comparisons against freshly reset reference geometry across floor/ceiling sweeps and closure/reopening, shared four-build limit, zero time allowance, exact fallback and loading prewarm passed.
- Existing `ray_mesh_tests.cpp` and `map_world_tests.cpp`: passed, including existing anchored damage, crumble, save/load, malformed-save atomicity, liquid protection and cache storage checks.
- V3 actual exporter/clock tests: separately passed, including C bridge, eight production relative include paths, timing conservation, nested scopes, boundary resets, incident classifications, new SRQ2 counters in CSV, schema 3 / srq_version 2 JSON, blank basic/invalid detail fields and retained/export budget. Combined runner reached all four geometry PASS lines before the environment's command timeout; the V3 runner was executed separately to completion.
- Actual `solid_runtime.cpp` and `scene3d/wear.cpp` passed C++17 syntax checks with temporary test-only declarations for missing weapon and SDL dependencies; only pre-existing warnings. `scene3d/scene.cpp` full syntax check is blocked by absent original `assets/toasty/portrait.h`. The loading-boundary declaration/call was reviewed. No full Windows/MSVC build, live SDL3/Vulkan integration, actual wear visual parity, stutter reduction, or profiler-overhead claim. Exact wear metadata capture is source-reviewed and syntax-checked; its real game behavior still needs door/glass/switch/texture regression tests. No synthetic throughput benchmark is claimed for V2.

## Integration and next capture

Extract at repository root above `duct-tape-doom-main`, with SRQ1 and V3 hotfix installed. Rebuild dependent translation units. Verify startup SRQ2 line and `srq_version: 2` in session JSON. Keep graphics, weapons, save, weather, route and tracer settings constant. Repeat MAP14 with rain, moving doors, glass and destructible geometry, reload same save, then compare warm and cold separately. Export complete report plus log. Compare retained percentiles/rates, wear validations versus reuses, local cache hit/invalidations, journal overflows, sight builds and budget fallbacks, cold volume reconstruction, and loading prewarm cost. Examine any residual long frames before attempting further optimizations. For visual correctness test opening/closing doors, lifts, runoff/puddles, changing glass and switch textures, local destruction, save restore and map changes. Opt out independently if a regression appears. GPU execution remains unavailable. Do not reduce graphics or alter gameplay to mask a stall.
