# HELLFORGE — Final Performance Validation, Consolidation and Maintenance Record

**Status:** Optimization development frozen; current defaults retained; focused integration checks remain open.  
**Evidence date:** 28–29 November 2026 (UTC / New Zealand local time).  
**Engine build label:** `2026.11.15.6`.  
**Final benchmark executable identifier:** `6b0465fc6a67` (launcher-reported hash prefix, not a Git commit).  
**Suggested location:** `docs/changes/PERFORMANCE-FINAL-VALIDATION.md`.  
**Companion records:** `PERFORMANCE-OPTIMIZATION.md`, `SOLID-WORLD-DEFAULTS.md`, historical stage-specific implementation reports.

## Contents

1. Executive decision and evidence hierarchy
2. Final benchmark configuration and methodology
3. Observed gameplay results
4. Matched native simulation results
5. Solid-world cache and reconstruction results
6. Moving-sector relighting results
7. Renderer and Smart Visibility results
8. Recovered historical optimization history
9. Other retained optimization families and feature boundaries
10. Final activation and rollback policy
11. Diagnostic controls and benchmark recipes
12. Open issues and closure instructions for Codex
13. Future tuning and regression guide
14. Evidence inventory and reproducibility

## 1. Executive decision and evidence hierarchy

Retain the current default-enabled optimization implementations. The final combined executable ran successfully in both production-default and rollback configurations. New gameplay data, matched native simulation measurements, and recovered standalone correctness tests support the decision to stop algorithm development for now.

| Headline result | OFF/reference | ON/optimized | Interpretation |
|---|---:|---:|---|
| Observed eligible-frame FPS, dmnsns | 2.14 | 40.20 | 18.77× session ratio; not a controlled algorithm speedup |
| First 100 native thinker tics | 14.963662 s | 4.442052 s | 70.31% lower measured scope duration; 3.37× speedup |
| Solid sight in matched 100-tic interval | 14.874048 s | 4.358218 s | 70.70% reduction with identical query counts and blocked-result counters |
| Ray-mesh misses at level tic 114 | 28,317 | 4,696 | 83.42% fewer misses |
| Ray-mesh evictions at level tic 114 | 24,218 | 0 | Eviction pressure eliminated at this checkpoint |
| Median relight strip tests | 6,191,196 | 7,739 | 99.87% fewer tests |
| Earlier Oku world triangles (frustum → regional) | 63,036 | 732 | 98.84% fewer triangles in eligible view |
| Earlier Oku full actor lighting records | 27,412 | 2,803 | 89.77% fewer full records across cumulative optimizations |

The FPS ratio is real for the captured sessions. It must not be advertised as an isolated, universal 18.77× speedup: camera, progression, destruction state and loading history differ. The native 100-tic comparison is stronger causal evidence for the combined configuration because the same per-tic native workload was observed. Neither benchmark isolates every individual algorithm's contribution.

### 1.1 Evidence classes

- **Current runtime evidence:** raw final A/B game logs, renderer CSV exports, native profiler CSV exports. Numbers in sections 2–7 were recalculated from these files for this record.
- **Historical runtime evidence:** earlier Oku milestone logs and eviction-verification run, preserved in `PERFORMANCE-OPTIMIZATION.md` and the original logs.
- **Historical standalone evidence:** archive READMEs, fixtures, digests and timing logs. These support exact logic and particular measured workloads, not universal engine equivalence. Some tests use mocked callbacks or worker dispatchers.
- **Source audit:** the preceding review of updated GitHub source and `SOLID-WORLD-DEFAULTS.md` confirmed default activation of older reconstruction algorithms; cached remote snapshots were inconsistent, so a single immutable revision was not established for that audit. This document uses the final runtime startup logs as direct evidence of effective requested configuration. It does not certify the latest remote HEAD or a later executable.
- **Project-owner report:** prior builds and gameplay runs succeeded; some formal benchmark sequences were stopped and chat records lost. Missing tests are not represented as passed or failed. Recovered source packages and raw outputs are stronger evidence than memory of the chat.

### 1.2 Engineering policy

Preserve native gameplay, WAD compatibility, destructible geometry, authored lighting and presentation quality. Keep all native actors and map geometry loaded; eliminate redundant work rather than deleting remote entities or throttling AI. Maintain exact comparisons, bounded memory, stable ordering, mutation invalidation and conservative fallback paths. Do not turn diagnostic counters into gameplay decisions. Optional cosmetic/lighting features retain their existing settings rather than being forced on as performance improvements.

## 2. Final benchmark configuration and methodology

### 2.1 Test environment

| Field | Value |
|---|---|
| Test A | Production defaults, optimization ON |
| Test B | Consolidation rollback, optimization OFF |
| Engine hash prefix | `6b0465fc6a67` in both logs |
| Launcher build timestamp | `20261128180016 UTC` |
| IWAD | `DOOM2.WAD` |
| PWAD | `dmnsns.wad` (not Oku; not assumed identical to earlier dmnsns variants) |
| Additional WADs | `DiggingMaterials.wad`, `Doom_Sound_Bulb_Legacy.wad`, `DoomHDMusic v4.wad` |
| Map | MAP01 |
| Skill | Logged `startskill 2` (native zero-based value) |
| World | 5,980 subsectors, 6,152 lines, 20,529 floor triangles |
| Native population at start | 2,568 mobjs, 2,215 eligible monsters |
| GPU | Intel(R) Arc(TM) 130T GPU (16GB), as reported by tracer |
| API / presentation | Vulkan / FIFO VSync |
| Render / output | 2304×1440 / 3072×1920 |
| MSAA field | 1 in both exported frame histories (raw tracer value) |
| Target FPS | 60 |
| Tracer schema | 2; detailed capture |
| GPU execution timestamps | Unavailable (`unsupported_sdl_gpu_api`) |
| Process termination | Both exit code 0 |

The two exported `settings.cfg` files are byte-identical (SHA-256 `807483eb31d399c9d328048ef54eeabc8005c719ff8e2156a65dcfdace21e417`). Relevant entries include `deeper_digging 1`, `monster_hibernation 1`, `lighting_model 2`, `baked_lights 1`, `baked_occlusion 1`, `moving_relight 1`, `fog 1`, `caustics 1`, `wounds 0`, `ragdoll_deaths 0`, `glass_reflections 0`, `reflections 0`, `sprite_filter 0` (literal setting value; do not infer the effective ordinary-frustum path solely from this field), and `encounter_stream_population_policy 1`.

Both configurations used native profiling and renderer diagnostics. This is not an uninstrumented production FPS benchmark. The exports have no history wrap evictions; native profiler status reports zero dropped samples, zero stack errors and zero rotated windows in each run. Eight native profiler threads were registered in both.

### 2.2 Frame methodology

Read `frames.csv` in each renderer ZIP. Select `phase == history` and `frame_validity == eligible`; ensure frame serials are unique. Do not combine incident, pre-incident and history rows: incidents duplicate history samples and may be downsampled. Compute FPS as `1000 * eligible_frame_count / sum(frame_ms)`, not the arithmetic mean of instantaneous reciprocal FPS. Percentiles use linear interpolation of the eligible history distribution. CPU phase medians are computed separately and are not additive to parent scopes.

ON retains 1,384 history frames (1,243 eligible; 141 context). OFF retains 426 (77 eligible; 349 context). ON eligible samples cover level tics 3–1018 and 77 distinct eye/yaw/pitch combinations; OFF covers tics 1–331 and six distinct combinations. This quantifies the workload mismatch. The native profiler is exported at exit and can cover a wider interval than the earlier renderer export. Do not divide its full-run tic count by the renderer capture duration to infer actual simulation throughput.

