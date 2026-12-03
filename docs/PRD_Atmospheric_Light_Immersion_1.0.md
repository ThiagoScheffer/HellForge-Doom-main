# PRD — Atmospheric Light Immersion 1.0: Living Light

**Revision:** 1.0 — implementation handoff; native build and gameplay acceptance pending
**Timestamp:** 2026-12-03 18:56:55 NZDT (UTC+1300)
**Baseline:** supplied platform.zip and linuxdoom-1.10.zip, with the previously delivered Optical Bloom & Glow 2.0 patch applied. The user reported that previous update passed their tests. No subsequent local commits were available for inspection.

## Objective

Make existing light sources interact coherently with humid night air, fog, precipitation and rain-exposed surfaces without changing original artwork, map geometry, gameplay, light colors or the established exposure pipeline. Do not add a hardcoded lamp, global blue tint, extra full-screen pass, ACES tonemapping or screen-space reflections.

## Implemented behavior

### Atmospheric context

`platform/atmospheric_light.h` centralizes bounded response functions. Moisture is the larger of 85% of rain strength and existing haze/fog strength, gated by outdoor exposure. Scattering scales with moisture and its own intensity (0–2). Night increases perceived optical diffusion, not the physical scattering coefficient. Diffusion response is bounded to 1.8, and the height-fog density multiplier to 1.8. Uses the actual atmospheric cycle or manual moon, not a disabled sun setting or dark screen. Current outdoor exposure is a conservative binary camera sky-sector gate; weather intensity and daylight vary continuously, but crossing a shelter boundary can change atmospheric response abruptly. Full spatial fog volumes and portal blending are deferred.

### Local scattering

Extend existing analytic sphere/ray integration in `lighting.glsl`: sample 1/2/3 representative points at Performance/Balanced/High, respect existing light radius, power, direction and occlusion, use bounded HG-inspired directional phase and attenuation on source-to-sample and sample-to-eye paths. Added scattering uses a bounded density coefficient and combined energy limit. The previous dry world-fog path and flashlight cone treatment are retained. Sky now evaluates humid local scattering clipped to the visible sky surface when applicable; the Dystopian emission pass excludes added local scatter. Uses existing GPU blocker storage and local fog-light budget (1/2/4, independently configured). Bake-only fog light records retain direction, extent, current power and relevant blockers rather than reducing every source to an isotropic point. The master toggle restores the prior path; with the master enabled directional metadata can also affect dry bake-only fog lights. Existing explicit unoccluded-light settings remain authoritative and can permit leakage. These are analytic approximations, not a fully shadowed participating-medium simulation.

### Optical diffusion

Preserve Optical Bloom & Glow 2.0's dedicated sampler and independent suppression. Selective Bloom uses a wider mip shoulder (LOD 1.5 + response * 0.48), a larger shoulder blend and bounded gain (1 + 0.30 * response). Optical Glow adjusts both existing mip sample distances and gain (up to 2.8x before its suppression). Legacy Bloom is unchanged. Both Off settings are respected; no automatic Glow enable. No extra render pass or texture allocation. Preserve HUD/overlay masking and palette mode.

### Illuminated precipitation

Reuse existing rain/splash/runoff geometry and color calculation. Rank nearby environmental light candidates once per rain build (4/8/12 by quality); evaluate at most 1/2/2 direct-light candidates per sample using existing spatial falloff, wall-facing emission and CPU blocker queries. Preserve source hue and bound combined brightness. Do not duplicate flashlight cone lighting. Existing rain drops, impacts and eligible runoff/ripples using rainColor gain the local response; distant sky precipitation and special storm curtains are unchanged. No new particles, no selective extraction of rain highlights into bloom. Existing shelter and particle count policies remain. Total blocker cost is not a fixed constant; profile on SOLID maps.

### Wet materials

