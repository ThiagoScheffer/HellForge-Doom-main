# HELLFORGE — Immersive Visor 2.0
## Living Glass & Liquid Contamination

Package timestamp: 2026-12-04 00:03:44 NZDT (Pacific/Auckland).

Status: source implementation and focused validation completed; native application build, visual acceptance and profiling pending.

### Scope and baseline

Authoritative baseline: the two latest user-uploaded source archives, with no earlier production patches overlaid. SHA-256:

- `linuxdoom-1.10.zip`: `20b0b61ccbe06de5a82dfac915db49c239b513457fba9ed63852025d12ce32a0`
- `platform.zip`: `c0c140b99e1a8e02b899f145cfac0fddff867cc1068ff27f9b04b380252f82ce`

The accepted design is cosmetic: authored BCONT stains, individual visor contamination layers, wet glass refraction, runoff, and environmental blood artwork. No change to damage, ammunition, weapon behavior, gameplay RNG, actor hitboxes, equipment inventory, native player/actor save layouts or scanner behavior. No new full-screen pass or runtime image decoder. Original BCONT assets are included byte-for-byte; preprocessing adapts them to each destination, instead of overwriting the originals.

### 1. BCONT asset bank

`tools/generate_blood_contamination.py` (Pillow required only for regeneration) produces `platform/scene3d/blood_contamination.generated.h` and `platform/shaders/bcont_atlas.glsl` from the originals in `assets/blood_contamination/`.

| Asset | Native dimensions | Authored world coverage (32×32) |
| --- | --- | --- |
| BCONT1.webp | 128×128 | 170 texels |
| BCONT2.webp | 128×128 | 195 texels |
| BCONT3.webp | 256×128 | 58 texels |
| BCONT4.png | 64×64 | 89 texels |

Mask preparation removes grayscale values <=10, remaps the remainder with a .74 power curve and forces a transparent one-texel edge. The visor retains native aspect ratio and continuous opacity; the GPU R8 atlas is 260×528, 137,280 bytes (about 134 KiB), with four padded slots. No upscaling of source art. The world conversion fits each shape into a 30×30 interior of a 32×32 cell, preserves aspect ratio, uses area resampling and deterministic ordered coverage dithering, then maps occupied texels to the existing WAD blood palette. Fixed physical size preserves established decal footprints, including wide BCONT3. World anchors are precomputed at generation time from occupied pixels. Original images do not require separate installation at runtime because the prepared data is embedded.

The generator is reproducible with the tested installed Pillow version; regenerated outputs were byte-identical in this environment. Cross-version Pillow byte equivalence was not tested.

### 2. Confirmed contamination and runoff

`p_map.c` records cosmetic trace contact X/Y and distance in a transient `wp_damage_event_t` payload, using verified anatomical contact where available. `p_inter.c` dispatches `R_VisorImpact` only on the existing eligible confirmed fatal Shotgun/Super Shotgun path. It retains the existing biological/kill-count/ownership restrictions. The callback now supplies the contact data; invalid/missing metadata falls back to target-center distance and location. Valid contacts are limited to 128 map units. This uses trace distance where known, which can differ from the previous target-center check. No gameplay resolver reads the added presentation fields.

`doom_visor::Film` owns four fixed-capacity stain records (position, variant, flip, tint, size, age, amount). Recent discharge identities suppress duplicates via an eight-entry ring; zero identity uses the current tic fallback. A new contact replaces the least visible stain only when the capacity is occupied. Initial strength is .72–1 before the user slider. New default slider .85 produces .612–.85 nominal peak opacity on fully covered texels before center protection. Existing saved .60 settings are retained; set .85 manually for the recommended look. Color follows existing red/blue/green biological tint classification. Screen position derives from gameplay yaw/contact side, not cosmetic recoil. Near-central contacts pick a deterministic side.

Each layer stays anchored in glass coordinates. The generator selects two dense source points; shader runoff grows from these points after .3 s, with the shared wall-drip ease-out curve over 3 s and four-tic quantization, including a leading bead. Total accumulated alpha is capped at .94, and the center has a smooth clear zone. Natural opacity decays at 1/lifetime per second, so weaker/distant stains can disappear before the configured maximum; clean-water exposure adds .18/s loss at full rain. Crimson atmospheric precipitation is not treated as clean-water washout unless real water rain is also present. Classic procedural artwork stays selectable and is the fallback when the atlas cannot be created or its upload cannot be recorded. Classic retains its old single-pattern blood policy; the new runoff and lifetime controls apply to BCONT artwork.

### 3. Dynamic liquid glass