### 2.3 Native comparison methodology

Read `scopes.csv` and `counters.csv` from `Test-A-ON.zip` and `Test-B-OFF.zip`. Select the first 100 rows in the `thinkers` category with positive calls, then use their tic IDs to select other scope and counter rows. Align by execution order, not numerical `gametic`: ON starts at game tic 38 (the first 100 executed thinker entries span IDs 38–342), OFF starts at 484 (IDs 484–583). Game-tic IDs need not be contiguous when frames/loading interact with simulation. Verify the per-tic call vectors and outcome counters match before comparing times.

All 25 exported native counter categories match by order in the selected window. Calls in `thinkers`, `mobj`, `player_search`, `sight`, `solid_sight`, `support`, `position`, `try_move`, `look`, `chase` and other core simulation categories match. Renderer/GPU and some auxiliary scope counts differ. Use inclusive duration of each selected scope; nested times must not be summed as independent costs. These are measured elapsed scope durations, not hardware CPU-cycle or thread CPU-time measurements.

## 3. Observed gameplay results

| Eligible frame-history metric | OFF | ON |
|---|---:|---:|
| Count | 77 | 1,243 |
| Sum of frame intervals | 35.957895 s | 30.920513 s |
| Aggregate FPS | 2.141393 | 40.199850 |
| Median frame interval | 412.5325 ms | 22.6192 ms |
| P95 | 822.9963 ms | 36.8043 ms |
| P99 | 1,172.4060 ms | 82.6431 ms |
| Maximum | 1,845.9836 ms | 1,173.3805 ms |
| Full native profiler thinker calls | 337 | 1,030 |

Observed median latency falls 94.52%; the optimized session is substantially nearer a 16.67 ms frame budget. Tail stalls are still significant. In the ON renderer export, the peak interval is 1,173.3805 ms with 1,156.8971 ms outside-renderer time. OFF's peak is 1,845.9836 ms with 1,825.3696 ms outside-renderer time. `outside_renderer_ms` includes simulation, audio, events and waits; it is not a pure native AI timer. Incident attribution reports UNKNOWN, so do not assign those particular peak frames to a specific subsystem without a time-aligned trace.

The summary.txt incident percentiles differ from the history percentiles above because the incident retention window is limited. ON's incident retains 399 samples from 1,243 with 844 overwritten incident samples; the normal history itself is complete. The table uses full eligible history rather than incident-only metrics.

## 4. Matched native simulation results

| Workload in first 100 executed thinker tics | OFF | ON |
|---|---:|---:|
| Thinker calls | 100 | 100 |
| Object thinker calls | 256,800 | 256,800 |
| Player search calls | 22,017 | 22,017 |
| Solid sight calls | 42,952 | 42,952 |
| Blocked sight results | 42,952 | 42,952 |
| Visible sight results | 0 | 0 |
| Support calls | 258,666 | 258,666 |
| Position calls | 1,866 | 1,866 |
| Players acquired | 0 | 0 |

| Timing metric | OFF | ON |
|---|---:|---:|
| Thinkers inclusive | 14.9636616 s | 4.4420520 s |
| Mobj inclusive | 14.9554847 s | 4.4343972 s |
| Player search inclusive | 14.8807435 s | 4.3641800 s |
| Solid sight inclusive | 14.8740478 s | 4.3582176 s |
| Support inclusive | 8.2786 ms | 8.1919 ms |
| Position inclusive | 3.3539 ms | 2.2059 ms |
| Mean solid sight query | 346.29 µs | 101.47 µs |
| Median thinker tic | 121.24675 ms | 3.12935 ms |

Thinker speedup is 3.3686× and duration reduction 70.31%. Solid sight duration drops 70.70%; it accounts for nearly all of the matched thinker time saved. The optimization is not a result of fewer object thinkers, fewer player searches or fewer recorded sight queries. The observed sight answers agree in this all-blocked interval. This is not a complete AI equivalence proof: positive visibility, target acquisition, future RNG/state evolution and all mutation paths need separate evidence if changed later.

### 4.1 Native sight architecture to preserve

`linuxdoom-1.10/p_sight.c` calls `SV_Sight` first. A nonnegative solid result supersedes classic REJECT/BSP sight. `platform/solid_runtime.cpp` can perform up to three ray evaluations for a sight check; `MapWorld::ray` traverses tile geometry and uses the ray-mesh cache. `MapWorld::tile` constructs density/base data and mesh on misses. Exact result caching is distinct from geometry caching. Idle negative-search reuse in `p_swarm.c` historically excludes destruction/solid modes; do not remove those restrictions or move classic REJECT ahead of solid sight just to improve performance. Destructible geometry and moving sectors can change visibility. No default negative sight-result caching was involved in either final benchmark.

## 5. Solid-world cache and reconstruction results

### 5.1 Matched level tic 114 checkpoint

The following cumulative counters are read from `SOLID sight meshes tic 114:` and `SOLID volume cache tic 114:` in each game log. Level tic is not the same as absolute game tic. The total mesh accesses match exactly.

| Metric | OFF | ON |
|---|---:|---:|
| Ray mesh byte budget | 67,108,864 (64 MiB) | 134,217,728 (128 MiB) |
| Ray-mesh hits | 1,524,279 | 1,547,900 |
| Ray-mesh misses | 28,317 | 4,696 |
| Total accesses | 1,552,596 | 1,552,596 |
| Hit percentage | 98.18% | 99.70% |
| Ray-mesh evictions | 24,218 | 0 |
| Resident ray tiles | 4,099 | 4,696 |
| Accounted ray bytes | 67,041,108 | 75,999,012 |
| Volume requests | 28,431 | 4,810 |
| Volume misses | 28,191 | 4,697 |
| Resident volume tiles | 2,048 | 2,048 |
| Volume evictions | 26,143 | 2,649 |
| Linear eviction scan visits | 53,540,864 | 0 |
| Indexed selections | 0 | 2,649 |

The optimized resident ray working set is approximately 72.48 MiB at this checkpoint, exceeding the original 64 MiB budget. Retaining more mesh tiles avoids expensive density/triangle reconstruction. Misses fall 83.42% in the ray cache and 83.34% in the volume cache. A 98% hit rate can still be expensive when each miss has a large construction cost. Keep 128 MiB as the production default. Byte accounting is not process RSS; tile-count cap and other caches still matter. The historical 16,384 ray-tile ceiling remains relevant on giant maps. Do not automatically increase memory without measured residency and pressure evidence.

### 5.2 Indexed volume eviction (Solid Sight 3.0a)

The original volume cache performs a complete ordered-map scan for the least recently used unedited tile once the 2,048 threshold is reached. The new ordered index maintains unedited candidates keyed by recency and tile key, preserving equal-timestamp ordering and edited-tile protection. It changes eviction selection, not density math or sight answers. Maintain index consistency through insertion, access, edit state changes, reset, height changes and load. Failure/verification mismatch must return to the original selection algorithm.

Historical Oku Test A/B at level tic 2: both 52,909 requests, 50,861 evictions, same ray hits 393,933 and misses 52,905; original 104,163,328 scan visits, indexed zero. Test C compared 71,686 indexed selections against legacy with zero mismatches; Test B reached 129,112 indexed selections and zero scans at tic 5. This direct equivalence evidence supports default activation even though the original standalone benchmark did not measure native elapsed timing. The final dmnsns test additionally confirms usage and combined simulation savings.

