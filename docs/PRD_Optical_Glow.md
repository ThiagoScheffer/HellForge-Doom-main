# HELLFORGE Optical Glow 1.0

Implementation timestamp: 2026-12-03 11:20 NZDT (Pacific/Auckland, UTC+13).

Optical Glow adds a broad halo around visible luminous artwork. It is an independent presentation effect. It shares the renderer’s material classifications and filtering infrastructure with Optical Bloom. Neither the light collection and bake passes nor the scene exposure history consume Glow.

## Controls

F4 → Lighting → Optical effects contains Bloom mode, Bloom intensity, Optical Glow, Glow intensity, and Eye adaptation. The canonical settings registry persists `optical_glow 0` and `optical_glow_intensity 0.35`. The slider ranges from 0 to 1.5 in 0.05 steps. Accelerated rendering and Emissive textures enable the switch. Zero intensity skips the passes. Profiles without these keys keep Glow off and Selective Bloom at 0.65. F4 resets each setting to its registered default. The launcher catalogue exposes the same keys.

The effective policy lives on the frame view. The original camera field continues to carry only Bloom mode. Both effects follow the world visibility, fixed-colormap and F4 panel exclusions. Glow also follows menu and automap visibility. `I_RENDER3D_SKIP_BLOOM` skips both effects for profiling.

## Source mask and visibility

- Walls, floors and ceilings use the material system’s existing emission masks, crossfades, indicator animation, optical weights and coverage reduction. This includes explicit custom WAD material masks, animated lava and authored glowing shore strips. Packed lamp state suppresses glow from damaged or unpowered surfaces. Stained glass and glass material classes remain excluded.
- Verified skull and reactive-eye texels are removed before Glow filtering. The original wall mask still feeds Bloom and world lighting. Ordinary monster sprites, floating skulls and evil-eye decorations have no Glow source. Eligible voxel artwork is masked independently of the eye option using its decoded eye-face marker. Both CPU and instanced voxels use the same mask and sprite mode.
- Eligible sprites use a cached, palette-derived R8 mask after actor and frame classification. This covers the existing pickup whitelist, recognized fixtures and torch flames, COLU/TLMP/TLP2, visible burning barrels and their explosion frames, known luminous flight and impact sprites, and visible tree embers. Palette masks preserve white-hot cores and saturated emission, with an exhaust-only colour rule for the rocket flight frame. Generated palette variants are sampled from their own decoded pixels. Destroyed, charred and nonluminous sprite variants do not inherit a source bit.
- Stock first-person muzzle flashes use the flash psprite and its visible artwork. Fluid Weapons uses its authored bright additive flash, BFG charge and plasma arc layers, with the layer’s actual opacity. Authored weapon emission masks remain supported. HUD geometry and the generated fluid soft-glow quad do not feed Glow. Point lights, muzzle light positions, flashlight beams, door spill, fog scattering, rubble heat and the Dystopian sky Bloom pass do not feed Glow.
- The extraction pass replays the existing scene batches at half resolution. Nonemissive geometry still writes depth. Glow uses the true depth of soft sprites, with the floor and ceiling fade, to keep a hidden sprite from shining through an opaque wall. A disoccluded edge can still spread in screen space. Translucent world overlays are not separate Glow sources.

## GPU and compositing

Glow and Bloom each extract independent RGB. Glow reuses the half-resolution RGBA16F extraction and blur scratch targets plus the optical depth attachment. Glow alone also reuses the existing filtered mip target. With both effects active, a second filtered mip target is allocated once for the current target lifetime. Resize, render-scale and MSAA changes follow the existing target recreation path. If the optional Glow pipeline, mip sampler or output allocation is unavailable, the effective Glow intensity is zero and the Bloom-only pipeline remains available. The sprite and wall mask cache has a 16 MiB GPU payload budget per map.

Glow uses two existing separable Gaussian passes followed by the full mip chain. Presentation blends LOD 2 and 3 at 65% and 35%, clamped to the texture’s last level. When both effects run, their average emission contributes to the existing brightness limiter. Glow reuses the existing HUD coverage and masks overlay rectangles. The Bloom-only presentation variant keeps its original sampler, coefficients and limiter. No Glow pass runs when disabled. The trace pass mask records Bloom as bit 32 and Glow as bit 128.

## Verification

The Windows Release executable built locally. The existing shader toolchain compiled Vulkan SPIR-V and translated the Metal variants. Focused C++ policy and F4 settings checks passed, including independent activation, zero intensity, nonfinite input, mask eligibility, settings round-trip and F4 reset.

The regenerated Bloom extraction, blur and Bloom-only presentation shader payloads are byte-for-byte identical to the committed payloads for Vulkan and Metal. The full F4 navigation test still stops at its unrelated Windows-page assertion. The committed layout puts `window_strength` under Natural light, and that test expects Windows.

### Vulkan captures

Local Ultimate DOOM and DOOM II stock maps loaded successfully with Glow. On the matched E1M1 Bloom-only capture, 79 of 256,000 pixels differed from the pre-change executable, each by at most one 8-bit channel value. The MAP01 capture had larger differences in the animated start room across processes, so it was inconclusive as a strict image comparison. The Bloom shader payload comparison above is deterministic.