`liquid_glass.glsl` extracts the existing window hash, stationary bead and runner simulation unchanged except function names and explicit time input. The window shader still uses its original pixel-grid output. The new visor variant builds a small local lens field from one to three procedural bead grids plus one runoff lane evaluation; it includes bright and dark rims, two-dimensional refraction, a moving head and residual trail. All geometry remains screen-relative, using a virtual 540-row sampling grid to keep a retro appearance. The current scene sample and optical halos are displaced together, clamped to the world viewport. The existing central refraction protection, HUD/crosshair final compositing, curvature and chromatic-aberration paths are preserved. Droplet rim light is modulated by sampled scene radiance rather than an additional world light. Wetness and crimson mix come from the existing outdoor exposure and atmosphere functions.

Wetness follows a bounded first-order supply/evaporation model. For exposure R, supply is .9R and loss is (4.605171/drySeconds)*(1-R). This eliminates the prior light-rain threshold. With no supply, a fully wet film falls to ~1% in the configured drying time, then clears. Separate clean/crimson moisture state controls appearance and cleaning. Stationary bead time freezes at the last precipitation supply; new runner cycles born after that time are rejected, while existing runners continue draining. A completely dry film resets the liquid clocks. The classic rain-streak path is retained when the new dynamic-glass control is off. Rain-off clears both moisture states. No new droplet world particles or runtime textures are spawned.

Limitations: this is a procedural lens approximation, not a fluid simulation. No wind-driven visor flow or droplet merging is introduced. Refraction is deliberately subdued in the center; droplets there can still have a restrained highlight. Drying is finite at the configured threshold. Real game appearance depends on camera/output size, existing post-effects and scene radiance.

### 4. Environmental blood

`blood.cpp` reuses the same four existing splat IDs and palette/texture upload pipeline. BCONT applies to those variants wherever they are consumed (floor/wall/ceiling splats and associated impact-mask use). Pool, speck, drip, smear, footprint and acid artwork keep their old algorithms. The `blood_bcont` toggle invalidates the 12 organic splat images when the setting changes; existing decal geometry/IDs remain unchanged. Wall drips use the original growth and clipping logic, but for BCONT choose an actual covered anchor texel near the original drip column, taking decal flip and visible bounds into account. If that origin is clipped or crosses wall bounds, the new drip is skipped. No additional drip events, new decal capacity, or new collision queries are introduced. Existing thick-deposit and SOLID support logic is retained. Spectral blood tagging, material lighting, washout and drying continue through the existing world shader.

### 5. Settings

All new controls are registered in the existing `graphics.cfg` settings registry. The master visor and equipment defaults are not changed. Existing user values are not migrated or forcibly overwritten.

| Key | Default | Scope |
| --- | --- | --- |
| visor_artwork | 1 (BCONT) | Classic/BCONT |
| visor_blood_runoff | 1 | BCONT trails |
| visor_blood_lifetime | 12 | 3–25 s, maximum BCONT lifetime |
| visor_liquid_glass | 1 | Dynamic beads or classic streaks |
| visor_liquid_quality | 1 | 0 Performance, 1 Balanced, 2 High |
| visor_refraction | .65 | 0–1, lens displacement |
| blood_bcont | 1 | Independent environmental artwork |
| visor_blood_strength | .85 | Existing slider; default only changed |

F4 → Visor → Immersive Visor; independent `BCONT environmental blood splats` option adjacent to the existing blood splats/pools control in Combat. The existing visor rain strength (.6) and drying (4 s) are retained. Quality profiles render the two most visible or all four stain layers, and one/two/three stationary bead grids respectively. Four stains are always retained in the CPU state. This keeps quality changes non-destructive.

### 6. Renderer / build contract

- `Camera` remains 448 bytes. `PresentUniforms` is now 304 bytes, previously 144. `visorLiquid` starts at offset 144, `visorWetState` at 160, positions at 176, data at 240. Each is std140 vec4-aligned. Existing members/offsets are unchanged.
- Present sampler order: image 0, bloom 1, HUD 2, palette LUT 3, depth 4, visor atlas 5; optional Optical Glow at 6. Native pipeline counts are 6/7 for standard/Glow. Atlas allocation/recorded upload failure binds the existing dummy texture and selects Classic.
- Regenerate **all embedded shaders**, and perform a clean native rebuild, including all C/C++ units affected by the transient contact structure/callback signature. No new compiled translation units or root build registration needed. New shader includes must be reachable by the existing shader-generation workflow.
- No new full-screen passes or render targets. Extra resource is a fixed R8 texture and 160 bytes of added presentation uniform data. No runtime decoder. Disabled visor avoids new liquid sampling. At most four bounded stamp evaluations and the quality-dependent cell-local droplet evaluations. Actual native GPU/CPU timings are unmeasured.

### 7. Validation performed

Commands from repository root:

```sh
python tests/validate_visor_liquid.py
# Optional Linux with Mesa EGL/OpenGL 4.5:
python tests/validate_visor_liquid.py --mesa
# Optional asset regeneration (Pillow):
python tools/generate_blood_contamination.py
```

