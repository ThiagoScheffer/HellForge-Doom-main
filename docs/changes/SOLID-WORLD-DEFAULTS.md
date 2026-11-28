# Solid-world optimization defaults

## Activation policy

In solid-map mode, these existing bounded optimizations now default on:

- Spatial support rejection, subject to the existing support fast-path gate,
  conservative index checks and verification fallback.
- Indexed cut reconstruction, XY replay reuse, slice reuse, cell masks and
  replay-shape reuse. Replay-shape reuse remains effective only when indexed
  cut reconstruction is active and retains its fixed-size cache and fallback.
- Fast skin partitioning, tile-local vertex reuse and parallel dirty-tile
  processing. Parallel dispatch still requires at least four dirty tiles and
  4,096 triangles, uses at most four lanes and keeps serial geometry verification
  available as an explicit diagnostic.
- The ray-mesh cache budget is 128 MiB by default. Its 16,384-tile cap,
  allocation behavior, eviction policy, and 256 MiB upper budget are unchanged.

The positive activation switches remain accepted for scripts and benchmarks.
Negative sight-result caching remains opt-in with `-solidsightresultcache`;
the performance record identifies real-map result-equivalence and mutation
coverage as unfinished. `-nosolidsightresultcache` disables it, and the master
switch takes precedence over the positive flag.
The individual rollback switches are:

```text
-nosolidsightresultcache
-nosolidsupportspatial
-nosolidcutreconstruction
-nosolidpartitionfast
-nosolidvertexreuse
-nosolidreplayxy
-nosolidslicereuse
-nosolidcellmask
-nosolidtilethreads
-nosolidreplayshape
```

The positive `-solidsightresultcache` flag remains an opt-in pending the
documented real-map result-equivalence and mutation-coverage review.

`-solidraycache64`, `-solidraycache128`, and `-solidraycache256` request the
respective bounded budgets. If several are supplied, the smallest explicit
capacity wins. `-nosmartoptimizations` takes precedence over positive switches,
disables the listed newly consolidated paths, and restores 64 MiB. Individual
negative switches also take precedence over positive switches.

## Eligibility and safeguards

Solid-map operation remains unavailable in multiplayer and demo modes and is
not forced on by these settings. If manually enabled, the sight-result cache
also needs the existing ray-mesh path; support spatial rejection needs the existing support fast path.
Replay-shape reuse requires indexed cut reconstruction and compatible indexed
tile dimensions. Tile threading retains its workload thresholds and fixed lane
limit. Verification mismatches, incomplete indexes, unsupported shapes,
allocation failures, and normal cache eviction retain their existing fallback
behavior. Destruction, moving-sector and save/load invalidation code is
unchanged. Profiling and verification switches remain opt-in.

The master rollback does not disable the pre-existing Smart Visibility M2/M3
policy or the default-on volume eviction index. Their existing individual
rollback flags remain `-nosmartregions`, `-nosmartactors`, and
`-nosolidvolumeindex`. The existing Smart Visibility M2/M3 default-on policy, compact actor preparation,
wound shortcut, regional liquid actor visibility, regional pickup/decoration
visibility, indexed volume-cache eviction, persistent lighting caches, support
fast paths, conservative sprite culling, and monster management policies were
left unchanged. Smart Visibility M1 hierarchical selection remains optional.

Startup prints one `[SOLID OPTIMIZATIONS]` configuration line per process with
the resolved ray budget and feature states. Replay-shape requested/effective and
support spatial requested/effective states are both shown where their parent
gates can change the effective value. Configured state does not guarantee an
optimization executes on a particular map or workload.

## Validation status

This source update was not compiled or runtime-tested, at the user's request.
No regression results or performance measurements are claimed here. Existing
focused contracts and historical reports remain evidence for their original
source revisions only; the new default policy still needs the project's normal
build, regression, ordinary-map, solid-map, save/load, multiplayer and demo
compatibility validation before release. Sight-result reuse remains optional
until its documented real-map equivalence and mutation coverage is complete.