- A fixed COLU fixture with Glow alone changed 1,021 pixels in a 37×35 area around its luminous cap, with a largest channel change of 14 out of 255. Placing the same fixture behind an opaque wall made the captures pixel-identical.
- In an isolated monster scene, Glow changed no channel by more than one 8-bit level, while Selective Bloom visibly affected the painted eyes. An isolated pressed-skull wall was pixel-identical with Glow toggled and retained its original Bloom halo.
- A GSTGARG wall with Living surfaces enabled was pixel-identical with Glow toggled. Disabling Reactive Demon Eyes in the same scene changed the visible sockets by as much as 104 out of 255.
- A DOOM II fixture with an explicit custom wall mask, a lamp, torch, soul sphere and burning barrel rendered in all four activation combinations. The 640×400 comparison kept the status-bar region pixel-identical. Independent runs can select different environmental flicker phases, so differences across the entire room cannot be attributed to optics.
- Scripted firing captures isolated Glow around plasma, pistol and rocket muzzle artwork and projectile impacts. Idle control frames were pixel-identical. In the downsampled captures, the largest local channel deltas were 17 for plasma and the pistol muzzle, and 12 for the rocket sequence.
- A local synthetic KVX lamp produced a halo around its white cap. CPU-meshed and GPU-instanced Glow captures were pixel-identical.
- With Emissive textures disabled, enabling both optics produced a pixel-identical image in the fixed lamp scene.
- Hidden Vulkan captures succeeded at 1920×1080 with 1× and 8× MSAA, 2560×1440 with 2×, and 3840×2160 with 1×. These runs exercised fresh target allocations. The 4K run used SDL's GPU debug option.

### Timing and target cost

Measured on Windows Vulkan with an Intel Arc 130T, at 640×400 with MSAA off. Each run used the same static camera in the local DOOM II fixture containing lamps, a torch, a soul sphere, a burning barrel and an explicit custom wall mask. The table uses tics 60–115 and includes the gap between frames. Preparation and draw encoding are CPU times. The SDL GPU backend exposes no pass timestamps, so these runs do not isolate GPU execution. One run per mode, with normal driver and simulation variance.

| Bloom / Glow | Frames | Mean interval (ms) | Median (ms) | P95 (ms) | Median CPU preparation (ms) | Median CPU draw encoding (ms) |
|---|---:|---:|---:|---:|---:|---:|
| Off / Off | 692 | 2.164 | 1.786 | 5.715 | 0.673 | 0.476 |
| Selective / Off | 751 | 1.977 | 1.816 | 3.061 | 0.656 | 0.599 |
| Off / On | 746 | 1.994 | 1.869 | 2.920 | 0.674 | 0.616 |
| Selective / On | 763 | 1.964 | 1.825 | 2.749 | 0.661 | 0.653 |

The existing four optical targets are extraction, depth, blur scratch and filtered output. Both effects together add one filtered texture. Each active effect submits one extraction and two blur passes in this scene, followed by mip generation. The existing presentation uses one pass in all modes. The extra filtered texture has 0.65 MiB of texels at 640×400, 5.27 MiB at 1080p, 9.37 MiB at 1440p and 21.09 MiB at 4K. These are RGBA16F mip payloads excluding driver allocation overhead. On-demand R8 artwork masks are additional and map-local.

### Remaining validation and hypotheses

Metal runtime, live fullscreen and resize transitions, a live device restart, and forced optional-resource failure remain unverified. The local Vulkan installation lacked the Khronos validation layer. The local KVX fixture covers the compatible data path, with artist-authored packs and UAC Ultra outside the available inputs. The scripted runs verified stock pistol, plasma and rocket artwork. BFG weapon and projectile eligibility and Fluid Weapons flash integration were verified in source, with a successful firing capture for those paths still pending.

Fixed mip levels make Glow's width approximately constant in render-target pixels. It could look narrower relative to the full view at higher resolutions. Palette-derived masks may also require different thresholds for individual replacement sprites. The current art calibration and CPU timing results cover the fixtures above.

## Files

- Settings and policy under `duct-tape-doom-main/platform/`: `optical_glow.h`, `scene3d.h`, `settings_panel.cpp`, `settings_layout.h`, `i_render3d.h`, `performance_trace.h`, `performance_trace.cpp`.
- Scene source and artwork under `platform/scene3d/`: `scene.cpp`, `internal.h`, `images.cpp`, `geometry.cpp`, `lights.cpp`, `voxels.cpp`, `weapon.cpp`.
- GPU implementation under `platform/gpu3d/`: `internal.h`, `pipelines.cpp`, `draw.cpp`, `frame.cpp`.
- Shader source and build: `platform/shaders/emission.frag`, `present.frag`, `world.frag`, `vertex_modes.h`, `platform/gpu_shaders.h`, `scripts/compile_gpu_shaders.cmake`.
- Tests and catalogue: `duct-tape-doom-main/CMakeLists.txt`, `tests/optical_glow_test.cpp`, `tests/settings_navigation.cpp`, `launcher/settings-schema.xml`, and this PRD.
