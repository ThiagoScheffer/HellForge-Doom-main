# PRD — Blood Eclipse 2.0: Infernal Corona

**Status:** Implemented against the supplied baseline; focused policy and Mesa shader tests pass. Native engine build and in-game acceptance remain pending.  
**Timestamp:** 03 December 2026, 19:44:55 NZDT (UTC+1300) — Pacific/Auckland.  
**Commit title:** Enhance Blood Eclipse corona and celestial lighting  
**Short commit:** `Add infernal eclipse corona and weather-coupled celestial light`

## Objective
Make the existing fictional Blood Eclipse resemble an incandescent solar occultation with a dark disc, structured corona, atmospheric scattering and directionally consistent world lighting. Preserve the retro artwork, authored skies and normal Sun/Moon behavior. Do not add a second celestial source, change game logic or replace the renderer.

## Authoritative baseline
Original uploaded `platform.zip` and `linuxdoom-1.10.zip`, overlaid in order with the user-approved `HELLFORGE_Optical_Bloom_Glow_2.0_2026-12-03_NZDT.zip` and `HELLFORGE_Atmospheric_Light_Immersion_1.0_2026-12-03_NZDT.zip`. All 481 archive entries (excluding directory/OS metadata) were byte-compared against the inspection baseline after overlays; zero mismatches. This is a delta against that combined baseline, not a complete repository, and no remote Git files are substituted for the working source. Subsequent local commits are not available. The user's previous two patches passed their local tests, as reported by the user.

## Requirements and implementation

### Corona and independent radiance
- Keep canonical disc chord radius 0.131 and directions: Inferno yaw 0°, elevation 29°; Blood Hell yaw −52°, elevation 23°.
- Classic keeps `hellBloodEclipse` and its original profile. Enhanced uses a black occulting disc, a near-white hot rim, orange/crimson inner plasma, curved multi-frequency streamers, localized prominence peaks and extended haze. Horror shifts the outer spectrum toward deeper red and extends the cutoff from 3.6 to 4.0 disc radii. Smooth edge/outer cutoff, derivative-based antialiasing, integer angular harmonics and slow deterministic animation preserve angular continuity. The animation switch sets the plasma time to zero without altering other atmospheric animation.
- Separate emitted radiance from the authored sky mood using a bounded reciprocal (floor .035 per channel). Compress only the visible corona with `1-exp(-radiance)` before the existing UNORM scene output, leaving the optical contribution in floating-point form. No global tonemapping change. This is an artistic, procedural model, not astrophysical simulation.
- Use the existing weather/clock transmission (`liveCelestialTransmission`) for Enhanced/Horror apparent emission. Classic retains its former transmission. The existing cloud, depth-scene, terrain and fog compositors remain in place; additional warm cloud lighting is localized around the source.

### Optical extraction
- Share the normal sky uniform binding via `bindSceneSky`. Replace the former Dystopian-only sky optical draw entry point with `drawSkyOptical`, using the pre-existing sky Bloom pipelines and HDR targets. Extraction modes: 0 normal, 1 old architecture-only, 2 near/eclipse Bloom, 3 broad/eclipse Glow. Restore extraction pipeline, palette, sector buffer, Camera and broad mask bindings after sky draws.
- Extract only the explicit corona radiance (and existing architecture contribution in the near pass). Do not extract sky ambient, the dark disc, cloud color, lightning or additive fog. Use actual cloud/terrain/foreground transmissions and depth-tested sky surfaces; ordinary architecture-only extraction retains its fast path outside the corona. Bloom weight .38, broad weight .23, with reduced broad contribution from the immediate rim. Skip expensive eclipse processing outside its angular footprint. Extinction is retained without doing local fog-light integration in the extraction branch.
- Preserve both existing optical on/off controls and HUD/weapon masking. No extra full-screen render pass or target allocation. Existing global optical metering can still influence combined emissive signals. Post-process blur can lift the dark disc slightly at very low resolution or high optical settings; an exact black post-composite mask was intentionally not added because it could incorrectly mask foreground geometry.

### World lighting and cache policy
| Profile | Directional energy | Ambient | Sky | Shade | Gain | Tint RGB |
|---|---:|---:|---:|---:|---:|---:|
| Classic | .48 | .30 | .48 | .75 | .65 | 1,.32,.22 |
| Enhanced | .72 | .26 | .40 | .85 | .90 | 1,.43,.26 |
| Horror | .78 | .23 | .34 | .90 | .95 | 1,.30,.19 |