### 5.3 Reconstruction at level tic 105 (before edits/height updates)

| Cumulative metric | OFF | ON | Reduction |
|---|---:|---:|---:|
| Tile updates | 26,024 | 4,697 | 81.95% |
| Update elapsed time | 3,666.509 ms | 1,787.923 ms | 51.24% |
| Base scope | 2,177.895 ms | 1,583.169 ms | 27.31% |
| Replay scope | 2.857 ms | 0.633 ms | 77.84% |
| Mesh scope | 1,466.742 ms | 200.635 ms | 86.32% |
| Height changes | 0 | 0 | — |

Different cache budgets and reconstruction policies are changed together. The number of tiles rebuilt differs dramatically. Do not divide these totals into claims about a particular algorithm's speedup; for example, cache-hit avoidance changes the set of reconstructed tiles. Base, replay and mesh are nested inside update; height updates can enclose update scopes.

### 5.4 Runtime activity after edits and moving sectors

Latest periodic ON counters (not a single synchronized checkpoint):

| Counter | Value | Level tic |
|---|---:|---:|
| Spatial support checks / bypasses | 3,397,018 / 3,397,018 | 1024 |
| XY replay hits / misses | 571,063 / 933 | 1015 |
| Shape replay hits / misses | 37,710 / 1,359 | 1015 |
| Shape replay replacements | 54 | 1015 |
| Shape replay accounted bytes | 10,158,080 | 1015 |
| XY replay accounted bytes | 4,866,048 | 1015 |
| Eligible slice tiles | 350 | 1015 |
| Reused / total slices | 3,837 / 5,600 | 1015 |
| Indexed volume selections | 3,830 | 1024 |
| Geometry-changing sector updates | 824 | 1024 |
| Successful blast/excavation changes | 1 | 1024 |
| Collapse changes / noops | 0 / 1 | 1024 |

At game tic 677 / level tic 434 the optimized renderer logged a four-lane tile dispatch for four jobs and 6,516 input triangles (`build_ms 0.073`, `finalize_ms 0.071`, scratch payload 2,359,296 bytes). Vertex reuse on that sample logged 274 original-field hits, 98 misses, 195 gradient hits, 75 misses. These establish that the paths actually executed. Four logical lanes do not necessarily mean four physical CPU cores. The latest support/shape counters have verification disabled; zero mismatch counters with `verified=0` are not runtime equivalence checks. The empty-journal support shortcut remained enabled in both final tests. The spatial bypass and cut-index support must retain fail-open behavior; when the index is incomplete or the query unsupported, use the original predicate/solver.

## 6. Moving-sector relighting

Both logs contain eight `Lighting relight tic` lines; seven have 246,909 sources and one has 227,916. Report medians across those eight rows, not every render frame.

| Metric | OFF (`-linearrelightmarks`) | ON | Reduction |
|---|---:|---:|---:|
| Median wall-strip tests | 6,191,196 | 7,739 | 99.87% |
| Median marked units (`marks`) | 527 | 58 | 88.99% |
| Median mark time | 8.9165 ms | 0.0805 ms | 99.10% |
| Median setup time | 10.1475 ms | 1.2035 ms | 88.14% |
| Median worker time | 119.0125 ms | 118.9935 ms | ~0.02% |

This supports spatial selection as a major main-thread setup/marking improvement. The worker computation remains a substantial cost. The differing `marks` count is expected to require interpretation against the actual dirty-region representation; source populations match, but identical dirty sets and lighting pixels are not established by these logs. If relight correctness is revisited, compare dirty wall strips, affected cells, emitter reach and final uploaded textures for a deterministic movement sequence. Do not claim the reduction proves exact illumination equivalence. Maintain immutable snapshots, worker/main-thread ownership, revisioned publication, off-camera light contributions and pending changes. The existing linear path is retained for diagnostics and rollback.

## 7. Renderer and Smart Visibility

### 7.1 Final dmnsns frame-history CPU medians

| Metric (ms) | OFF | ON |
|---|---:|---:|
| Outside renderer | 269.8166 | 4.7860 |
| Frame preparation | 136.9788 | 15.0122 |
| Geometry | 135.1710 | 12.8128 |
| Upload CPU | 0.8342 | 0.7859 |
| Encode CPU | 0.3946 | 0.3880 |
| Submit CPU | 0.1109 | 0.0783 |
| Acquire wait | 0.0221 | 0.0128 |
| Masks | 1.5029 | 1.1616 |
| Effects | 0.2391 | 0.2385 |

These are observed session comparisons with different destruction/camera states. They are not evidence that Smart Visibility alone reduces geometry by 90%. The tracer reports no actual GPU execution timestamps; encode, submit and acquire CPU intervals are not GPU execution measurements. Avoid combining median child scopes into a total.

### 7.2 Correct regional fallback in dmnsns

The ON startup line requests regions, actor jobs, regional actors, compact actor prep, liquid actors and props. Yet all recorded `SMART REGIONS` diagnostics indicate `applied=0`; 568 report `height_transfer` and 833 `world_fallback` (sampling across the session). Loading, height-transfer sectors and later incompatible excavation conditions prevent regional selection. `SMART ACTOR PREP` cannot use its compact regional path without a valid region. Regional liquid and prop candidates remain inactive. Compact lighting dispatch still works when the regional path is not applied, e.g. at early level tic 2: 2,428 actor records, 1,237 frustum-rejected, 1,191 dispatched. The OFF startup disables compact dispatch; it dispatches all 2,428 jobs in the corresponding early diagnostics. Small differences in camera and frustum count are present. These safeguards are intentional; do not remove them to make a benchmark report more rejected geometry.

### 7.3 Historical Oku results and implementation context

The earlier benchmark map `oku2v31.wad` MAP01 contains 27,700 THINGS records, 24,023 linedefs, 15,968 subsectors and 3,797 sectors. THINGS entries are not runtime actor counts. The start area was a small disconnected room network: 12 connected sectors, 93 component leaves, 100 component lines, 28 boundary lines. Frustum-only rejection was not an occlusion/region proof; it accepted much of the distant map aligned with the viewing direction. Earlier native trace found 17,471 solid sight calls and 66.2166 s in solid sight across four thinker tics. The renderer and simulation problems were independent.

| Milestone | Mechanism / retained evidence | Timing or workload result |
|---|---|---|
| M1 | Ordered XY bounds tree; conservative, ordered candidate equivalence | 42/42 verified candidate lists in runtime B; no isolated timing gain; optional |
| M2 | Disconnected component envelope + opaque boundary and camera eligibility; fails open | 63,036→732 triangles; 10.557→6.435 ms geometry median (39.05%) |
| M3 | Ordinary living monster regional rejection; compact lighting dispatch | 27,412 dispatched →7,648 at M3 C; outer actor median 16.2665→13.9325 ms (different leveltic for C) |
| M3.1a | Separate metadata and lighting payload; retain maintenance callbacks and order | 27,412→7,646 full records; outer actor 14.238→13.561 ms in A/B; verified standalone packing |
| M3.1b | Conservative liquid eligibility outside near collar range; preserve sink placement | 1,474 additional liquid candidates rejected; A/B timing confounded by leveltic and dry rejection differences |
| M3.1c | Narrow ordinary pickup/decoration allowlist | 3,310 pickups +59 decorations rejected; 6,172→2,803 active records; outer actor 13.1755→11.0585 ms (16.07%) |

