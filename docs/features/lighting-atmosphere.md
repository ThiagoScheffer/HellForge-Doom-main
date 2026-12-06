# Lighting, optics and atmosphere

[Documentation index](../README.md) · [Project README](../../README.md)

**Evidence:** current uploaded source observations and historical implementation reports. Source inspection is not runtime verification.

## Lighting and material response

HELLFORGE retains the Global Sun foundation, source-driven illumination modes, emissive materials, baked lighting, skylight and window lighting. Its documented celestial system shares direction and visibility across world surfaces, actors and sky presentation. The source-driven modes require the applicable accelerated-renderer features; authored lighting and replacement artwork can produce different results.

The current F4 registry distinguishes **Bloom**, **Optical Glow** and **Lens Flare**. Glow adds soft emissive halos independently of Bloom and environmental illumination. Lens Flare provides solar and selected architectural/item optical effects, with Natural, Cinematic and Anamorphic styles. It excludes weapon and monster-eye sources from the emissive flare setting. Atmospheric Light Immersion couples existing lighting with humid air, rain, optical diffusion and wet surface highlights; its quality setting bounds selected workloads. These are presentation effects, not new gameplay light sources.

Blood Eclipse 2.0's report describes a procedural occultation corona, Classic/Enhanced/Horror profiles and weather-linked radiance. It reuses the existing celestial lighting and optical extraction paths. This is fictional atmospheric art, not an astronomical simulation. See the report for cache invalidation and validation boundaries.

## Living atmosphere

The previous README documents the optional day/night and local-time clock, evolving clouds, dynamic weather, procedural stars, a galactic band, Mars, Moonlight, episode-specific skies, lightning, wind, fog and Dystopian Ambient architecture. The current source contains atmospheric cycle, celestial, sky and weather components. Rain runoff, roof drainage, wet surfaces, footprints and animated liquid surfaces complement the weather system. Not all combinations or replacement skies are supported.

## Source inspection

Current registry: `platform/settings_panel.cpp` (Glow and Atmospheric Light Immersion controls). Relevant components: `platform/optical_glow.h`, `platform/lens_flare.h`, `platform/atmospheric_light.h`, `platform/celestial_lighting.h`, `platform/atmospheric_cycle.h`, `platform/scene3d/sky_atmosphere.cpp`, `platform/scene3d/surface_glow.inc`, `platform/shaders/sky.frag`. Registry and component presence are confirmed; full shader/runtime integration and performance are not certified by this review.

## Implementation reports and further reading

- [Optical Glow](../PRD_Optical_Glow.md)
- [Optical Bloom Glow 2.0](../PRD_Optical_Bloom_Glow_2.0.md)
- [Atmospheric Light Immersion 1.0](../PRD_Atmospheric_Light_Immersion_1.0.md)
- [Blood Eclipse 2.0](../PRD_Blood_Eclipse_2.0.md)
- [changes/Dystopian-Ambient-2.0](../changes/Dystopian-Ambient-2.0.md)
- [changes/Storm-Environmental-Immersion-3.0](../changes/Storm-Environmental-Immersion-3.0.md)
- [changes/DYNAMIC-RAIN-2](../changes/DYNAMIC-RAIN-2.md)
- [changes/ENVIRONMENTAL-FOOTPRINTS-1.0](../changes/ENVIRONMENTAL-FOOTPRINTS-1.0.md)
- [changes/RELOAD-LIGHTING-CACHE](../changes/RELOAD-LIGHTING-CACHE.md)

[Previous detailed README](../README-history-2026-12-02.md) — historical feature catalog, benchmarks, and limitations.