The world-intensity control multiplies the base directional-energy field only, clamped .5–1.5; other profile ratios remain unchanged. Existing geometric visibility, aperture penumbra, cloud transmission, bounce, sky access, stained glass, sunbeams and surface specular paths are reused. Runtime consumers explicitly select the new profile; default pure-helper callers retain Classic semantics. Non-eclipse profiles ignore these settings. Settings edits that affect the eclipse radiance invalidate sun preparation, direct-light and bounce keys and actor visibility via existing paths. The geometric sun-cache key remains unchanged (same direction and positive-energy predicate); the existing direct/glass identity hashes `sunLevel` and `sunTint`, and the bounce identity hashes `sunEnergy`, so affected radiance inputs are already versioned. A settings change may trigger a dependent lighting refresh; there is no animation-driven rebake. Diffuse skylight remains derived from the existing sky-access mask and profile.

### Atmospheric scattering and precipitation
- `eclipseForwardScatter` retains the original volcanic lobe and adds bounded broad/narrow directional lobes for Enhanced/Horror. The new scattering slider scales the added lobe; zero retains original volcanic haze. World haze uses existing outdoor/open gating and the sky excludes the dark disc; atmospheric fog settings remain authoritative. No full volumetric ray marching or new light source.
- Couple water streaks, existing splash/impact lighting, runoff and storm curtain streaks to the existing celestial exposure and cloud transmission. Cheap floor-cell visibility for regular water/runoff is intentionally conservative; use cached height-aware visibility for the bounded atmospheric blood-droplet set. Preserve blood-drop hue via a scalar gain. The existing Atmospheric Light Immersion and Illuminated rain switches gate the addition. No particle count, behavior or physics change.
- Wet highlights reuse Atmospheric Light Immersion 1.0's material finish and the original celestial specular calculation. This changes the incident source tint/energy rather than adding reflections or modifying wetness accumulation. No SSR.

## F4 settings / configuration
Existing `hell_blood_eclipse` remains unchanged and defaults OFF. The previous manual/automatic Hell eclipse selection and Sun master rules remain in force. The new profile defaults Enhanced when a valid eclipse is selected; Classic is available as a fallback. The following entries are registered in the existing settings registry used by `readOption`/`writeOptions` and hence `graphics.cfg`.

| Key | Default | Range/values |
|---|---:|---|
| eclipse_presentation | 1 | 0 Classic, 1 Enhanced, 2 Horror |
| eclipse_corona_intensity | 1.0 | .25–2.0, step .05 |
| eclipse_world_intensity | 1.0 | .5–1.5, step .05 |
| eclipse_scatter_intensity | 1.0 | 0–2.0, step .05 |
| eclipse_living_corona | 1 | 0/1 |

## Shared shader ABI and build requirement
`Uniforms` / `CAMERA_BLOCK` grows from 416 to 432 bytes. New aligned `eclipseLight[4]` begins at byte 416 and carries profile, scattering, visible radiance intensity, animation. Sky-specific uniform block remains 672 bytes; optical pass mode reuses `dystopianPass.x`. All Camera consumers MUST be regenerated using the project's normal local native shader generation/build. Do not use old embedded binaries. Descriptor counts remain unchanged. No new external texture resources. The public C++ header compile and layout assertions passed; native SDL_gpu integration has not been compiled in this environment.

## Validation performed
| Check | Result |
|---|---|
| Previous Optical Halo C++ regression | PASS — 9,823 reported checks |
| Previous Atmospheric Light C++ regression | PASS — 2,691 reported checks |
| New Eclipse C++ profile/skylight suite | PASS — 614 cases; also canonical directions, default switch/profile and Camera offsets |
| Public scene header C++ compilation | PASS |
| Existing optical shader variants | PASS — 8 adapted fragment variants |
| World, sky, glass, mist shader variants | PASS — 18 adapted fragment variants |
| World vertex variants | PASS — normal and REFLECT |
| Actual sky fragment program synthetic render | PASS — brighter rim/extended halo, dark disc, Horror, both canonical centers, cloud/terrain attenuation, angular seam, intensity, transmission, mode off, frozen/moving animation |
| Actual near/broad selective extraction | PASS — source mask, zero center, disabled source zero, transmission and relative energy |
| Actual presentation shader with synthetic reduced-resolution mip inputs | PASS — 128×128, Bloom .85, Glow .55, atmospheric diffusion input 1.8; measured center max RGB ≈ .139 in this fixture (threshold .22); not the native Gaussian/SDL pipeline |
| Shared eclipse scattering GLSL probe | PASS — directional ordering, zero extra gain and zero source energy |
| Existing synthetic optical/fog rendering regressions | PASS — independent optical signals, closed-wall local fog, sky depth, quality levels, Legacy and Off |
| Native SPIR-V / Metal shader compiler | NOT RUN — `glslangValidator` absent; native validation script exits with explicit error |
| Full engine build and gameplay | NOT RUN — root build system, generated native shader header, SDL3 SDK and IWAD unavailable |