M3.1c matched logged leveltic/region/actor counts: 14,536 ordinary frustum rejects, 5,230 dry regional rejects, 1,474 liquid regional rejects, 3,369 prop rejects, 2,803 remaining of 27,412. Cumulative record reduction 89.77%. M3.1c per-sample geometry+outer actor median 19.8735→17.6485 ms; not equivalent to FPS. A prior uncullled world sample contained 151,382 triangles; the cumulative 151,382→732 (99.52%) comparison spans different configurations, not an isolated M2 effect. Use the frustum→region result for the M2 A/B comparison. M3.1a only skips wound maintenance math if the original requirement predicate is false; art/cache access and active gameplay-related maintenance must be preserved. M3.1c logged 3,369 such noops for rejected props.

Critical constraints: no global actor deletion, no arbitrary far distance cutoff, no change to native thinkers or collision. Region selection is conservative and limited by camera, topology, opaque boundary validation, height-transfer/solid geometry and secondary-view conditions. Preserve required shadow bounds, art offsets, wound maintenance, Vile/death associations, projectile callbacks, decorative ambience, liquid foot placement, off-camera lighting and sprite processing order. The renderer still scans some global line/actor lists to maintain state. Do not assume every rejected actor otherwise generated pixels or that geometry traversal has become purely local.

## 8. Recovered historical optimization history

The uploaded archives recover the earlier development track independently of the lost conversation. Read the original archive README and raw benchmark files for each stage before modifying its implementation. Do not install old replacement files over the current repository: later stages supersede earlier class layouts, includes and activation policies.

### 8.1 Solid-world stage ledger

| Stage / archive | Implemented approach | Correctness evidence recovered | Performance evidence recovered |
|---|---|---|---|
| Negative sight experiment (`HELLFORGE-solid-sight-experiment.zip`) | Exact ordered observer/target fixed-point x/y/z/height; negative answers only; bounded 4-way cache | Exact keys, forced collisions, reset/invalidation, stubbed dispatcher; synthetic 143,348 hits | No complete real-map mutation or answer-equivalence acceptance. Keep optional |
| Stage 2 (`HELLFORGE-solid-world-performance-update.zip`) | Bounded XY-distance LRU; vertical field reuse; independent ray-mesh cache/core improvements | 15,000 inputs in cached/uncached modes (30,000 ray evaluations), matching geometry digest `9289f2c000f3b832` | Three baseline 582.894/601.881/598.407 ms vs updated 500.877/552.445/533.361 ms; standalone fixture |
| Stage 3 (`HELLFORGE-solid-support-fast-update.zip`) | Empty excavation journal returns original support sentinel; avoids stamp/cache bookkeeping and unnecessary clock reads | Stub dispatch tests: empty journal, first cut, unsupported mode, reset and refresh | Runtime bypass counters in final logs; no isolated elapsed gain established here |
| Stage 4 (`HELLFORGE-stage4-spatial-excavation-update.zip`) | Bounded spatial cut index, exact legacy predicate checks | 183,900 predicate comparisons; moving anchors, cut boundaries, malformed load, collapse, save/reload; matching Stage 2 digest | 500,000 queries, 128 cuts: 223.068→34.2234 ms, 84.66% lower predicate time; mostly unaffected synthetic workload |
| Stage 4B.1 (`HELLFORGE-stage4b-reconstruction-update.zip`) | Indexed replay candidate selection, original sample reuse and per-update depth memoization | 252 cuts, 32 height changes, 67,584 bitwise density comparisons, fits/rays and save bytes; digest `9efa506187657853` | ~80.2% lower sample scope across three runs; moving-height timings overlap, no robust height speedup established for this stage alone |
| Stage 4B.2A (`HELLFORGE-stage4b-vertex-and-replay-update.zip`, replay README) | Exact XY replay depth/permission reuse | 82,944 exact checks; 67,584 density comparisons; same movement digest | Height scope 309.3213→277.2877 ms (10.36%); nested replay 148.5227→128.9253 ms |
| Stage 4B.2B (`HELLFORGE-stage4b2b-slice-and-cell-mask.zip`) | Reuse unchanged density slices and skip inactive mesh cells | 1,987,673 ordered triangle comparisons over 80 tile fixtures, same movement and renderer digests | Height 283.659→220.9605 ms (22.10%); mesh 122.182→63.57265 ms (47.97%); only two final combined repeats, third timed out |
| Stage 4B.2C (`HELLFORGE-stage4b2c-replay-shape-update.zip`) | Bounded exact shape cache keyed by committed cut/tile/Z displacement; avoid pending IDs | 1,929,329 verified hits plus 36,528 reload hits; edge fixture 82,544 before load, 23,310 after load, 3,888 after reset; no mismatch reported | Height 222.868→196.618 ms (11.78%); replay 123.672→84.559 ms (31.63%) |
| Stage 4B.3A (`HELLFORGE-stage4b3a-skin-update.zip`) | Fast polygon/skin partition | 24,000 triangles, 596,679 polygons, 2,186,815 ordered vertices, exact bytes; renderer fixture digest `57544d88064ca9f3` | 317.687→146.226 ms (53.97%) partition fixture |
| Stage 4B.3B (`HELLFORGE-stage4b-vertex-and-replay-update.zip`, vertex README) | Reuse original field and gradient evaluations | 639,186 matching output vertices, same renderer digest | Complete solid-mesh fixture 139.23075→72.181175 ms (48.16%) over 20 frames |
| Stage 4B.3C (`HELLFORGE-stage4b3c-parallel-tiles.zip`) | Plan jobs serially, four logical lanes, immutable inputs, ordered main-thread finalization | Constant and rich callback digests `57544d88064ca9f3` / `fc0f3614a8b37b13`, 639,186 vertices; serial comparison; small-job non-dispatch; mock threaded fixture | Complete fixture 79.180575→64.99425 ms (17.92%); one profiled pair tiles scope 26.846→12.329 ms |
| Solid Sight 3.0a (`SolidSight-3.0a.zip`) | Ordered index of evictable unedited volume tiles | Standalone randomized selections; real Oku 71,686 exact legacy comparisons, zero mismatches | 104,163,328 scan visits removed at matching Oku tic 2; final combined dmnsns benefit |

The fixture timing percentages above are reductions in elapsed time, not increases in FPS. They cover different test workloads, different nested scopes and different previous-stage baselines; do not add or multiply them into a cumulative gameplay speedup. The 4B.1 sample reduction is calculated from the three values in its README (legacy mean ~66.63 ms, indexed mean ~13.18 ms). Recover actual fixtures before attempting further tuning; no need to reimplement existing algorithms.

### 8.2 Critical solid-world invariants

- `MapWorld` owns a single damage field in world coordinates, with tiles as cache materializations; damage must not become tile-local.
- Cut journal ordering is meaningful for joined excavation; indexed candidates must preserve journal order and include an uncommitted tail where required. Unsupported range, incomplete index, capacity exhaustion and invalid inputs must fail open.
- Moving anchors translate correctly with the owning sector plane. Original-depth/protection/permission tests and exact rounding must remain consistent. Replay shape must not memoize pending cuts whose IDs could be reused after rollback.
- Cached and uncached rays, collision/support outputs, tile seams, saved journal bytes and restored density/mesh output must remain consistent. Geometry cache residency is not equivalent to authoritative geometry revision.
- Ray geometry cache, negative answer cache, XY cache, replay shape cache and collision-volume cache have distinct lifetimes, keys and capacity constraints. Do not conflate their invalidation or increase all budgets together.
- Partition/vertex output ordering, texture/material ownership and mode bits must not change. Parallel jobs read immutable volumes and use lane-local scratch; keep engine helpers (`R_PointInSubsector`, sector mode, rubble tint), publication and assembly on the main thread. Preserve the existing >=4 invalidated tile jobs and >=4,096 input triangle dispatch gate, and synchronous join contract. Archive worker fixtures are not a sanitizer test of the production pool.