- 141,551 C++ assertions passed with undefined-behavior sanitizer. Most are per-texel atlas/anchor checks, not separate end-to-end tests. Includes capacity, independent ages, deduplication, rain washout vs crimson, light rain, drying for 1–10 s, finite values, shared runoff and all source/world atlas bounds.
- Isolated fixture compiles and executes the actual blood image builder and cache-switch code using a mock palette/upload; verified all 12 organic variant/tint pairs, correct cutout mask and dimensions, reversible Classic toggle and preservation of pool/acid/footprint/drip images.
- Native C syntax checks passed for `p_map.c`, `p_inter.c`, `r_main.c`; dependent `p_weakpoints.cpp` passed standalone syntax with forced `cstdio` include (baseline uses `std::snprintf`/`fprintf` without its own `<cstdio>` include in this toolchain). Header/layout fixture and host/shader sampler contract passed.
- Actual adapted GLSL offscreen tests passed for four authored masks, independent layers, colors, flip, stable central aim, anchored runoff, Classic fallback, all three wet qualities, refraction, crimson and shelter gating. Both standard/Glow presentation variants compiled with/without METAL define. Original window pixel rain output exactly matched the extracted common function in 35 time/wetness combinations, including both flipped and unflipped panes. Glass/world/sky/mist shader variants compiled in Mesa. Previous optical, atmospheric scattering and eclipse regression harnesses passed with new presentation UBO and texture binding offsets.
- Original source images byte-identical to uploads and generated outputs byte-identical after regeneration. Archive integrity verified at packaging.

Mesa tests use adapted GLSL in OpenGL, not SDL_gpu, Vulkan/SPIR-V, or Metal. Native C++ renderer integration, actual WAD scene appearance, actual HUD/crosshair visual alignment, native shader translation, full application save/load and SOLID performance are not certified here. Root build files, root test directory, native SDL3 SDK, generated shader binaries and IWAD are not present in the supplied archives. The modified previous optical/atmospheric/eclipse/visor test harnesses were recovered from the approved Visor 1.0 ZIP because the current root test directory was not supplied; preserve any local test modifications when merging.

### 8. Native acceptance checklist

1. Enable visor; use BCONT, 85% contamination, 12 s, runoff on. Observe eligible close Shotgun and SSG kills in the actual game. Check missed/nonfatal/bloodless and far-away hits do not contaminate. Test red/blue/green monster blood and rapid subsequent eligible kills.
2. Confirm a central crosshair and counters remain sharp during curvature, kickback, MK-II mode, and stains. Check fallback Classic and master off.
3. In light and heavy rain, test beads, moving heads and runoff near bright LEDs, dark rooms, and Blood Hell. Enter shelter: no new droplets, existing ones fade in the selected time. Compare clean water washout with crimson weather. Check photo/menu/automap transitions.
4. Compare BCONT vs Classic wall/floor decals, narrow walls/portals, clipped and SOLID-edited surfaces, attached drips, palette colors, wet-blood shine, drying/washout, and spectral blood detection. Verify acid, pools and footprints are unaffected.
5. Test all three quality profiles, low-resolution and ultrawide viewports, resizing and device reset. Profile large SOLID maps. Record native Vulkan/Metal build and playtest evidence before declaring production stability.

Suggested Git commit: `Add authored BCONT stains and dynamic visor liquid glass`

### Package manifest

- `assets/blood_contamination/BCONT1.webp`
- `assets/blood_contamination/BCONT2.webp`
- `assets/blood_contamination/BCONT3.webp`
- `assets/blood_contamination/BCONT4.png`
- `docs/PRD_Immersive_Visor_2.0.md`
- `linuxdoom-1.10/p_inter.c`
- `linuxdoom-1.10/p_map.c`
- `linuxdoom-1.10/p_weakpoints.h`
- `linuxdoom-1.10/r_main.c`
- `linuxdoom-1.10/r_state.h`
- `platform/gpu3d/device.cpp`
- `platform/gpu3d/frame.cpp`
- `platform/gpu3d/internal.h`
- `platform/gpu3d/pipelines.cpp`
- `platform/liquid_runoff.h`
- `platform/scene3d/blood.cpp`
- `platform/scene3d/blood_contamination.generated.h`
- `platform/scene3d/internal.h`
- `platform/scene3d/scene.cpp`
- `platform/scene3d.h`
- `platform/settings_panel.cpp`
- `platform/shaders/bcont_atlas.glsl`
- `platform/shaders/glass.frag`
- `platform/shaders/liquid_glass.glsl`
- `platform/shaders/present.frag`
- `platform/shaders/visor.glsl`
- `platform/visor_effects.h`
- `tests/atmospheric_light_mesa_test.py`
- `tests/eclipse_lighting_mesa_test.py`
- `tests/optical_halo_mesa_test.py`
- `tests/validate_visor_liquid.py`
- `tests/visor_mesa_test.py`
- `tests/visor_policy_test.cpp`
- `tools/generate_blood_contamination.py`