Mesa tests use the actual shader code with in-memory adaptation of Vulkan descriptor-set syntax, includes, a pre-existing Mesa-reserved identifier, and Vulkan vertex index naming. Mesa compilation of METAL macro branches is not native MSL compilation. Synthetic texture fixtures are not WAD-level renders. The C++ tests validate pure policy and ABI, not the modified full scene/GPU translation units or the runtime particle path.

### Local commands (from repository root)
```sh
g++ -std=c++17 -O2 -Ilinuxdoom-1.10 tests/eclipse_lighting_policy_test.cpp -o eclipse_lighting_policy_test
./eclipse_lighting_policy_test
g++ -std=c++17 -O2 -Ilinuxdoom-1.10 tests/optical_halo_policy_test.cpp -o optical_halo_policy_test
./optical_halo_policy_test
g++ -std=c++17 -O2 -Ilinuxdoom-1.10 tests/atmospheric_light_policy_test.cpp -o atmospheric_light_policy_test
./atmospheric_light_policy_test
# Optional Linux Mesa/EGL tests (requires Mesa OpenGL 4.5):
python3 tests/eclipse_lighting_mesa_test.py
python3 tests/atmospheric_light_mesa_test.py
# Requires glslangValidator; optional spirv-val / spirv-cross:
python3 tests/validate_atmospheric_light_shaders.py
```
Then regenerate all embedded shaders and build using the local VS Code workflow. On native targets, check reflection, sky-surface and optical resource bindings before gameplay.

## Runtime acceptance and open risks
1. Compare the same Hell view using Classic/Enhanced/Horror and verify no appearance change to ordinary Sun/Moon or unsupported sky fallback; verify the existing master and automatic-cycle rules.
2. Test both Inferno and Blood Hell stock sky directions, normal and transferred sky surfaces, occluding walls, clouds, dense fog, water/glass reflections, and visible scenery. Near/broad extraction must not produce an unrelated luminous sky or foreground leakage. Original manual Dystopian combinations merit regression testing.
3. Check Bloom only, Glow only, both, and both OFF; compare low and native resolution. The central disc must retain strong contrast. Very broad glow may fill the disc under extreme settings; no exact screen-space blackout mask is applied.
4. Test live light profile settings, reload graphics.cfg, existing cache hit/miss behavior, moving sectors, stained glass and bounce. Geometric visibility should reuse its cache when only intensity changes.
5. Check rain, blood rain, runoff and wet highlights in open areas vs shelter. Regular water uses an approximate floor exposure mask and may under-light elevated streaks in partial shadows; blood atmosphere uses height-aware cached visibility. World and particle visual acceptance needs an IWAD and native engine.
6. Profile large SOLID maps, sky-heavy views and both optical passes. The analytic corona adds fragment work and full sky binding/draws inside existing optical passes; native FPS/memory cost has not been measured. No guarantee of native production stability or exact reference match is made.

## Package manifest
- `platform/atmospheric_skylight.h` (modified)
- `platform/celestial_lighting.h` (modified)
- `platform/gpu3d/draw.cpp` (modified)
- `platform/gpu3d/frame.cpp` (modified)
- `platform/gpu3d/internal.h` (modified)
- `platform/scene3d/atmosphere.cpp` (modified)
- `platform/scene3d/bake_sun.cpp` (modified)
- `platform/scene3d/geometry.cpp` (modified)
- `platform/scene3d/map.cpp` (modified)
- `platform/scene3d/scene.cpp` (modified)
- `platform/scene3d/weather.cpp` (modified)
- `platform/scene3d.h` (modified)
- `platform/settings_panel.cpp` (modified)
- `platform/shaders/common.glsl` (modified)
- `platform/shaders/sky.frag` (modified)
- `platform/shaders/sky_eclipse.glsl` (modified)
- `platform/shaders/sky_horizon.glsl` (modified)
- `platform/shaders/world.frag` (modified)
- `tests/atmospheric_light_mesa_test.py` (modified)
- `tests/eclipse_lighting_mesa_test.py` (new)
- `tests/eclipse_lighting_policy_test.cpp` (new)
- `tests/optical_halo_mesa_test.py` (modified)
- `tests/validate_atmospheric_light_shaders.py` (modified)
- `docs/PRD_Blood_Eclipse_2.0.md` (new)

Only modified/new files relative to the combined baseline are included. No game assets, binaries, complete source tree, caches or generated shaders. All ZIP entries use Auckland local time for the modification timestamp.