### 8.3 Historical verification limits

The stage archives report successful standalone GCC C++17 comparisons. The prior recovery audit also rebuilt a compatible archived core and reran world regression and replay-shape edge tests; those passed, but were not a build of current Windows HEAD. The fresh combined runtime evidence establishes actual execution of the production implementation, not exhaustive equivalence across every map and engine mode. No formal complete visual acceptance suite, race sanitizer campaign, all-capacity-exhaustion campaign or full mutation coverage for the optional answer cache is documented. Preserve these distinctions.

## 9. Other retained optimization families and feature boundaries

| Family | Disposition | Maintenance note |
|---|---|---|
| Persistent lighting cache | Existing enabled configuration retained; do not force unrelated settings | Preserve cache identity, resource/mask hashes, source ordering, direct generation and dependencies. Historical Oku sprite grid expected 237,447,504 bytes exceeded 64 MiB per-entry limit; separate future persistence opportunity |
| Animated wall-emission history | Default-on in preceding source audit | Exact translated texture, mask hash and UV bounds; animated material and unchanged span only. 8,192 entries per history and 16 MiB vector payload limit for points; skip admission when full. Clear on material replacement and surface reset. `-nowallemissionhistory` rolls back history, not the base cache |
| Analytical fog/mist shader optimizations | Integrated source, not a toggleable optimization | Early depth reject, delayed extinction, reused ray distance, zero-energy skip; preserve density cap and original model. Verify embedded generated shader matches GLSL on next build. No isolated GPU timing in final A/B |
| Mist topology preparation | Persistent topology/compact ordering present in preceding source audit | Maintain current blend ordering, moving-height eligibility and resource lifecycle; CPU caching alone does not remove dynamic uploads |
| Physical Environment Lighting M1/M2 | Retain existing implemented models and material behavior | Enhanced compatibility default; Hybrid/Physical are visual alternatives, not speed toggles. M1/M2 archive/spec describes effective model, material identity, coverage and inactive-source rules. Earlier reported tests are not new acceptance runs |
| Physical Lighting M3/M4 | Preserve implemented reactive/sky/relight paths | Do not claim all proposed milestones finished. Spatial relight marking is runtime confirmed; other design proposals remain distinct |
| Environmental Footprints 1.0 | Preserve cosmetic master setting (original intended default OFF) | Child water/blood/mud settings and persistence remain user choices; not part of the optimization rollback |
| Performance Hotspot Tracer | Keep available, diagnostics opt-in | Earlier M2–M8 roadmap is a proposal, not proof of completion. Schema-2 renderer exports usable; GPU execution timestamps unavailable on this backend |
| Classic monster hibernation, conservative population policy | Preserve existing settings and restrictions | Do not use reduced simulation fidelity as an optimization metric; final matched native workload supports same recorded calls/outcomes |

The wall-emission archive describes a candidate for a recurring ~83 ms geometry spike, not proof that the entire spike was eliminated. A dedicated replay of the same animated-material viewpoint with `-profilespikes` and `-nowallemissionhistory` is the appropriate isolation test. The fog specification originally targeted Ultimate Doom E4M2; it is not a measured result from dmnsns. The project-owner report and prior source review support retaining these changes, but do not invent shader speedups or claim all planned features are implemented.

## 10. Final activation and rollback policy

### 10.1 Observed startup configuration in final executable

| Optimization | Test A default | Test B rollback | Individual control / note |
|---|---|---|---|
| Ray mesh geometry cache | 128 MiB | 64 MiB | `-solidraycache64`, `-solidraycache128`, `-solidraycache256`; existing geometry cache remains enabled in both |
| Indexed volume eviction | 1 | 0 | `-nosolidvolumeindex` |
| Spatial support | 1 | 0 | `-nosolidsupportspatial` |
| Cut reconstruction | 1 | 0 | `-nosolidcutreconstruction` |
| Skin partition | 1 | 0 | `-nosolidpartitionfast` |
| Vertex reuse | 1 | 0 | `-nosolidvertexreuse` |
| XY reuse | 1 | 0 | `-nosolidreplayxy` |
| Slice reuse | 1 | 0 | `-nosolidslicereuse` |
| Cell mask | 1 | 0 | `-nosolidcellmask` |
| Parallel tiles | 1 | 0 | `-nosolidtilethreads` |
| Replay shape | 1 | 0 | `-nosolidreplayshape`; requires indexed reconstruction |
| Negative sight results | 0 | 0 | `-solidsightresultcache` opt-in; verify separately |
| Empty-journal support fast path | 1 | 1 | `-nosolidsupportfast` is a separate legacy-control switch |
| Regional world | requested 1 | requested 0 | `-nosmartregions`; runtime fallback retained |
| Compact lighting jobs | requested 1 | requested 0 | `-nosmartactorjobs`; compact prep can also compact dispatch |
| Regional actors | requested 1 | requested 0 | `-nosmartactors` |
| Compact actor prep | requested 1 | requested 0 | `-nosmartactorprep` |
| Regional liquid actors | requested 1 | requested 0 | `-nosmartliquidactors` |
| Regional pickups/props | requested 1 | requested 0 | `-nosmartprops` |
| Hierarchical frustum M1 | 0 | 0 | `-smartvisibility` optional; `-nosmartvisibility` disables |
| Wall emission history | Intended enabled | Explicit rollback requested | `-nowallemissionhistory`; not independently isolated by this capture |
| Spatial relight marks | Optimized | Linear | `-linearrelightmarks` |

Normal startup requires no positive optimization arguments. Existing mode and runtime compatibility gates remain authoritative. A configured-on optimization may be inactive in a particular map or frame. Keep all old positive switches for reproducibility; negative switches should win over corresponding enables. Recheck actual local definitions when editing rather than assuming this table documents every future flag. The cache capacity conflict policy should be confirmed in current source; expected consolidation convention is the smallest explicitly requested capacity, with master rollback restoring 64 MiB.

Test A log:

```text
[SOLID OPTIMIZATIONS] sight_result_cache=0 ray_cache_mib=128 support_spatial=1 cut_reconstruction=1 partition_fast=1 vertex_reuse=1 replay_xy=1 slice_reuse=1 cell_mask=1 tile_threads=1 replay_shape=1 volume_index=1 master_off=0; replay_shape_requested=1 replay_shape_effective=1 support_spatial_requested=1 support_spatial_effective=1 volume_index_requested=1 volume_index_effective=1
[SMART OPTIMIZATIONS] requested regions=1 actor_jobs=1 actors=1 actor_prep=1 hierarchy=0 master_off=0 liquid_actors=1 props=1; runtime eligibility guards retained
```

Test B log:

```text
[SOLID OPTIMIZATIONS] sight_result_cache=0 ray_cache_mib=64 support_spatial=0 cut_reconstruction=0 partition_fast=0 vertex_reuse=0 replay_xy=0 slice_reuse=0 cell_mask=0 tile_threads=0 replay_shape=0 volume_index=0 master_off=1; replay_shape_requested=0 replay_shape_effective=0 support_spatial_requested=0 support_spatial_effective=0 volume_index_requested=0 volume_index_effective=0
[SMART OPTIMIZATIONS] requested regions=0 actor_jobs=0 actors=0 actor_prep=0 hierarchy=0 master_off=1 liquid_actors=0 props=0; runtime eligibility guards retained
```