Use existing moisture and wetness decay to add a separate thin-film specular response, using existing surface normals, lighting and material detail. Material-dependent gloss/shininess and texel-grid noise vary the finish; metal is stronger than masonry and porous materials. Preserve albedo darkening. Exclude sprites, liquids, mirrors, glass, emissive pixels, screens, blood and rock; reduce overlap with existing puddles. Do not introduce puddle ripples on walls. This is direct specular response, not reflected scene imagery or a full physically based roughness model. Existing baked directional information is reused.

## Configuration

F4 > Lighting > Atmospheric Light Immersion. Existing settings persistence via the settings option registry. New defaults: master on, Balanced quality, four effect toggles on, both intensity controls 1.0. Existing Bloom/Glow defaults and saved settings are not overwritten.

| Config key | Default | Range / dependency |
|---|---:|---|
| atmospheric_light | 1 | accelerated renderer |
| atmospheric_light_quality | 1 | 0 Performance, 1 Balanced, 2 High |
| atmospheric_scattering | 1 | atmospheric fog enabled |
| atmospheric_scatter_strength | 1 | 0–2 |
| atmospheric_diffusion | 1 | existing optical modes enabled |
| atmospheric_diffusion_strength | 1 | 0–2 |
| illuminated_rain | 1 | weather enabled |
| wet_surface_lighting | 1 | weather and surface detail enabled |

Fixed colormap effects suppress the new camera-context response. Existing software fallback unchanged. For initial visual evaluation enable accelerated rendering, emissive textures, Selective Bloom (~0.85), Optical Glow (~0.55), Atmospheric fog, weather and surface detail. Use Balanced quality and scattering/diffusion 1.0 initially; compare with master off. Tuning values are candidates, not measured visual matches.

## Source map

| Path | Change |
|---|---|
| platform/atmospheric_light.h | Shared bounded policy, candidate budgets and rain color coupling |
| platform/scene3d.h | Settings and camera uniform extension |
| platform/settings_panel.cpp | Persistent F4 controls and dependencies |
| platform/scene3d/scene.cpp | Weather/cycle/sky exposure context and density gain |
| platform/scene3d/internal.h | Bake-only fog source metadata |
| platform/scene3d/surface_lights.cpp | Preserve source geometry, direction, power and blockers |
| platform/scene3d/weather.cpp | Bounded precipitation light coupling |
| platform/gpu3d/draw.cpp | Bind existing blocker storage in sky draw paths |
| platform/gpu3d/pipelines.cpp | Sky fragment shader storage-buffer count |
| platform/shaders/common.glsl | Shared camera ABI |
| platform/shaders/lighting.glsl | Directional, occluded local scattering |
| platform/shaders/sky.frag | Sky local scatter and depth clipping |
| platform/shaders/present.frag | Adaptive selective bloom and optical glow |
| platform/shaders/world.frag | Eligible rain-film input |
| platform/shaders/world/surface_light.glsl | Material-specific wet film highlights |
| platform/shaders/world/wear.glsl | Clarify wetness/albedo responsibility |
| tests/atmospheric_light_policy_test.cpp | New focused C++ policy checks |
| tests/atmospheric_light_mesa_test.py | Adapted shader compilation and synthetic GPU tests |
| tests/optical_halo_mesa_test.py | Existing regression harness updated for camera ABI |
| tests/validate_atmospheric_light_shaders.py | Optional native GLSL/SPIR-V/MSL translation validation |

Camera uniform layout changes from 400 to 416 bytes, with a trailing vec4 at byte offset 400 (scatter, diffusion, wet enable, quality). Sky fragment pipeline additionally consumes the existing blocker buffer. **Regenerate ALL embedded shaders and rebuild the renderer**, not just modified fragments. Stale shader binaries are incompatible with this change. No cache format change or new bake dependency is intended.

## Validation performed

