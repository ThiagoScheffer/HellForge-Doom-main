# HELLFORGE — Performance Optimization and Scalability

**Development record:** Smart Visibility M1–M3.1c and Solid Sight Acceleration 3.0a  
**Status:** Optimization cycle closed; consolidated default-on source delivered; final combined Windows build acceptance pending  
**Benchmark map:** Oku (`oku2v31.wad`, MAP01)  
**Engine build label:** `2026.11.15.6`  
**Evidence period:** 28–29 November 2026 (launcher timestamps in UTC, test workstation in New Zealand)  
**Suggested repository location:** `docs/changes/PERFORMANCE-OPTIMIZATION.md`

## Contents

- [1. Executive summary](#1-executive-summary)
- [2. Engineering objectives and scope](#2-engineering-objectives-and-scope)
- [3. Baseline investigation](#3-baseline-investigation)
- [4. Smart Visibility implementation](#4-smart-visibility-implementation)
- [5. Solid Sight Acceleration 3.0a](#5-solid-sight-acceleration-30a)
- [6. Benchmark results and interpretation](#6-benchmark-results-and-interpretation)
- [7. Final activation policy](#7-final-activation-policy)
- [8. Source integration and maintenance](#8-source-integration-and-maintenance)
- [9. Diagnostics and regression testing](#9-diagnostics-and-regression-testing)
- [10. Acceptance criteria and known limitations](#10-acceptance-criteria-and-known-limitations)
- [11. Deferred optimization opportunities](#11-deferred-optimization-opportunities)
- [12. Evidence and reproducibility](#12-evidence-and-reproducibility)

## 1. Executive summary

HELLFORGE's massive-map performance investigation identified two independent scalability problems: the renderer prepared geometry and actor presentation data for large parts of the map that could not contribute to the current camera view, and the native solid-world sight system repeatedly reconstructed and queried spatial geometry while monsters attempted to acquire a target.

The implemented changes progressively eliminate unnecessary CPU work without intentionally reducing rendering quality, changing the native simulation rate, deleting remote actors, or changing monster intelligence. The project retains the full map and native actor population; presentation eligibility determines which records and geometry must be processed for a particular view.

The final consolidation enables the runtime-tested regional world, actor and prop optimizations and indexed volume-cache eviction by default, subject to their existing eligibility checks. The hierarchical frustum experiment remains opt-in because an independent performance gain was not established. Profiling and expensive verification remain optional.

### Headline results

| Workload | Reference | Optimized result | Reduction |
|---|---:|---:|---:|
| World triangles, no world culling → regional path | 151,382 | 732 | 99.52% |
| World triangles, existing frustum → regional path (M2 A/B) | 63,036 | 732 | 98.84% |
| World geometry CPU stage (M2 A/B median) | 10.557 ms | 6.435 ms | 39.05% |
| Full actor lighting records, full-population preparation → M3.1c | 27,412 | 2,803 | 89.77% |
| Active presentation jobs (M3.1c A/B) | 6,172 | 2,803 | 54.58% |
| Outer actor CPU stage (M3.1c A/B median) | 13.1755 ms | 11.0585 ms | 16.07% |
| World geometry + outer actor CPU stage (M3.1c A/B, paired-sample median) | 19.8735 ms | 17.6485 ms | 11.20% |
| Volume eviction linear scan visits (matched simulation tic 2) | 104,163,328 | 0 | 100% |
| Verified indexed eviction selections | 71,686 | 0 mismatches | Exact candidate agreement in captured verification run |

**Interpretation:** these are measurements from separate, specific Oku runs. They are not a single end-to-end benchmark, universal performance guarantees, GPU execution timings or demonstrated FPS improvements. In particular, the 89.77% record reduction includes the existing frustum filter as well as the new regional filters and compact record preparation. No claim is made that every rejected actor would otherwise have produced visible pixels.

The final policy patch does not introduce another optimization algorithm. It activates previously delivered code. Full visual equivalence, a comprehensive WAD compatibility suite, and a clean performance capture of the final combined build remain outstanding.

## 2. Engineering objectives and scope

### 2.1 Design principles

1. Preserve DOOM gameplay, WAD compatibility and HELLFORGE's immersive presentation features.
2. Separate the loaded world and native simulation from per-camera rendering work.
3. Prefer conservative rejection, exact cache reuse and removal of redundant work over arbitrary distance culling or AI throttling.
4. Retain off-camera lights, actor state, required presentation maintenance, effect links and sound/gameplay behavior.
5. Fail open to the established rendering path when the optimized path cannot establish eligibility.
6. Preserve independent disable switches and optional diagnostics for troubleshooting.
7. Measure workload counts and CPU stages independently from frame intervals, simulation throughput and GPU execution.

### 2.2 Scope of this cycle

| Milestone | Purpose | Final state |
|---|---|---|
| M1 | Ordered hierarchical XY frustum selection and BSP diagnostics | Opt-in; equivalence sampled, speedup unproven |
| M2 | Conservative disconnected-region world geometry selection | Default-on, guarded |
| M3 | Regional monster presentation rejection; compact lighting dispatch | Default-on, guarded |
| M3.1a | Compact actor metadata / lighting payload separation and wound no-op shortcut | Default-on, guarded |
| M3.1 MSVC hotfix | Correct generic lambda record selection for Windows compiler | Incorporated |
| M3.1b | Regional eligibility for selected liquid-sector monsters | Default-on, guarded |
| M3.1c | Regional eligibility for selected pickups and simple decorations | Default-on, guarded |
| Solid Sight 3.0a | Indexed eviction of unedited solid-world volume tiles | Default-on in existing solid-map mode |
| Final consolidation | Default activation and common rollback policy | Source delivered; combined build acceptance pending |

Not included: world streaming, generalized portal occlusion, a persistent GPU world-mesh rewrite, new monster AI policies, changes to sight answers, expanded cache budgets, save-format changes, mandatory adaptive quality reduction or changes to the F4 configuration UI.

## 3. Baseline investigation

### 3.1 Oku workload

Oku MAP01 is a useful stress case because the player begins in a small enclosed area while a massive population and geometry set exist elsewhere in the map. The raw WAD and historical captures show:

| Metric | Value |
|---|---:|
| WAD thing placements (all placement flags) | 27,700 |
| Native profiling mobjs | 27,671 |
| Native eligible monster population | 23,216 |
| Native eligible population beyond 2,048 units | 23,163 |
| Sectors | 3,797 |
| Linedefs | 24,023 |
| Sidedefs | 38,295 |
| Subsectors | 15,968 |
| Generated floor triangles at level preparation | 49,532 |
| Boom scrollers | 238 |
| Glass panes | 32 |
| Render-stage actor records in later tests | 27,412 |

These counts describe different layers of the engine and different captures. Raw thing placements, native thinkers, counted monsters, actor metadata records, and submitted triangles must not be treated as interchangeable quantities.

The historical performance trace recorded the starting camera at `(8832, -4736, 41)`, yaw 90°, pitch 0°, sector 3719. WAD topology analysis and later runtime region diagnostics identify a static connected component of 12 sectors, 93 subsectors, 100 referenced linedefs and 28 one-sided boundary lines. The component's numeric representative ID is 3718 in the runtime selector; this is not the camera sector ID. The world component's approximate XY extent is 640 × 640 map units. The renderer's conservative retained set is slightly larger than the topological component because overlapping geometry must be kept.

### 3.2 Why the existing renderer did too much work

The original `platform/scene3d/geometry.cpp` applies a world frustum to floor and wall bounds. A frustum is an angular/positional eligibility test, not a proof that a surface is visible through opaque intervening walls. It may accept geometry behind a wall or in a disconnected room. The existing XY projection is intentionally conservative, with a later 3D bound test for suitable surfaces.

The initial floor pass traverses all subsectors. The wall pass traverses all linedefs and performs material and lighting maintenance even when vertex generation is rejected. The actor pass traverses sector thing lists, interpolates positions, constructs job records and then applies sprite visibility tests. The original sprite predicate focuses on ordinary living monsters and retains several special presentation categories.

The existing `visibleLeaves()` traversal provides front-to-back BSP/angular occlusion information for reflection selection and automap discovery. Its diagnostic output suggests much stronger rejection in the starting room, but it is not a verified general-purpose visibility set for arbitrary pitch, sky, transparent materials, reflections or destructible geometry. M1 therefore does not use that mask to remove main-camera geometry.

### 3.3 Historical renderer performance

The earlier renderer archive `1795874940867652900-1.zip` recorded a stationary-camera incident on MAP01. Its `summary.txt` reports approximately 38.797 FPS over the incident, with a retained incident-sample median of 23.4245 ms, p95 36.7907 ms, p99 41.979 ms and peak 242.2459 ms. The incident retains 400 samples out of 788; these downsampled quantiles differ from quantiles of the full frame history.

A separate analysis of the 788 eligible history frames gives a median near 23.383 ms. The worst frame contained approximately 235 ms of renderer preparation, including roughly 218.571 ms of relight work. That spike motivates future relighting work, but relighting algorithms were not modified in this cycle.

The capture used Vulkan, Intel Arc 130T GPU, FIFO VSync, 2304 × 1440 render resolution and 3072 × 1920 output resolution. GPU execution timing was unavailable (`unsupported_sdl_gpu_api`). CPU submission/encoding measurements must not be interpreted as GPU execution times.

### 3.4 Historical native simulation performance

The native archive `WAD run 1.zip` contains four expensive thinker tics within a wider 75-tic diagnostic window. Main-thread scopes show:

| Scope | Calls | Inclusive duration |
|---|---:|---:|
| Thinkers | 4 | 66.286252 s |
| Mobj | 110,684 | 66.281528 s |
| Player search | 11,484 | 66.224500 s |
| Sight | 17,471 | 66.221215 s |
| Solid sight | 17,471 | 66.216590 s |

Solid sight represented approximately 99.895% of thinker inclusive time in that historical capture. The scopes nest; adding their inclusive durations would double-count the same work. The recorded maximum individual solid-sight query was approximately 238.424 ms. Almost all sight results were blocked (17,470 of 17,471); all recorded searches were player acquisition, not feeding or tactics.

This identifies a simulation bottleneck independent of presentation. The new renderer filters cannot by themselves resolve it. Later startup-room captures frequently remain at a constant `leveltic` while renderer diagnostic samples advance; that observation warrants native profiling, but does not alone prove the current cause of a stall.

## 4. Smart Visibility implementation

### 4.1 M1 — Ordered hierarchical frustum selection

**Files:** `duct-tape-doom-main/platform/world_frustum.h`, `scene3d/geometry.cpp`, `scene3d/internal.h`, `scene3d/scene.cpp` (scene3d paths relative to platform).

`OrderedBoundsTree` builds a hierarchy over contiguous original subsector index ranges. Each node stores the union of descendant floor bounds; leaves contain a small group of indices. If the original conservative XY frustum excludes a node's union, the whole subtree can be skipped. Surviving leaf indices are tested with the original predicate and emitted in original order. Invalid bounds prevent unsafe bulk rejection. Tree state is cleared with the level geometry lifecycle (`worldVisibilityShutdown()`).

The optional verification path compares the complete ordered result to the original linear selection. A mismatch uses the original candidate list. The BSP diagnostic is read-only: it reports candidate counts but does not drive geometry rejection. M2, when active, overrides the M1 floor candidate list; M1 verification does not verify M2.

Oku measurements: 7,825 original XY survivors out of 15,968 subsectors; 92 diagnostic BSP leaves (all in the XY set) touching 100 lines and 12 sectors. All 42 eligible verification samples in Test B passed. Typical hierarchy selection took approximately 0.087 ms; verification added work. Geometry medians were 10.464 ms (A) and 10.953 ms (B with verification). No standalone runtime speedup was established, so M1 remains opt-in.

### 4.2 M2 — Disconnected-region world geometry selection

**Files:** `platform/region_visibility.h`, `platform/scene3d/geometry.cpp`.

M2 builds a static disjoint-set topology from all two-sided sector connections, irrespective of whether doors or other movers currently close the opening. Treating potentially open connections as connected prevents current door state from creating an unjustified permanent separation. This is not a portal-visibility solution within a connected component.

For the current camera component, the selector:

1. Collects member subsectors and linedefs and builds a conservative XY envelope.
2. Keeps all other geometry whose bounds overlap the envelope, including a margin; unknown bounds are retained.
3. Validates actual camera coordinates, BSP leaf membership and the generated floor polygon.
4. Checks the camera height and distance from boundary edges.
5. Requires an oriented, closed, one-sided boundary with currently loaded opaque middle textures and valid vertical spans.
6. Falls back for invalid topology, unsupported height transfers, sky floors, ambiguous camera placement, a whole-map selection or excessive boundary validation workload (more than 2,048 boundary lines).
7. Applies the existing XY/3D frustum logic to retained geometry where applicable.

The selector does not load textures solely to make culling eligible. Boundary material and height checks are refreshed at runtime. Component selection is cached by level and component. The overlap envelope prevents rejecting geometry merely because its ownership differs from the camera component.

The existing world-culling safeguards remain in force: loading, pending bakes, glass captures, relevant reflection modes, global digging, dig meshes, solid cuts, invalid bound arrays and other unsupported cases can bypass this optimization. Alternate solid-scene rendering remains on its original path. Director views also have a regional fallback.

**Important:** the wall loop still visits every linedef. Global flat-light collection, wall material tracking and wall-light contribution collection remain intact, including region-rejected walls. Only geometry eligibility changes. This preserves off-camera emitter contributions but limits the recoverable CPU time.

The algorithm relies on the existing renderer's sky/depth and boundary assumptions. Runtime guards reduce risk but are not a formal proof for every custom WAD, surface-damage path or malformed topology.

### 4.3 M3 — Regional actor visibility and compact lighting dispatch

**Files:** `platform/actor_region_visibility.h`, `platform/scene3d/geometry.cpp`.

M3 adds two related but distinct operations:

- **Compact dispatch:** build an ordered index list of surviving jobs so lighting workers do not receive already rejected entries. All original records and presentation iteration order remain intact.
- **Regional monster rejection:** extend the existing sprite selection by checking conservative artwork/shadow bounds against the retained region envelope. The actor must be in another disconnected component and its full conservative XY footprint must be disjoint from that envelope.

The actor envelope expands the regional envelope to account for retained overlapping floor and wall geometry. Bounds are based on actual sprite patch dimensions and offsets, not collision radius alone. Unknown/invalid bounds fail open. The dry-monster allowlist covers selected pristine ordinary living monsters with rotating sprites. Special actors (including Arch-vile), injured/posed/deformed presentations, voxel replacements, corpses, missiles, unsupported flags and other incompatible conditions retain their existing processing. M3 initially retained liquid-sector actors as well.

Additional regional actor rejection requires an actually applied M2 region, enabled sprite filtering, and a supported primary camera. Mirrored views, active reflections, beam/flashlight paths, director views and secondary effects views keep their original safeguards. Standalone compact lighting dispatch can still operate when ordinary sprite filtering rejects jobs independently of regional rendering.

The full ordered record list remains available for effect-link resolution. Early visual callbacks, decoration ambience callbacks and required wound/image maintenance are retained. The engine's worker completion barrier remains before drawing. Native actor state, thinkers, movement, damage, pickups, light collection and collisions are not modified by this selection.

### 4.4 M3.1a — Compact actor preparation

**Files:** `platform/actor_presentation_jobs.h`, `platform/scene3d/geometry.cpp`, `platform/scene3d/internal.h`, `platform/scene3d/wounds.cpp`.

M3 reduced the active jobs but originally still allocated a complete `ThingLighting` record for every actor. M3.1a separates a lightweight `ActorPresentation` record from the larger lighting payload. In the tested Windows build, the records measured 32 bytes and 312 bytes respectively.

```text
All actors in sector lists
  -> ordered ActorPresentation metadata
  -> ordinary frustum and regional eligibility checks
  -> full ThingLighting payload only for survivors
  -> ordered parallel/serial lighting calculation
  -> original actor order: survivor rendering or required maintenance
  -> global actor-linked effects
```

The packed lighting records retain original survivor order and are consumed sequentially during drawing. The dedicated verifier compares metadata fields and record order; it fails loudly on a mapping error rather than silently drawing a wrong actor. A separate `-verifylightthreads` option checks serial/parallel lighting equivalence.

The full-record control remains available and is used when the compact regional path is unavailable. M3.1a inherently compacts lighting dispatch even when standalone M3 dispatch is disabled.

#### Wound maintenance optimization

The existing `woundView()` gate is factored into `woundViewRequired()`. The renderer may bypass rejected-actor wound placement calculations only when this exact shared predicate says that the original call would not register a surface, and only after preserving the original image-cache lookup. This is not lazy reconstruction of gameplay hit surfaces. When registration is required, original placement work remains.

In the initial M3.1a tests, `wound_noops=0` because rejected living monsters required maintenance with the tested configuration. Later prop rejections activate the shortcut for actors that do not require wound surfaces. This distinction matters: the initial speedup was not evidence that wound placement had been eliminated for all remote monsters.

The original `woundView()`/critical-surface behavior must be preserved: recent drawn surfaces can influence gameplay hit-location/weak-point information. Removing remote surface updates without an equivalence audit is not an accepted optimization.

#### MSVC compilation hotfix

The first M3.1a source caused MSVC errors C2131 and C2440 around lines 1806/1810, involving a nested generic-lambda-dependent `if constexpr` and an invalid `ActorPresentation` to `ThingLighting&` conversion. The hotfix moved compile-time record selection directly into the outer generic actor-processing loop:

```cpp
const ThingLighting *lit;
if constexpr (std::is_same_v<Record, ActorPresentation>) {
    // Verify ordered survivor mapping when requested.
    lit = &lightingJobs[drawIndex++];
} else {
    lit = &item;
}
```

The final source includes the actual mapping verification checks. The snippet above is abbreviated. The hotfixed engine subsequently compiled and produced the runtime logs under binary `5fae85b672a8`. Unrelated C4244 warnings were not addressed by this hotfix.

### 4.5 M3.1b — Selected liquid-sector monster visibility

**File:** `platform/scene3d/geometry.cpp`.

The existing sprite filter deliberately excludes actors in liquid sectors because their presentation may require vertical immersion and procedural liquid collars. M3.1b does not remove that original frustum safety check. It adds an independent regional eligibility path for selected ordinary living monsters in valid liquid sectors.

The path retains prior state/artwork restrictions, requires a different disconnected component and disjoint conservative artwork/shadow bounds, and retains actors within 1,026 map units of the camera (the existing 1,024-unit collar range plus a margin). Coated/charred special artwork retains the original path. For region-rejected liquid monsters, the original `sinkInLiquid()` footclip calculation is reused in wound-surface maintenance with collar emission disabled. Original image access and early callback paths are retained.

Runtime evidence identifies 1,474 additional rejected liquid actors from a population of 3,263 liquid fallback actors in Test B. It leaves 1,789 liquid exceptions for the tested scene. The remaining population is not assumed safe to reject; the diagnostic counters do not provide a full per-reason classification for all retained actors.

### 4.6 M3.1c — Selected pickups and simple decorations

**File:** `platform/scene3d/geometry.cpp`.

M3.1c targets supported ordinary nonemissive pickup sprite families and a deliberately narrow decoration type/artwork allowlist (columns, stalagmite and tech pillar). It requires consistent native flags and spawn artwork, excludes unsupported roles and actor states, and preserves all earlier camera and region constraints. Unknown art, invalid data, voxel replacements, biological decorations, lamps/torches, glowing pickups, liquid props, nearby actors and incompatible presentations remain on the original path.

`regionalPropKind()` classifies supported categories; `regionalPropCandidate()` validates the current sprite dimensions/offsets, conservative radial XY extent, shadow reach, regional separation and special-presentation conditions. The camera-distance protection remains 1,026 map units. The radial footprint is conservative across billboard yaw and does not infer visual size solely from the actor's collision dimensions.

The feature changes presentation selection, not item collection, respawning, collision, animation-state progression or native actor lifecycle. Original ordered metadata, early visual callbacks, image-cache access and decoration ambience callbacks remain present.

In the matched Oku comparison, 3,310 pickups and 59 decorations were additionally rejected. All 3,369 new prop rejections qualified for the existing compact-path wound no-op shortcut. This is the strongest measured incremental actor-stage improvement in this cycle.

## 5. Solid Sight Acceleration 3.0a

### 5.1 Existing native sight architecture

The uploaded `duct-tape-doom-main/linuxdoom-1.10/p_sight.c` calls `SV_Sight(t1, t2)` before the classic REJECT table and BSP traversal. When solid sight returns a supported result, that result is returned directly. Classic REJECT is therefore not an unconditional prefilter for this mode. In destructible geometry, blindly applying classic REJECT could incorrectly block visibility through a new opening.

The uploaded `platform/solid_runtime.cpp` uses the solid-map geometry adapter, and its sight implementation can test three target heights. `MapWorld::ray()` traverses spatial tiles and uses the compact ray-mesh cache when applicable. Mesh cache misses can require full tile density/mesh reconstruction. The pre-existing exact negative sight-result cache is separate from the ray-mesh cache. Sector height changes, excavation and collapse invalidate sight results through existing mutation paths.

The classic idle-search reuse implementation in `p_swarm.c` deliberately excludes solid maps, solid lab and the specified digging modes. No restrictions in that implementation were relaxed in this cycle. The goal is to accelerate existing work, not to skip native thinkers or change AI decisions.

### 5.2 Problem: linear volume eviction

`MapWorld` maintains separate volume and ray-mesh caches. In the original `MapWorld::tile()` path, a miss with at least 2,048 resident volume tiles triggers a search across all resident tiles to find the oldest unedited one:

```cpp
for (auto it = cache.begin(); it != cache.end(); ++it) {
    if (!it->second.edited &&
        (oldest == cache.end() || it->second.used < oldest->second.used)) {
        oldest = it;
    }
}
```

Edited tiles are protected. Because the original cache is ordered by tile key, equal timestamps implicitly favor the lexicographically first key. The original threshold is a single-victim policy, not a strict total capacity guarantee when edited entries cannot be evicted.

On Oku, repeated volume misses produced more than one hundred million scan visits in the first two measured simulation tics. This was a concrete redundant-work opportunity, separate from the cost of reconstructing geometry or intersecting rays.

### 5.3 Ordered index implementation

**Files:** repository-root `map_world.cpp`, `map_world.h`, `volume_eviction_index.h`; `duct-tape-doom-main/platform/solid_runtime.cpp`.

`VolumeEvictionIndex` maintains an ordered `std::set` of `(last-use stamp, tile key)` pairs for unedited tiles. Selecting the first pair produces the same oldest-candidate ordering as the original scan. Recency changes use a C++17 node-handle extract/reinsert where possible. The selected key is resolved back to the volume cache before eviction.

The index is maintained during tile requests, update/reconstruction, sector invalidation, reset and load. It does not alter the volume data or the ray-traversal algorithm. The original 2,048 threshold, edited-tile protection and single-victim behavior remain unchanged.

| Operation | Original eviction path | Indexed path |
|---|---|---|
| Choose oldest eligible candidate | O(N) scan | O(1) access to ordered minimum, followed by cache lookup |
| Cache lookup / candidate removal | Ordered map operations | Ordered map and set operations |
| Recency updates | Update timestamp | Update timestamp and ordered index (O(log N)) |
| Edited entries | Excluded during scan | Excluded from index; checked before eviction |
| Verification | Original algorithm | Optional comparison against original algorithm |

The index consumes additional memory and requires bookkeeping on access/update. The benefit depends on eviction frequency; the change does not make tile reconstruction free.

`volumeVictim()` retains the original scan as fallback. A detected invalid selected entry or optional verification mismatch disables indexed eviction for the process and uses the original scan. The runtime verifier compares complete victim selections, including an empty result. Without verification, structural checking of a returned victim does not prove that the index contains every eligible tile; this is why mutation/lifecycle regression coverage remains important.

### 5.4 Cache policy after source consolidation

The existing ray-mesh cache is separate from the volume index. Its normal budget
is now 128 MiB, with `-solidraycache64`, `-solidraycache128`, and
`-solidraycache256` choices and the existing 16,384-tile cap. If conflicting
capacities are supplied, the smallest explicit choice wins. The negative
sight-result cache remains opt-in pending real-map result-equivalence and
mutation-coverage validation. Previously implemented reconstruction/mesh paths
are enabled by default under their existing eligibility checks. `-nosmartoptimizations`
restores the ray cache to 64 MiB and disables these newly consolidated paths.

The new index is configured automatically only when the engine initializes its existing solid-map world. It does not turn on `-solidmaps`, force destructive geometry, or change the game's selected gameplay mode.

## 6. Benchmark results and interpretation

### 6.1 Measurement methodology

The tables below are derived from the supplied local benchmark logs and archives. For M2 and later renderer comparisons, retain diagnostic groups whose regional selector reports `reason=ready`, exclude the first ready group to remove region initialization, and take the median across the remaining groups. For M1, retain all eligible frustum-verification groups. Match each diagnostic group to the first subsequent world-visibility and lighting-stage records. Do not treat repeated messages with the same game tic or overlapping trace contexts as independent equivalent tests.

There are two different actor timings in the logs:

- **Inner actor total:** `[SMART ACTORS] total_ms`, covering actor collection, filtering, lighting and drawing/maintenance in the instrumented actor block.
- **Outer actor stage:** `Lighting stages ... actors`, covering the wider actor stage, including work outside that inner block.

These are nested measurements; do not add them. World geometry and outer actor stages are separate. A combined median is calculated from the per-group sum, not from the sum of independently calculated medians. Diagnostic timing is CPU-side. The `draw_ms` field includes maintenance, callbacks and effects, not simply GPU draw calls.

For percentile values, use linear interpolation over the selected diagnostic samples. These sample quantiles are not full-frame quantiles. The selected samples are not a uniform independent sample of gameplay. Initial runs may have cold persistent lighting caches; steady-state selection excludes loading, but cannot eliminate all cache/warm-up or run-to-run differences.

### 6.2 M1 and M2 results

| Metric | M1 control | M1 verification |
|---|---:|---:|
| Engine binary identifier | `db942cd19966` | `db942cd19966` |
| Eligible samples | 23 | 42 |
| World triangles | 63,036 | 63,036 |
| XY survivors | 7,825 | 7,825 |
| Diagnostic BSP leaves | 92 | 92 |
| World geometry median | 10.464 ms | 10.953 ms |
| Ordered candidate verification | Not requested | 42/42 passed |

The verification run has additional work and different simulation tic/cold-warm state. M1 is not promoted on these timings.

| Metric | M2 diagnostics only (A) | M2 applied (B) |
|---|---:|---:|
| Engine binary identifier | `167661b18fc3` | `167661b18fc3` |
| Steady samples | 20 | 29 |
| Retained subsectors after selection | 7,825 | 95 |
| Retained linedefs after selection | 9,133 | 95 |
| World triangles | 63,036 | 732 |
| World geometry median | 10.557 ms | 6.435 ms |
| Outer actor stage median | 15.9365 ms | 15.447 ms |
| Median regional selector time | 0.012 ms | 0.012 ms |

The raw component is 93 leaves/100 lines; overlap retention raises it to 96 leaves/101 lines, then ordinary frustum selection reduces the actual retained counts. The original no-world-culling path emits 151,382 world triangles in these startup observations. The strongest controlled world comparison is 63,036 → 732, not the no-culling figure. The remaining geometry time includes global work; triangle reductions cannot be directly converted to frame-rate reductions.

### 6.3 M3 results

| Metric | A: M2 control | B: Compact dispatch | C: Compact + regional actors |
|---|---:|---:|---:|
| Engine binary identifier | `2d4187fa4886` | `2d4187fa4886` | `2d4187fa4886` |
| Steady samples | 58 | 46 | 32 |
| Simulation leveltic | 4 | 4 | 3 |
| Metadata/jobs collected | 27,412 | 27,412 | 27,412 |
| Worker/serial dispatch count | 27,412 | 12,875 | 7,648 |
| Active lighting jobs | 12,875 | 12,875 | 7,648 |
| Collection median | 1.561 ms | 1.4725 ms | 1.497 ms |
| Filter median | 2.244 ms | 2.2265 ms | 2.257 ms |
| Lighting/dispatch median | 2.094 ms | 1.728 ms | 1.3055 ms |
| Draw/maintenance median | 9.846 ms | 9.8385 ms | 8.254 ms |
| Inner actor total median | 15.7655 ms | 15.299 ms | 13.361 ms |
| Outer actor stage median | 16.2665 ms | 15.7525 ms | 13.9325 ms |
| World triangles | 732 | 732 | 739 |

Compact-only dispatch decreases inner actor time by approximately 2.96%. Regional rejection and compact dispatch together show a 15.25% lower inner actor total relative to A. Test C has a different simulation state and triangle count, so the timing change is observational rather than a perfectly isolated effect. The worker dispatch reduction is directly demonstrated by the counters.

### 6.4 M3.1a results

| Metric | A: Full-record M3 control | B: Compact preparation |
|---|---:|---:|
| Engine binary identifier | `5fae85b672a8` | `5fae85b672a8` |
| Steady samples | 25 | 33 |
| Simulation leveltic | 3 | 3 |
| World triangles | 732 | 732 |
| Metadata records | 27,412 | 27,412 |
| Full lighting records | 27,412 | 7,646 |
| Active lighting jobs | 7,646 | 7,646 |
| Collection median | 1.594 ms | 1.108 ms |
| Filter median | 2.256 ms | 2.168 ms |
| Lighting/dispatch median | 1.305 ms | 1.498 ms |
| Draw/maintenance median | 8.342 ms | 8.123 ms |
| Inner actor total median | 13.568 ms | 12.941 ms |
| Outer actor stage median | 14.238 ms | 13.563 ms |
| Outer actor stage p95 | 14.7076 ms | 14.228 ms |
| World geometry median | 6.827 ms | 6.901 ms |
| World + outer actor median | 21.034 ms | 20.465 ms |

Full-record construction decreases by 72.11%; collection median decreases by 30.49%. The outer actor stage decreases by approximately 4.74%. Lighting/dispatch increases in this run; that timer includes packing survivors and does not isolate its cost. Wound no-op count is zero in A and B.

Logical populated record payload (not allocated capacity, process RAM or bandwidth): full path `27,412 × 312 = 8,552,544` bytes (~8.16 MiB); compact path `27,412 × 32 + 7,646 × 312 = 3,262,736` bytes (~3.11 MiB). The reduction is approximately 61.85%.

Test C uses per-actor timing with the same 7,646 active jobs and 19,766 rejected maintenance calls. Its median draw/maintenance stage is 9.569 ms, of which the separately measured rejected-maintenance median is 2.779 ms and retained-presentation median is 6.025 ms. The remaining work includes global effects and timer overhead. The detailed timers change workload cost; C is for attribution, not clean A/B timing.

### 6.5 M3.1b results — different scene conditions

| Metric | A: Liquid rejection off | B: Liquid rejection on |
|---|---:|---:|
| Engine binary identifier | `bf10bc6563b5` | `bf10bc6563b5` |
| Steady samples | 29 | 20 |
| Simulation leveltic | 4 | 3 |
| Ordinary frustum rejections | 19,619 | 14,536 |
| Dry regional rejections | 301 | 5,230 |
| Additional liquid rejections | 0 | 1,474 |
| Active lighting jobs | 7,492 | 6,172 |
| World triangles | 399 | 732 |
| Inner actor total median | 12.962 ms | 12.0945 ms |
| Outer actor stage median | 13.973 ms | 12.9445 ms |
| World geometry median | 6.524 ms | 6.5605 ms |
| World + outer actor median | 20.509 ms | 19.574 ms |

The ordinary rejection counts and world triangle counts differ. It is incorrect to attribute the full observed stage-time improvement to liquid rejection alone. Within B's population, the 1,474 extra rejected jobs reduce the counterfactual 7,646 active jobs to 6,172, or 19.28%. This is a workload calculation, not a counterfactual measured runtime. The subsequent M3.1c tests retain liquid rejection in both arms and reproduce the 1,474 count under matched scene diagnostics.

### 6.6 M3.1c results — matched scene diagnostics

| Metric | A: M3.1b control | B: M3.1c enabled |
|---|---:|---:|
| Engine binary identifier | `914d4c3ca212` | `914d4c3ca212` |
| Steady samples | 58 | 28 |
| Simulation leveltic | 3 | 3 |
| Actor records | 27,412 | 27,412 |
| Original frustum rejections | 14,536 | 14,536 |
| Dry regional rejections | 5,230 | 5,230 |
| Liquid rejections | 1,474 | 1,474 |
| Pickup rejections | 0 | 3,310 |
| Decoration rejections | 0 | 59 |
| Active lighting/full records | 6,172 | 2,803 |
| Wound placement no-ops | 0 | 3,369 |
| World triangles | 732 | 732 |
| Collection median | 1.069 ms | 1.044 ms |
| Filter median | 2.624 ms | 2.592 ms |
| Lighting/dispatch median | 1.239 ms | 0.6645 ms |
| Draw/maintenance median | 7.279 ms | 5.758 ms |
| Inner actor total median | 12.2205 ms | 10.0355 ms |
| Outer actor stage median | 13.1755 ms | 11.0585 ms |
| Outer actor stage p95 | 13.8914 ms | 11.6583 ms |
| World geometry median | 6.612 ms | 6.601 ms |
| World + outer actor median | 19.8735 ms | 17.6485 ms |

The strongest matched actor comparison demonstrates 54.58% fewer active jobs, 46.37% lower lighting/dispatch median, 20.90% lower drawing/maintenance median, and 16.07% lower outer actor-stage median. The inner actor total decreases by approximately 17.88%. Both runs use warm caches and the same binary and resolution. Identical diagnostic counts support a stronger comparison than M3.1b, although no fixed input replay or independent GPU/visual equivalence capture is available.

The final measured record reconciliation is:

```text
27,412 collected records
 - 14,536 original frustum rejections
 -  5,230 dry regional monster rejections
 -  1,474 regional liquid monster rejections
 -  3,310 regional pickup rejections
 -     59 regional decoration rejections
 =  2,803 active lighting and presentation records
```

The remaining active population comprises 1,789 liquid exceptions, 832 other-category exceptions and 182 remaining eligible records in this particular scene. The engine still collects all 27,412 metadata records and has 24,609 rejected-actor maintenance calls. This is not an early spatial actor-index implementation, nor does the remaining job count imply that 2,803 actors are visibly on screen.

### 6.7 Solid Sight 3.0a — eviction equivalence and workload

All three runs used binary `b2537d56c26c` and exited normally. The exact negative sight-result cache and support spatial experiment were off; the 64 MiB ray-mesh budget was unchanged. The solid-map mode was active. Liquid/prop regional optimizations were not requested in these solid-cache tests.

| Cumulative counter at simulation tic 2 | A: Original | B: Indexed | C: Indexed + verification |
|---|---:|---:|---:|
| Volume requests | 52,909 | 52,909 | 52,909 |
| Volume misses | 52,909 | 52,909 | 52,909 |
| Resident volume tiles | 2,048 | 2,048 | 2,048 |
| Volume evictions | 50,861 | 50,861 | 50,861 |
| Linear scan visits | 104,163,328 | 0 | 104,163,328 |
| Indexed selections | 0 | 50,861 | 50,861 |
| Verified selections | 0 | 0 | 50,861 |
| Mismatches | 0 | 0 | 0 |
| Ray-mesh hits | 393,933 | 393,933 | 393,933 |
| Ray-mesh misses | 52,905 | 52,905 | 52,905 |
| Ray-mesh evictions | 37,518 | 37,518 | 37,518 |

Test C reached 71,686 verified selections at its last report (tic 3) with zero mismatches. Test B reached 129,112 indexed evictions at tic 5 with zero scan visits. The different final tics cannot be used as a throughput comparison without matched elapsed-time evidence. Verification scan visits are intentionally nonzero.

These are cumulative counters reported at the existing sight profiling cadence; they may not cover all work through the end of the last tic. Counts include volume requests by solid-world consumers other than sight. No cuts or recorded height/blast/collapse invalidations occurred in these captures. Destructive mutation equivalence is therefore not established by this test alone.

The accompanying `Test B — Indexed volume eviction.zip` contains a renderer performance trace with 121 observed frames, **zero eligible benchmark frames**, and no GPU execution timestamps. It is not a paired native thinker CPU report. No numerical claim of new native sight speedup, overall simulation speedup or FPS gain is justified by these files. The default-on decision is based on elimination of scan work, matching recorded cache workloads, and runtime victim-equivalence verification.

### 6.8 Loading cache observation (not changed in this cycle)

The warm persistent light-cache runs commonly restore five of six stages. The remaining `grid_hf2` sprite-light grid reports `BYPASS_ENTRY_TOO_LARGE`: expected 237,447,504 bytes (~226.45 MiB) versus a 67,108,864-byte (64 MiB) entry limit. Warm loading is around 2.7 seconds in several captures, compared with about 15 seconds in a cold capture. This is an existing persistent-cache benefit, not a new result attributable to Smart Visibility. Sparse/tiled grid persistence is deferred.

## 7. Final activation policy

### 7.1 Normal operation

The final consolidation is based on the installed M3.1c renderer and Solid Sight 3.0a. Only policy expressions and a solid-optimization startup diagnostic are changed. All earlier optimization files must remain installed.

| Request | Default | Actual application requirements |
|---|---|---|
| M1 hierarchy | Off | `-smartvisibility`, valid ordinary world-culling path; M2 may override selection |
| M2 regional world | On | Supported ordinary geometry path and valid region |
| M3 compact lighting dispatch | On | Existing sprite rejection produces jobs to omit; sparse preparation has its own compaction |
| M3 dry regional actors | On | M2 applied, sprite filtering enabled, supported actor view and eligibility |
| M3.1a compact actor preparation | On | Regional actor path requested and ready |
| M3.1a wound no-op | On as part of compact preparation | Shared wound eligibility says the old call would do no registration |
| M3.1b liquid actors | On | Regional actor guards plus liquid-specific eligibility |
| M3.1c props | On | Regional actor guards plus prop-specific eligibility |
| Solid Sight 3.0a volume index | On in existing solid-map mode | Solid world initialization; index not disabled by failure or opt-out |
| Negative sight-result cache | Off; explicit `-solidsightresultcache` | Real-map result-equivalence and mutation-coverage acceptance remains pending |
| Spatial support rejection | On | Existing support fast path and conservative index proof |
| Cut reconstruction, XY reuse, slice reuse, cell masks | On | Existing reconstruction and tile eligibility |
| Replay-shape reuse | On, dependent | Indexed cut reconstruction and supported indexed tile shape |
| Fast skin partition, tile vertex reuse | On | Solid map has edited geometry to rebuild |
| Parallel tile processing | On, conditional | At least four dirty tiles and 4,096 triangles; at most four lanes |
| Ray-mesh budget | 128 MiB | Explicit 64/128/256 MiB selection; smallest conflict wins; fixed tile cap |
| Profiling / verification | Off | Explicit diagnostic flags only |

Requested-on is not the same as applied-on. In particular, a supported `-solidmaps` session may use a different world-rendering path and bypass regional geometry selection. The engine must not be forced into a particular gameplay mode merely to enable these optimizations. Runtime settings, geometry mutation and secondary views can change which paths are safe.

The defaults in this table require **no new optimization activation flags**.
Negative sight-result caching remains the documented opt-in exception. Existing
gameplay-mode parameters and user graphics settings remain unchanged. Legacy
positive flags remain accepted; explicit negative flags win.

### 7.2 Rollback and isolation flags

| Flag | Effect |
|---|---|
| `-nosmartoptimizations` | Disable the newly consolidated solid-world paths below and restore the 64 MiB ray-cache budget. Preserve pre-existing Smart Visibility M2/M3 and indexed volume eviction defaults. |
| `-nosmartregions` | Disable M2; its dependent regional actor and compact-preparation paths cannot apply |
| `-nosmartactors` | Disable additional regional actor rejection, including liquid/prop requests, and dependent compact preparation |
| `-nosmartactorjobs` | Disable standalone compact worker dispatch; compact preparation can still pack survivors |
| `-nosmartactorprep` | Disable compact record preparation and its wound no-op shortcut |
| `-nosmartliquidactors` | Disable M3.1b additional liquid rejection |
| `-nosmartprops` | Disable M3.1c additional pickup/decoration rejection |
| `-nosmartvisibility` | Keep the optional M1 hierarchy off even when its positive flag is present |
| `-nosolidvolumeindex` | Use the original volume-cache eviction scan |
| `-solidsightresultcache` | Explicitly enable the still-optional exact negative sight-result cache after its documented validation gap is accepted |
| `-nosolidsightresultcache` | Disable exact negative sight-result reuse |
| `-nosolidsupportspatial` | Disable spatial support rejection |
| `-nosolidcutreconstruction` | Disable indexed cut reconstruction; replay-shape reuse becomes ineffective |
| `-nosolidreplayxy` | Disable replay XY reuse |
| `-nosolidslicereuse` | Disable tile-slice reuse |
| `-nosolidcellmask` | Disable cell-mask reconstruction |
| `-nosolidreplayshape` | Disable replay-shape reuse |
| `-nosolidpartitionfast` | Use the original skin partitioner |
| `-nosolidvertexreuse` | Disable tile-local vertex sampling reuse |
| `-nosolidtilethreads` | Disable parallel tile processing |
| `-solidraycache64`, `-solidraycache128`, `-solidraycache256` | Select the bounded ray-mesh cache budget; the smallest explicit request wins |

To disable both actor dispatch compaction and compact preparation independently,
specify `-nosmartactorjobs -nosmartactorprep`. The solid-world master switch is
separate from the pre-existing Smart Visibility M2/M3 and volume-index defaults.
Individual solid-world negative switches take precedence over corresponding
positive switches. Diagnostic flags may still inspect candidates without
applying rejection.

### 7.3 Startup confirmation

Normal renderer request log (the final source includes the trailing safeguard message):

```text
[SMART OPTIMIZATIONS] requested regions=1 actor_jobs=1 actors=1 actor_prep=1 hierarchy=0 master_off=0 liquid_actors=1 props=1; runtime eligibility guards retained
```

When the existing solid-map world initializes:

```text
[SOLID OPTIMIZATIONS] sight_result_cache=0 ray_cache_mib=128 support_spatial=1 cut_reconstruction=1 partition_fast=1 vertex_reuse=1 replay_xy=1 slice_reuse=1 cell_mask=1 tile_threads=1 replay_shape=1 volume_index=1 master_off=0; replay_shape_requested=1 replay_shape_effective=1 support_spatial_requested=1 support_spatial_effective=1 volume_index_requested=1 volume_index_effective=1
```

An effective value may be zero when explicitly disabled, gated by a parent
optimization, or disabled following a detected failure. These startup values
describe configured policy; runtime counters establish actual use.

The negative sight-result cache remains opt-in until its open equivalence and
mutation-coverage work is complete. The source-level default/rollback consolidation is documented in
[`SOLID-WORLD-DEFAULTS.md`](SOLID-WORLD-DEFAULTS.md). It was not compiled or
runtime-tested in the current update; the combined Windows/MSVC build and
regression acceptance remain pending. Do not interpret the configuration line
as proof that an optimization ran for a given map or workload.

## 8. Source integration and maintenance

### 8.1 Complete cumulative file inventory

All paths below are relative to the repository root. The final patch replaces only the last two policy files; it is not a self-contained replacement for the earlier source changes.

| Path | Responsibility | First modified/added |
|---|---|---|
| `duct-tape-doom-main/platform/world_frustum.h` | Ordered hierarchical bounds selection | M1 |
| `duct-tape-doom-main/platform/scene3d/geometry.cpp` | World/actor selection, dispatch, diagnostics, final policy | M1 onward |
| `duct-tape-doom-main/platform/scene3d/internal.h` | Level lifecycle and shared wound declarations | M1, M3.1a |
| `duct-tape-doom-main/platform/scene3d/scene.cpp` | Visibility state teardown with level geometry | M1 |
| `duct-tape-doom-main/platform/region_visibility.h` | Disjoint-set topology and conservative region selection | M2 |
| `duct-tape-doom-main/platform/actor_region_visibility.h` | Actor envelope and ordered active-job helpers | M3 |
| `duct-tape-doom-main/platform/actor_presentation_jobs.h` | Compact lighting payload construction and mapping checks | M3.1a |
| `duct-tape-doom-main/platform/scene3d/wounds.cpp` | Shared exact wound eligibility | M3.1a |
| `map_world.cpp` | Indexed volume eviction integration and lifecycle maintenance | Solid Sight 3.0a |
| `map_world.h` | Volume index state, configuration and stats | Solid Sight 3.0a |
| `volume_eviction_index.h` | Ordered unedited-tile eviction index | Solid Sight 3.0a |
| `duct-tape-doom-main/platform/solid_runtime.cpp` | Solid-world policy, configuration and profiling | Solid Sight 3.0a, final policy |
| `duct-tape-doom-main/platform/scene3d/solid_map_mesh.inc` | Default-on mesh partition, vertex reuse and bounded tile dispatch policy | Final consolidation |
| `duct-tape-doom-main/platform/scene3d/geometry.cpp` | Preserve Smart Visibility M2/M3 defaults when solid-world rollback is used | Final consolidation |
| `duct-tape-doom-main/tests/default_policy_test.cpp` | Activation-policy expectations for master rollback | Final consolidation |
| `map_world.h` | Reconstruction policy comment | Final consolidation |

The following dependencies were inspected for compatibility but are not intentionally modified by this cycle: `sprite_frustum.h`, `sprite_visibility.h`, `performance_trace.h`, scene3d `map.cpp`, `surface_lights.cpp`, `images.cpp`, `windows.cpp`, `solid_map_mesh.inc`, `solid_mesh.inc`, `thing_light.cpp`, `body_motion.cpp`, `ragdoll.cpp`, `frame_workers.h`, native `p_boom.c`, `p_sight.c`, `p_swarm.c`. Other repository dependencies were reviewed where necessary, but the complete source tree was not pinned to a single public commit.

### 8.2 Final installation

1. Back up or commit the existing local source changes. Record `git rev-parse HEAD` and `git status --short` for provenance.
2. Confirm the M3.1c renderer (including M3.1 hotfix) and Solid Sight 3.0a files are already installed.
3. Extract `Hellforge-Optimization-Final.zip` at the repository root, replacing only `duct-tape-doom-main/platform/scene3d/geometry.cpp` and `duct-tape-doom-main/platform/solid_runtime.cpp`. Retain all earlier headers and sources. Alternatively apply `Hellforge-Optimization-Final.patch` against that exact baseline. Do not use both approaches.
4. Recompile normally with the project's existing Windows/MSVC build procedure, including affected smoke-test targets. No CMake changes or new external runtime dependencies are required.
5. Remove unnecessary positive activation flags and any diagnostic/verification flags from the normal launcher configuration. Preserve intended gameplay-mode flags.
6. Check the new binary identifier and startup logs. Execute the acceptance checklist in section 10.

Example in the VS Code terminal, if using the incremental patch:

```powershell
git apply --check Hellforge-Optimization-Final.patch
git apply Hellforge-Optimization-Final.patch
git diff --stat
git status --short
```

Patch paths are rooted at the repository root. Historical patches are incremental; applying only the final patch to the original pre-M1 source is not valid. Earlier patches and replacement sources may use different line-ending normalization. If patch application fails, inspect the baseline and use exact replacement files only when local changes have been backed up and checked for conflicts.

### 8.3 Maintenance invariants

- Keep world and actor rejection conservative. Do not replace artwork/shadow bounds with collision radius or actor sector membership alone.
- Preserve original ordering of actor metadata, surviving lighting payloads, callbacks and effect-link lookup.
- Keep off-camera light contribution and required image/wound maintenance separate from draw eligibility.
- Clear or invalidate level-dependent visibility state on level teardown and rebuild; preserve mutation-related fallbacks.
- Keep the volume index synchronized with all insert/update/erase/reset/load operations and edited-state transitions. Do not evict an edited tile via the index.
- Do not treat requested policy, candidate count or diagnostic eligibility as visual proof.
- Extend regression coverage before relaxing exclusions for custom artwork, liquid effects, emitters, altered geometry or secondary views.

## 9. Diagnostics and regression testing

### 9.1 Renderer diagnostic flags

| Flag | Purpose |
|---|---|
| `-profilesmartvisibility` | M1 tree/frustum counts, fallback mask and read-only BSP diagnostics |
| `-verifysmartvisibility` | Ordered hierarchy comparison against original linear XY selection |
| `-profilesmartregions` | Region eligibility, component/retention counts and selection timing |
| `-profileworldvisibility` | World geometry candidate/rejection counts, triangles and timing |
| `-profilesmartactors` | Actor counts, regional/liquid/prop probes, compact records and substage timings |
| `-profilesmartactordetail` | Detailed per-actor maintenance versus retained drawing timing; adds overhead |
| `-verifysmartactorprep` | Verify compact payload mapping and draw-order consumption; fails loudly on discrepancy |
| `-verifylightthreads` | Compare serial and parallel lighting results |
| `-profilelighting` | Existing wider lighting-stage measurements |

Recommended diagnostic launch additions for the final renderer build:

```text
-profilesmartregions -profilesmartactors -profileworldvisibility -profilelighting
```

Run without these flags for actual gameplay performance captures. Use detailed timings and verification in separate correctness/attribution runs, not in clean timing comparisons.

### 9.2 Region eligibility and fallback mask

`[SMART REGIONS]` reports `requested`, `applied`, `reason`, `world_reasons`, component/sector/leaf/line counts and selection timing. `reason=ready` means eligibility; it is not proof of applied rendering or visual equivalence. `applied=1` indicates use of the region candidate path. `[SMART VISIBILITY]` includes the optional M1/BSP information.

The existing world-culling disable mask may contain several simultaneous bits:

| Hex bit | Reason |
|---|---|
| `0x001` | Forced world culling off |
| `0x002` | Liquid reflection |
| `0x004` | Glass reflection setting |
| `0x008` | Glass capture |
| `0x010` | Pending lighting bakes |
| `0x020` | Loading |
| `0x040` | Global digging |
| `0x080` | Dig mesh |
| `0x100` | Solid cuts |
| `0x200` | Floor bounds mismatch |
| `0x400` | Wall bounds mismatch |

Additional region-specific reasons include `height_transfer`, `camera_invalid`, `camera_leaf`, `camera_outside`, `camera_height`, `camera_boundary`, `boundary_material`, `boundary_open`, `boundary_span`, `boundary_degenerate`, `sky_floor`, `boundary_budget`, `whole_map`, `solid`, `director` and topology errors. These are expected fail-open conditions, not necessarily engine defects.

Initial Oku frames repeatedly fell back due to `0x8` glass capture. Do not compare those fallback groups against the steady-state applied region without explicitly identifying the different workload.

### 9.3 Actor diagnostics

| Prefix | Key fields / interpretation |
|---|---|
| `[SMART ACTORS]` | `actors_seen`, `jobs`, `frustum_rejected`, dry `region_disjoint`, `region_candidates`, `region_rejected`, `lighting_dispatched`, `lighting_active`, fallback categories, `collect_ms`, `filter_ms`, `lighting_ms`, `draw_ms`, `total_ms` |
| `[SMART ACTOR PREP]` | `applied`, `metadata`, `full_records`, record sizes, `maintenance_calls`, `wound_noops`, `active_draws`, optional `rejected_draw_ms`, `active_draw_ms` |
| `[SMART LIQUID ACTORS]` | `requested`, `region_ready`, `liquid_seen`, `disjoint`, `candidates`, `rejected`, `coated_or_charred` |
| `[SMART PROPS]` | `requested`, `region_ready`, supported pickup/decoration counts, candidates and actual rejections by category |

Candidate probing can be active under profiling even when an optimization is disabled. Count actual rejections separately from candidates. The dry `region_rejected` field excludes the later liquid and prop rejections; use all four rejection classes in the record reconciliation. Fallback category counters may exclude actors newly rejected by the extensions. `liquid_seen` is the broader valid-liquid-sector population, not the narrower liquid eligibility fallback count. A detailed timing of `-1` means that substage measurement is disabled.

### 9.4 Native cache diagnostics

```text
-profilesolidvolumeindex -profilesolidraycache -profilesolidsightresults
```

Add `-verifysolidvolumeindex` for a separate correctness run. `SOLID volume cache` reports index state (`indexed`, `failed`, `entries`), resident tiles, cumulative requests/misses/attempts/evictions, scan visits, indexed selections, verified selections and mismatches. Ray-mesh and exact-result-cache counters describe different caches.

Use `-nosolidvolumeindex` for an original-scan control after the final default-on change. The original positive `-solidvolumeindex` flag is no longer necessary. For native performance measurements, capture the actual native profiler reports (`threads.csv`, `scopes.csv`, `population.csv`, etc.) at matching replay state and matching simulation tic ranges. A renderer trace alone does not establish native speedup.

### 9.5 Regression tests delivered with the milestone packages

The following are the standalone tests and their documented scope. Test files are optional development artifacts, not new engine targets. The milestone test results are recorded in the respective delivered README files; they are not a substitute for compiling and testing the full engine.

| Test source | Recorded coverage |
|---|---|
| `tests/smart_visibility_test.cpp` | 500 randomized camera comparisons over 15,968 synthetic bounds; invalid/degenerate bounds, ordering, empty/reset |
| `tests/region_visibility_test.cpp` | 500 randomized topology comparisons against independent BFS; overlap retention, invalid inputs and component changes |
| `tests/actor_selection_test.cpp` | 100,000 randomized disjoint-bound comparisons, 500 ordered job lists, invalid/contact/empty cases |
| `tests/actor_presentation_jobs_test.cpp` | 500 randomized mappings, both record types, initialization, order, empty/full/rejected populations; hotfix variant verifies direct compile-time selection |
| `tests/test_liquid_actors.py` | Extracted mocked filter/maintenance compilation, 10,000 footclip comparisons, eligibility and distance boundaries |
| `tests/test_regional_props.py` | Extracted mocked classification/candidate compilation, >16,000 position/artwidth comparisons, unsupported flags/artwork, voxel/liquid/distance safeguards |
| `tests/volume_eviction_test.cpp` | Extracted mocked cache operations, 30,000 randomized operations and 17,543 verification comparisons; ties, protected edited tiles, reset, corruption/fallback |
| `tests/default_policy_test.cpp` | 8,192 activation parameter combinations, opt-out precedence, master disable and optional hierarchy behavior |

Standalone builds used C++17 with warnings treated as errors under GCC and, for relevant later tests, Clang. The final policy test compiles extracted activation expressions with a mocked `M_CheckParm`. It is not a full-engine MSVC compilation. Source packages also underwent patch application and archive integrity checks. Runtime tests in this record are from the local Windows build logs, not from the standalone test harnesses.

## 10. Acceptance criteria and known limitations

### 10.1 Final build acceptance checklist

Complete this checklist before treating the final default-on rollout as broadly validated:

- [ ] Full Windows/MSVC engine and existing smoke-test projects compile and link successfully.
- [ ] Normal launch without new positive optimization flags produces the expected requested policy.
- [ ] Ordinary eligible Oku startup room confirms applied region, compact actor preparation and additional liquid/prop rejections.
- [ ] Solid-map launch confirms indexed volume eviction with zero unexpected scan visits or mismatches; verification run agrees with the legacy victim selection.
- [ ] Master disable and individual opt-outs restore the intended older paths without new crashes or visual anomalies.
- [ ] Compare screenshots and actual traversal with the same camera, yaw/pitch, FOV, settings, WADs and input sequence; check sky, walls, floors, large/offset sprites and shadows.
- [ ] Test doors, lifts, moving sectors, height transfers, glass captures, liquid mirrors, alternate camera paths and supported fallback behavior.
- [ ] Test visible and hidden liquid actors, nearby collars, footclip, wounds, critical/weak-point hits, pickup collection/respawn and decoration ambience.
- [ ] Test teleports, level changes, new game, save/load, damage/excavation and collapse; check volume-index synchronization and edited-tile protection under mutation.
- [ ] Exercise ordinary maps and large connected maps, not only the disconnected Oku starting room. Include modded artwork and representative native gameplay modes.
- [ ] Export paired clean renderer frame histories and native thinker traces using the same executable and explicit opt-outs for controls. Record median, p95, p99, worst frame interval, simulation tic duration/throughput and cache activity.

No performance target is marked as passed solely from triangle counts or synthetic helper tests. A frame interval includes costs beyond geometry and actor preparation. The goal is reduced CPU work and stable presentation with unchanged intended behavior, not an unsupported universal FPS promise.

### 10.2 Known limitations at close of this cycle

1. The current default-on policy source has not been compiled in the complete local MSVC engine build or verified in a combined runtime capture. Earlier milestone logs and the earlier standalone policy-test run apply only to their recorded revisions; the current policy-test source changes have not been run.
2. Regional world and actor selection is not a formal visibility proof for arbitrary WADs. Existing guards are intentionally restrictive. Sky/depth semantics, large/custom artwork, special presentations and mutation paths need visual regression coverage.
3. Native gameplay compatibility is not established by stationary renderer counts alone. No universal visual equivalence, save/load suite or destructive mutation equivalence result is claimed.
4. M2 still scans all world linedefs for material/light maintenance. Global light collection, flat/surface maintenance and other world work remain substantial.
5. M3.1 still collects all actor metadata and performs required rejected-actor maintenance. It has not implemented early sector-list selection or a persistent spatial actor index.
6. The native solid-world sight trace/reconstruction cost remains unresolved. The volume index improves eviction bookkeeping, not ray algorithms, cache misses, sight answers or monster search frequency. No new native CPU timing comparison was supplied.
7. Ray-mesh byte/tile limits, existing cache algorithms and unrelated opt-in experimental flags remain unchanged. Increasing cache size without workload and memory measurements is not part of this rollout.
8. GPU execution timestamps are absent in the supplied traces. No GPU-side timing gain or final actual FPS gain is established.
9. Public dependency references were not pinned to a single commit matching all local builds. The supplied local sources, cumulative packages and local binary IDs are the primary implementation record; binary hashes are not Git commit hashes.

## 11. Deferred optimization opportunities

Development is intentionally paused after this consolidation. The following items are research directions, not features delivered by the final patch and not promised future improvements.

| Area | Motivation / next investigation | Status |
|---|---|---|
| Native solid sight | Historical 66.216590 s of solid-sight CPU time; profile cache misses, density/mesh reconstruction and exact intersections | Critical unresolved bottleneck |
| Ray-mesh residency | Earlier 64 MiB pressure and 16,384 tile cap; compare existing budget options with native timing and memory measurement | Deferred |
| Destruction-aware sight rejection | Prove topology separation with geometry mutation/invalidation; never blindly use classic REJECT | Deferred |
| Negative sight-result reuse | Audit exact keys, capacity, invalidation and real-map result equivalence; separate from volume index | Existing optional mechanism, further work deferred |
| Idle-search reuse | Preserve native actor actions, wake behavior and deterministic search semantics in supported modes | Solid/destruction modes still excluded |
| Spatial actor index | Avoid global collection while preserving actual presentation bounds and effect links | Deferred |
| Remaining liquid/special actor eligibility | Add per-reason diagnostics before broadening exclusions | Deferred |
| Wound maintenance | Evaluate exact on-demand surface reconstruction; preserve critical-hit semantics | Deferred |
| Event-driven wall lighting | Separate persistent emitters/material changes from per-frame world traversal; preserve remote illumination | Deferred |
| Persistent GPU geometry | Reuse unchanged geometry with safe localized invalidation for movers and destruction | Deferred |
| Portal/BSP occlusion | Extend beyond disconnected regions with pitch-aware conservative tests and independent reflection visibility | Deferred |
| Sparse relighting | Reduce expensive preparation, dirty-region scanning and upload spikes | Deferred |
| Glass probe scheduling | Prioritize relevant captures without invalidating reflection quality or global state | Deferred |
| Tiled sprite-light persistence | Avoid repeated large-grid recomputation without unrestricted cache growth | Deferred |
| Worker scheduling | Benchmark chunked dispatch, cache affinity and load imbalance | Deferred |
| Cosmetic budgets | Optional adaptive policies; never silently change simulation or quality preferences | Deferred |

If work resumes, prioritize a paired native simulation profile in the latest solid-map build before introducing new sight algorithms. For further renderer gains, measure the remaining global wall traversal and rejected-actor maintenance before changing more categories or adding threads.

## 12. Evidence and reproducibility

### 12.1 Primary evidence inventory

These names identify the local evidence used in this development record. They are not assumed to be checked into the repository; archive them separately if retaining the full development evidence. Reproduction requires the corresponding source baselines, build configuration and WAD resources.

| Evidence | Files / identifiers |
|---|---|
| Raw test map | `oku2v31.wad`, MAP01 |
| Historical native profiler | `WAD run 1.zip`: `threads.csv`, `scopes.csv`, `population.csv`, `counters.csv`, `query_histogram.csv`, `search_visibility.csv`, `status.txt`, `actor_types.csv`, `calibration.txt` |
| Historical renderer incident | `1795874940867652900-1.zip`: `frames.csv`, `session.json`, `summary.txt`, `incidents.json`, `settings.cfg`, events/attribution/hotspots |
| M1 | `last-game-Test A.log`, `last-game-Test B.log`; binary `db942cd19966` |
| M2 | `last-game-Test A — Regional diagnostics only.log`, `last-game-Test B — Actual regional rendering.log`; binary `167661b18fc3` |
| M3 | `last-game-Test A — M2 control.log`, `last-game-Test B — Compact lighting jobs only.log`, `last-game-Test C — Compact jobs + regional actor rejection.log`; binary `2d4187fa4886` |
| M3.1a | `Test A — M3 control.log`, `Test B — M3.1 optimized preparation.log`, `Test C — Detailed bottleneck investigation.log`; binary `5fae85b672a8` |
| M3.1b | `Test A — Current Default-On control.log`, `Test B — M3.1b enabled.log`; binary `bf10bc6563b5` |
| M3.1c | `Test A — M3.1b control.log`, `Test B — M3.1c enabled.log`; binary `914d4c3ca212` |
| Solid Sight 3.0a | `Test A — Original volume eviction.log`, `Test B — Indexed volume eviction.log`, `Test C — Eviction equivalence verification.log`; binary `b2537d56c26c` |
| Final cache renderer archive | `Test B — Indexed volume eviction.zip` (121 observed frames, 0 eligible frames) |
| Implementation provenance | `SmartVisibility-M1`, `SmartVisibility-M2`, `SmartVisibility-M3`, `SmartVisibility-M3.1`, `SmartVisibility-M3.1-hotfix`, `SmartVisibility-DefaultOn`, `SmartVisibility-M3.1b`, `SmartVisibility-M3.1c`, `SolidSight-3.0a`, `Hellforge-Optimization-Final`: delivered source/patches, README and regression tests |

### 12.2 Recommended reproducible benchmark configuration

Record full binary identifier, source commit/diff, build type, exact IWAD/PWAD ordering, launch flags, game mode, render/output resolution, GPU/backend, VSync, cache state, settings, camera and replay inputs. Capture a matched number of simulation tics and a separate matched frame-history window. Use warm-cache runs for steady-state CPU comparisons and separate cold/warm measurements for loading. Repeat test order across runs to reduce warm-up and environmental bias.

The observed benchmark resource ordering is DOOM2.WAD, DiggingMaterials.wad, oku2v31.wad, Doom_Sound_Bulb_Legacy.wad and DoomHDMusic v4.wad. Exact local paths are intentionally omitted from this project document.

After the final default-on change, a renderer control can use `-nosmartoptimizations`; a single-feature control can use the relevant individual opt-out. To compare M3.1c alone, leave all other defaults unchanged and compare `-nosmartprops` against normal defaults. For indexed eviction, use the same solid-map gameplay mode and compare `-nosolidvolumeindex` against normal defaults. Keep all other cache/reconstruction settings fixed. Do not compare a verification run to a non-verification timing run as a clean A/B performance result.

### 12.3 Closing statement

The completed cycle moves HELLFORGE from largely full-population presentation preparation toward conservative, view-dependent world and actor workloads. It also removes a demonstrated linear-cache eviction cost from existing solid-world simulation. The delivered final default-on policy keeps the tested improvements available in normal builds, with per-feature and master rollback controls, no mandatory profiling overhead and no intentional reduction in gameplay or visual quality.

This is a source-level consolidation and measured development record, not a certification that all remaining engine bottlenecks or compatibility cases have been resolved. The project can now pause optimization development with a documented baseline, clear evidence of the gains, and explicit acceptance criteria and future investigation priorities.