### 10.2 Master rollback discrepancy (open until isolated)

The original final patch intended `-nosmartoptimizations` to disable the recent Smart Visibility family and indexed eviction. The later solid-world default consolidation reviewed on GitHub narrowed master rollback semantics, retaining separate switches for some of these features. The latest A/B runtime confirms the *combined* switches disable all listed paths. It does not demonstrate that the master alone has the same coverage, because Test B explicitly includes individual rollback switches.

Do not infer a failure or success of master-only rollback from Test B. Before changing anything, inspect local `geometry.cpp`, `solid_runtime.cpp`, the solid mesh includes and the shared configuration policy. Run a master-only configuration check. If the intended unified rollback is missing, reconcile only activation checks and documentation. Preserve unrelated older production behavior, user settings and the underlying ray geometry cache. Keep individual rollback switches. Avoid another algorithm patch. Distinguish the unified master rollback scope (recent consolidation families) from an extended historical rollback (older frustum/support/wall-emission/relight changes may need separate flags). Update `SOLID-WORLD-DEFAULTS.md` and companion report with exact effective behavior, not desired behavior stated as fact.

## 11. Diagnostic controls and repeatable benchmark recipes

### 11.1 Reproduce the final A/B configuration

Use the same build, WAD stack, F4 settings, gameplay modes, cache warmness, initial position/save and input sequence. These are the previously supplied launch recipes; the uploaded logs confirm the resolved major switches, but do not include a complete independently verified command-line echo. Retain the full invocation in future evidence. Supply absolute writable directories to the native profiler; `-profilemonsters` without its directory argument is not sufficient. These are additional arguments, not a substitute for the existing game/WAD/solid-map launch configuration.

**A — production defaults with diagnostics:**

```text
-profilemonsters "C:\HELLFORGE-Profiles\Test-A-ON" -profilesolidraycache -profilesolidsightresults -profilesolidvolumeindex -profilesolidreconstruction -profilesoliddraw -profileskins -profilesmartactors -profilesmartregions -profilelighting -profileworldvisibility -profilegeometry
```

**B — consolidated rollback with identical diagnostics:**

```text
-nosmartoptimizations -nosmartvisibility -nosmartregions -nosmartactors -nosmartactorjobs -nosmartactorprep -nosmartliquidactors -nosmartprops -nosolidvolumeindex -solidraycache64 -nosolidsightresultcache -nowallemissionhistory -linearrelightmarks -profilemonsters "C:\HELLFORGE-Profiles\Test-B-OFF" -profilesolidraycache -profilesolidsightresults -profilesolidvolumeindex -profilesolidreconstruction -profilesoliddraw -profileskins -profilesmartactors -profilesmartregions -profilelighting -profileworldvisibility -profilegeometry
```

Do not add positive optimization flags to normal gameplay; diagnostics are only for tests. The rollback does not recreate the original historical executable: integrated shader and core math improvements remain. A separate extended legacy test can append `-nosolidsupportfast -noworldculling`. Avoid `-nosolidsightcache` on giant maps unless deliberately investigating the geometry cache with a bounded small-map test; that removes the existing ray-mesh cache and may make simulation extremely slow. Keep ordinary and optional optimization distinctions.

### 11.2 Diagnostic index

| Flag | Output / purpose |
|---|---|
| `-profilemonsters <directory>` | Native scopes, counters, population, threads, histogram, search visibility, calibration/status, actor types |
| `-profilesolidraycache` | `SOLID sight meshes`: hits, misses, evictions, tiles, bytes, budget |
| `-profilesolidsightresults` | Exact negative answers, mutation counters, support bypasses; periodic reconstruction reporting when enabled |
| `-profilesolidvolumeindex` | `SOLID volume cache`: requests, misses, scan visits, indexed selections, failures, verification |
| `-profilesolidreconstruction` | Cumulative height, base, replay, mesh times and candidate counts, slice/XY/shape reuse |
| `-profilesoliddraw`, `-profileskins` | Geometry rebuild phases, skin partition, vertex reuse, parallel tile dispatch |
| `-profilesmartregions` | Component size, retained leaves/lines, selected flats, fallback reason |
| `-profilesmartactors` | Metadata, eligibility/fallback counts, dispatched/active records, liquids/props, actor prep |
| `-profilesmartactordetail` | Per-rejected/active draw timing; intrusive per-record clock overhead; separate attribution run |
| `-profileworldvisibility` | Candidates/accepted leaves/lines and triangle counts, geometry duration |
| `-profilelighting`, `-profilegeometry` | Lighting and geometry phases; sampled logs, not necessarily one line per frame |
| `-profilespikes` | Wall-emission coverage/cache restores and frame/geometry spikes; add to both sides for isolation |

Verification is a separate correctness session. Known historical verification switches include `-verifysolidsightresultcache`, `-verifysolidsupportspatial`, `-verifysolidvolumeindex`, `-verifysolidreplayshape`, `-verifysolidtilethreads`, `-verifysmartvisibility`, `-verifysmartactorprep`, `-verifylightthreads`, `-verifysurfacecache`. Resolve exact current switch names and build requirements locally. Verify counters must be nonzero before interpreting zero mismatches as evidence. Do not combine verification timing with performance claims. Native report writing requires normal termination; keep separate output directories and preserve entire report including status/calibration.

### 11.3 Recommended isolation scenarios if development resumes

| Question | Scenario | Compare only |
|---|---|---|
| Ray cache residency | dmnsns stationary spawn, same first N thinker tics | 64 vs 128 vs 256 MiB on same index/reconstruction policy |
| Eviction indexing | Same capacity and same geometry state | Indexed vs legacy; match selections with verification in separate run |
| Regional rendering | Oku eligible spawn, no excavation/fallback | Same frustum baseline vs regional, same camera/leveltic |
| Damaged platform work | Same saved cut journal, repeat same floor/door sequence | One reconstruction/partition/parallel option at a time; verify output first |
| Wall emissions | Abandon or previously reproduced animated texture view, multiple cycles | Wall history on/off; same translated-material sequence |
| Atmospheric workload | Ultimate Doom E4M2, identical view and settings | Current shader vs pinned prior shader build only if needed; GPU timestamps if supported |
| Relighting | Same source set and moving-sector sequence | Spatial vs linear marking; compare final dirty regions and lighting |
| Ordinary-map regressions | Stock DOOM II MAP01 / known regression saves | Normal defaults vs targeted rollback; verify visual and gameplay behavior |

For speed tests use at least two alternating repetitions where practical (ABBA, more if noisy), matched saves/inputs and matched simulation intervals. Warm each configuration's lighting cache first; capture cold loading separately. Separate renderer and native report windows, use eligible frames only, record frame time percentiles rather than just averages, and compare actual executed simulation work. Keep diagnostic overhead constant. Repeat the most important result with profiling and verification disabled and only the necessary renderer capture enabled. Never reduce effects or AI load to call it a fidelity-preserving speedup.

## 12. Open issues and closure instructions for Codex

The optimization algorithms are frozen. No new speculative optimization is required to close this cycle. A successful final combined runtime exists (the logs show both executions exiting normally); final integration acceptance is not a claim that every map or every lifecycle case was tested.

### 12.1 Lighting-cache identity discrepancy — targeted check