- Standalone C++ atmospheric policy: 2,691 checks passed, including bounds, disabled settings, moisture and night response, source falloff/direction, rain color and sample budgets.
- Existing C++ optical policy: 9,823 checks passed.
- Public scene header compiled with updated 416-byte uniform size.
- Mesa 25.0.7 llvmpipe OpenGL 4.5: 24 adapted fragment-shader macro variants compiled (16 world/sky/glass and 8 emission/present). The adaptation strips Vulkan descriptor-set qualifiers and include extension, expands includes and renames a pre-existing reserved identifier in-memory. This is not native Vulkan or Metal compilation.
- Synthetic offscreen shader tests: previous optical baseline, halo shoulder, independent controls and variant parity passed; adaptive selective bloom and broad glow increase, Legacy/Off preserved; shared fog implementation responds to humidity, source hue, extinguished light, opaque blocker, sky ray clipping and fog toggle at all three quality levels.
- Wet surface integration compiled in the adapted world shader variants; actual visual wet highlight and CPU rain geometry integration remain to be validated in the native engine.

Commands from repository root (C++17 compiler and Python 3, Mesa EGL/OpenGL for synthetic rendering):

```sh
c++ -std=c++17 -Wall -Wextra -Werror -pedantic tests/atmospheric_light_policy_test.cpp -o /tmp/atmospheric_light_test
/tmp/atmospheric_light_test
c++ -std=c++17 -Wall -Wextra -Werror -pedantic tests/optical_halo_policy_test.cpp -o /tmp/optical_halo_test
/tmp/optical_halo_test
python3 tests/atmospheric_light_mesa_test.py
python3 tests/validate_atmospheric_light_shaders.py
```

The native validation script is provided but was not executed successfully because glslangValidator is unavailable. The supplied archives lack the complete root build system, generated shader headers, SDL3 toolchain and IWAD. Full engine compilation, native Vulkan/Metal validation, runtime config persistence and actual performance remain unverified. No claim of production stability or exact image match is made.

## Runtime acceptance checklist

1. Extract over the committed Optical Bloom & Glow 2.0 baseline. Regenerate all embedded shaders and rebuild native executable. Confirm GPU pipeline creation succeeds with validation enabled where possible.
2. Reproduce reference courtyard at fixed viewpoint and exposure: dry day, dry night, light rain, heavy rain, fog without rain and foggy daylight. Compare master off/on and individual toggles. LED core remains detailed and halo wider in humid air; unrelated dark walls remain dark.
3. Test colored fixtures, sky edges, nearby opaque walls, doors open/closed, lamps extinguished, animated/flickering lights, normal and bake-only mode. Confirm no unacceptable leaks or hard sky boundaries.
4. Walk between outdoors and shelter. Check rain exposure, wetness and optical transition. Current binary camera-sector gate may need refinement if transition is visually abrupt.
5. Verify rain streaks and splashes pick up light locally, retain their original color/shape outside the light, and do not change particle counts. Inspect wet metal, masonry, floors, steps and dry sheltered surfaces; check drying, puddles, liquids and sprites. No mirror-like concrete or wall puddle ripples.
6. Test settings persistence and disabling each subsystem. Verify Bloom/Glow off, palette mode, fixed colormap, software fallback, HUD and viewmodel.
7. Benchmark matched views on SOLID maps at Performance/Balanced/High and existing local fog budgets. Compare GPU and CPU frame times, not just FPS; tune or lower budgets if regressions are unacceptable.

## Deferred and limitations

No full volumetric raymarch or volumetric shadow maps; no spatial atmospheric volumes, continuous shelter transition, new line/area light emitter, splash bloom extraction, new particle system, SSR, ACES or forced cool-white recoloring. The existing light records are reused as directional sources. Physical coefficients and artistic gains require native gameplay tuning. No changes to gameplay or engine-wide lighting bake format are intended. The patch is relative to the supplied snapshot plus the preceding optical patch, not an uninspected newer local commit.

**Suggested commit:** Add weather-coupled atmospheric lighting and wet highlights
