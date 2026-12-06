# Performance, compatibility and developer resources

[Documentation index](../README.md) · [Project README](../../README.md)

**Evidence:** current uploaded source observations and historical implementation reports. Source inspection is not runtime verification.

## Engineering policy

The previous main README documents default-on guarded SOLID visibility optimizations, exact negative sight result reuse, prioritized reflection probes, bounded rendering work and stage-specific persistent lighting cache. It reports a 65,536-entry exact sight cache and 256 MiB maximum ray mesh budget for that milestone, plus a 1 GiB disk cache budget and 128 MiB decoded entry limit after Global Sun 3.3. These are documented historical milestone values, not newly benchmarked settings. Refer to the archived detailed README for measurements and diagnostic flags. Do not confuse Smart AI's optional behavioral restrictions with exact-equivalence optimizations.

## Compatibility

The documented target is classic Doom/Boom-style WAD content, not a general GZDoom ZScript/DECORATE/UDMF runtime. Voxel packs have limited integration; sprite-specific effects may fall back. Gameplay extensions commonly restrict multiplayer, demos and Arcade. Modded artwork and actor definitions may bypass particular effects. Hardware, map complexity, destruction and lighting settings affect cost. A cache hit does not eliminate all loading work.

## Building and testing

See the repository's [BUILDING.md](../../BUILDING.md) and the [previous main README's building instructions](../README-history-2026-12-02.md#building). The supplied `platform/build_version.h` still defines `2026.11.15.6`. This is a source identifier, not evidence of a new executable release. The parent build tree, launcher implementation and full test suite were not included in this audit. No compile, GPU validation or WAD benchmark was performed for this documentation-only change.

## Source inspection

`platform/build_version.h`, `platform/solid_sight_result_cache.h`, `platform/solid_runtime.cpp`, `platform/scene3d/bake_cache.cpp`, `platform/scene3d/bake_cache_io.h`, `platform/settings_panel.cpp`. Existing reports retain their original fixtures, measurements and limitations; no new performance claim is made.

## Implementation reports and further reading

- [changes/PERFORMANCE-OPTIMIZATION](../changes/PERFORMANCE-OPTIMIZATION.md)
- [changes/PERFORMANCE-FINAL-VALIDATION](../changes/PERFORMANCE-FINAL-VALIDATION.md)
- [changes/SOLID-SIGHT-MESH-CACHE](../changes/SOLID-SIGHT-MESH-CACHE.md)
- [changes/SOLID-WORLD-DEFAULTS](../changes/SOLID-WORLD-DEFAULTS.md)
- [changes/RELOAD-LIGHTING-CACHE](../changes/RELOAD-LIGHTING-CACHE.md)
- [changes/BIG-WAD-COMPATIBILITY](../changes/BIG-WAD-COMPATIBILITY.md)
- [changes/SPRITE-FRUSTUM-FILTERING](../changes/SPRITE-FRUSTUM-FILTERING.md)
- [changes/LARGE-PLATFORM-SHIELD](../changes/LARGE-PLATFORM-SHIELD.md)
- [changes/DOOM2-STARTUP-LIGHT-CACHE-CRASH](../changes/DOOM2-STARTUP-LIGHT-CACHE-CRASH.md)
- [changes/LAUNCHER-TOOLS-AND-SETTINGS](../changes/LAUNCHER-TOOLS-AND-SETTINGS.md)
- [changes/MEDICAL-SUPPLY-RECOVERY](../changes/MEDICAL-SUPPLY-RECOVERY.md)
- [changes/DEATH-SAVE-RECOVERY](../changes/DEATH-SAVE-RECOVERY.md)

[Previous detailed README](../README-history-2026-12-02.md) — historical feature catalog, benchmarks, and limitations.