| Bake stage | OFF | ON |
|---|---|---|
| Restored / eligible | 6/6 | 4/6 |
| Total loading summary | 795.592 ms | 6,401.815 ms |
| `lights_hf2` result | HIT | MISS_NO_FILE / STORED |
| `lights_hf2` key | `cb6b72b7214960c7` | `76ba989ddaffe489` |
| `lights_hf2` source hash | `1d52641dd3a78010` | `d6317060d87206fb` |
| `lights_hf2` checksum | `8e16a90fd30e2135` | `8e16a90fd30e2135` |
| `grid_hf2` result | HIT | MISS_NO_FILE / STORED |
| `grid_hf2` key | `44380d865fd5243f` | `eade215ffe965f8d` |
| `grid_hf2` checksum | `2d5ada0c97cf0dff` | `8da2e41f688e8fb3` |
| Static light / panel count | 18,993 / 10,204 | 18,993 / 10,204 |

The direct baked-light output checksum is identical despite different source hashes/cache keys. Sprite-grid checksum is different. Geometry, atlas and relevant listed input/layout/algorithm hashes match for these respective stages. This is not sufficient to diagnose a stale cache, altered lighting, nondeterminism or source-order defect. The tests start at different absolute game tics and load histories; compare stable input definitions and effective material/animation/sector/light state. Do not claim loading performance regression or corruption solely from these observations. Do not flush user caches or weaken cache identity as a quick fix.

Targeted follow-up only: reproduce the same deterministic initial state in both configurations, record resolved source list/order and cache fingerprints; build/reload both grids under matching inputs, inspect actual probe/grid output or controlled captures. Confirm cold/warm behavior within each configuration. If a defect is proven, fix only the responsible identity, ordering, or invalidation path and rerun the narrow affected regression. If inputs legitimately differ, document why. The identical direct checksum does not establish sprite-grid equivalence.

### 12.2 Acceptance checklist

- [x] Final combined executable launched in both default and combined rollback configurations.
- [x] Both completed gameplay and normal termination; native profiler reports no dropped samples or stack errors.
- [x] Startup resolved settings recorded; actual solid-world reconstruction and cache use observed.
- [x] Matched 100-tic simulation workload and blocked visibility results agree.
- [x] Earlier Oku region and eviction equivalence evidence retained.
- [ ] Confirm master-only rollback on current local code; reconcile if necessary.
- [ ] Resolve or explain sprite-grid identity/checksum discrepancy with focused test.
- [ ] Confirm final local Release Vulkan build and generated shader resources match the intended revision, if source changes are made after this benchmark.
- [ ] Check representative save/reload, moving sectors, destruction and ordinary-map presentation; record actual coverage instead of declaring universal equivalence.
- [ ] Preserve raw archives and update current-default notes in companion documentation.

Negative sight-result cache remains experimental. If explicitly revisiting it, use `-solidsightresultcache -verifysolidsightresultcache -profilesolidsightresults -profilesolidraycache` with the existing solid-map mode, and verify across actual movement, positive/negative visibility, sector changes, excavation/collapse, level reset and save/load. Compare legacy results and lazy geometry side effects. Then benchmark without verification. Until that evidence is complete, keep it optional. M1 hierarchy stays optional because independent performance gain was not established.

### 12.3 Minimal Codex handoff

Work against the current local checkout, read README, BUILDING.md, applicable AGENTS.md, this report and the two companion optimization documents. Record revision and working-tree state; preserve all unrelated changes. Do not reapply historical ZIPs. Inspect actual master/individual rollback and dependency policy. Correct confirmed discrepancies only, preserve all enabled optimization algorithms, and leave diagnostic/verification modes off in normal gameplay. Perform the targeted cache identity check if practical using the existing local WAD/build/test tools. Document blockers instead of speculating. Build the relevant Release target after any code edits and validate the startup policy and narrow affected regression cases. Report exact files changed and actual test results. Do not introduce new speculative acceleration work, change feature defaults, alter simulation, or run a broad test campaign as part of closure.

## 13. Future tuning and regression guide

### 13.1 Diagnose before editing

| Symptom | First evidence to inspect | Candidate direction (not implemented here) |
|---|---|---|
| Slow/blocked simulation on enormous maps | `solid_sight`, native per-tic counts, cache misses and tile rebuild cost | Bounded residency policy, exact traversal acceleration, conservative geometry-aware visibility prefilter |
| Many misses below byte budget | Ray tile count, cache keys, invalidation reasons | Count-cap pressure or excessive invalidation; do not just increase MiB |
| Expensive damaged moving surfaces | Height/update/base/replay/mesh nested times, slice/shape hits, skin/parallel jobs | Improve only dominant measured phase; preserve journal math, ordering and exact outputs |
| Large actor CPU stage in closed area | Region fallback reason, active records, fallback_other/liquid, rejected maintenance | Spatial presentation indexing or narrower proven eligibility; no arbitrary far culling |
| Geometry CPU spikes after light changes | Wall coverage misses, animation history restores, relight selection/worker/upload | Event-driven source/material maintenance; sparse dirty regions; preserve off-camera emitters |
| Heavy GPU atmosphere or shading | Actual GPU timestamps if supported; pass workload; controlled A/B | Retain analytical model and fidelity; no GPU conclusions from CPU encoding |
| Slow loading | Stage key/checksum, hit rate, entry size and limits | Resolve identity/reuse issues; consider tiled persistence only with budget evidence |
| Intermittent long frames | History P95/P99, peak outside-renderer and nested scopes, incident state flags | Time-aligned simulation/renderer trace; distinguish stalls, waits and CPU work |

Remaining plausible areas from the earlier roadmap include exact solid-ray acceleration, destruction-aware negative-result/idle-search reuse, spatial actor indices, persistent static world geometry, safe pitch-aware portal/BSP visibility, event-driven emitter maintenance, sparse relight uploads, and large-map persistent sprite-grid storage. They are future investigation topics, not requirements or promised speedups. Do not reuse classic REJECT unconditionally for the solid path. Any future parallel changes must preserve main-thread ownership and deterministic publication; any regional changes must retain fallback when proof is unavailable. Maintain compatibility with demos, networking, special sector effects, save/load and destructive mutations.

### 13.2 Primary source map for maintenance

| Repository-relative path (resolve actual local successors) | Responsibility |
|---|---|
| `map_world.cpp`, `map_world.h` | Tile lifecycle, cut index, geometry cache, reconstruction and mutation |
| `map_source.cpp`, `map_source.h`, `volume.cpp`, `volume.h` | Field generation, topology, XY lookup, density/mesh/ray semantics |
| `volume_eviction_index.h` | Ordered eviction selection helper |
| `duct-tape-doom-main/platform/solid_runtime.cpp` | Mode gates, optimization configuration, native sight/support calls, invalidation and diagnostics |
| `duct-tape-doom-main/platform/solid_sight_result_cache.h` | Optional negative result cache |
| `duct-tape-doom-main/linuxdoom-1.10/p_sight.c`, `p_swarm.c` | Native sight dispatch and restricted idle search |
| `duct-tape-doom-main/platform/scene3d/solid_map_mesh.inc`, `solid_mesh.inc` | Skin/replacement tiles, field/vertex reuse, worker scheduling and assembly |
| `duct-tape-doom-main/platform/scene3d/geometry.cpp`, `internal.h`, `scene.cpp`, `wounds.cpp` | World/actor preparation, runtime gates, lifetime, presentation maintenance |
| `duct-tape-doom-main/platform/world_frustum.h`, `region_visibility.h`, `actor_region_visibility.h`, `actor_presentation_jobs.h` | Conservative selection and compact records |
| `duct-tape-doom-main/platform/scene3d/relight.cpp`, `platform/relight_regions.h` | Dirty-region selection, worker snapshot, commit/upload |
| `duct-tape-doom-main/platform/scene3d/surface_lights.cpp`, `wall_emission_history.h` (scene3d) | Emissive source management/history |
| `duct-tape-doom-main/platform/scene3d/bake_lights.cpp`, `bake_cache.cpp`, `thing_light.cpp` | Static sources, fingerprints, sprite-light samples/grid |
| `duct-tape-doom-main/platform/scene3d/atmosphere.cpp`, `platform/shaders/lighting.glsl`, `mist.frag` | Fog/mist CPU and shader paths |
| `duct-tape-doom-main/platform/performance_trace.h`, `monster_profile.h`, actual associated implementation files | Runtime capture and native diagnostics |

Historical source paths are inspection anchors, not instructions to create missing files. Read full affected functions and their dependencies before changing cache, geometry or presentation policy. Preserve current local code rather than replacing with outdated snapshots.

## 14. Evidence inventory and reproducibility

### 14.1 Final raw artifacts

Retain these six original files together, ideally in a versioned evidence archive or repository-appropriate external artifact store. Do not commit licensed WADs, user configuration secrets, machine-specific paths or large diagnostic exports without reviewing project policy. The supplied logs contain local paths; redact a publication copy if required, retain original privately for hash verification.

| Filename | Content |
|---|---|
| `Test A — Optimizations ON (production defaults).log` | Default startup, cumulative native/cache counters, renderer stages |
| `Test B — Optimizations OFF (consolidation rollback).log` | Rollback equivalent |
| `Test A — Optimizations ON (production defaults).zip` | Renderer export, session `1795889481018921600-1` |
| `Test B — Optimizations OFF (consolidation rollback).zip` | Renderer export, session `1795889594463967500-1` |
| `Test-A-ON.zip` | Native profiler output, optimized |
| `Test-B-OFF.zip` | Native profiler output, rollback |

Renderer exports include `frames.csv`, `session.json`, `settings.cfg`, `summary.txt`, `events.jsonl`, `incidents.json`, `hotspots.json`, `lights.csv`, `attribution.jsonl`. Native exports include `scopes.csv`, `counters.csv`, `population.csv`, `threads.csv`, `actor_types.csv`, `query_histogram.csv`, `search_visibility.csv`, `status.txt`, `calibration.txt`. The final four ZIPs passed integrity checks during document preparation. Source archives listed in section 8 were reopened to recover historical evidence. The historical Smart Visibility documentation retains the earlier individual A/B/C results and test-file inventory.

### 14.2 Lightweight calculation recipe

Example using Python with pandas already installed; no network access needed. Run from a folder containing the four ZIPs. Preserve original files; this reads only. It prints full eligible history FPS/percentiles and matched native calls/durations. Inspect actual log counters separately using exact level-tic markers.

```python
from pathlib import Path
from zipfile import ZipFile
from io import BytesIO
import hashlib
import pandas as pd

root = Path('.')
results = {}
for letter, mode in [('A', 'ON'), ('B', 'OFF')]:
    render_zip = next(root.glob(f'Test {letter} — Optimizations {mode}*.zip'))
    with ZipFile(render_zip) as z:
        assert z.testzip() is None
        def read_member(name):
            return z.read(next(n for n in z.namelist() if n.endswith('/' + name)))
        frames = pd.read_csv(BytesIO(read_member('frames.csv')))
        f = frames[(frames.phase == 'history') & (frames.frame_validity == 'eligible')]
        assert f.serial.is_unique
        print(mode, 'eligible', len(f), 'FPS', 1000 * len(f) / f.frame_ms.sum())
        print(f.frame_ms.quantile([.5, .95, .99, 1.0]))
        print(f[['outside_renderer_ms', 'prepare_ms', 'geometry_ms',
                 'upload_cpu_ms', 'encode_cpu_ms', 'submit_cpu_ms']].median())
        settings_hash = hashlib.sha256(read_member('settings.cfg')).hexdigest()
    with ZipFile(root / f'Test-{letter}-{mode}.zip') as z:
        assert z.testzip() is None
        sc = pd.read_csv(z.open(f'Test-{letter}-{mode}/scopes.csv'))
        ct = pd.read_csv(z.open(f'Test-{letter}-{mode}/counters.csv'))
        first = sc[(sc.category == 'thinkers') & (sc.calls > 0)].iloc[:100]
        assert len(first) == 100
        m = sc[sc.tic.isin(first.tic)]
        counts = m.pivot(index='tic', columns='category', values='calls').reset_index(drop=True)
        outcomes = ct[ct.tic.isin(first.tic)].pivot(index='tic', columns='counter', values='value').reset_index(drop=True)
        totals = m.groupby('category')[['calls', 'inclusive_ns']].sum()
        print(mode, totals.loc[['thinkers', 'mobj', 'player_search', 'solid_sight', 'support', 'position']])
        results[mode] = (settings_hash, counts, outcomes, totals)
assert results['ON'][0] == results['OFF'][0]
for name in ['thinkers', 'mobj', 'player_search', 'solid_sight', 'support', 'position']:
    assert results['ON'][1][name].equals(results['OFF'][1][name])
assert results['ON'][2].equals(results['OFF'][2])
a = results['ON'][3].loc['thinkers', 'inclusive_ns']
b = results['OFF'][3].loc['thinkers', 'inclusive_ns']
print('matched thinker reduction %', 100 * (1 - a / b), 'speedup', b / a)
```

### 14.3 Evidence fingerprints

SHA-256 hashes below identify the supplied raw artifacts, not source revision or executable signatures. A later redacted/repacked archive will have a different hash.

| Artifact | SHA-256 |
|---|---|
| `Test A — Optimizations ON (production defaults).log` | `9ba7fc7772336257fd75fc912a35465e893f97863396907827bd1dece2c5642f` |
| `Test A — Optimizations ON (production defaults).zip` | `5d76ad54208d2f932c126e96f1c3cfdf185be35588591e17a1ce86dacc3e4787` |
| `Test B — Optimizations OFF (consolidation rollback).log` | `b642aba4a60efa36384dee8047599623e3eaa8cb6086088e0d1a45deaebfb9d7` |
| `Test B — Optimizations OFF (consolidation rollback).zip` | `1a1c727c1936bca7dc45cbd4ed75e3fd3ff110f6ca01df6b2b1202c46c0dd9d0` |
| `Test-A-ON.zip` | `adee604635b989d952b51ef9ee4a543896097e89f8d078e397b768ae380b29b2` |
| `Test-B-OFF.zip` | `10d120e190ddf628e96e563f31f4ec95449aa841dd469c95961027463c81ac04` |

## Closing decision

The current default-enabled optimization suite is retained. The observed gameplay improvement, matched native simulation work, recovered historical standalone comparisons and final runtime execution provide a defensible engineering baseline. Future work should start from this baseline and measure the affected workload, not rediscover or reapply old experimental patches. Close with the narrow master-policy and lighting-cache checks, document actual remaining limitations, and preserve the evidence. This report is a companion to the earlier detailed implementation record; it supersedes older statements about the final combined runtime being entirely untested or the current ray-cache default being 64 MiB, but does not rewrite their historical benchmark conditions. No engine source was modified and no new Windows build or gameplay session was performed while preparing this document.
