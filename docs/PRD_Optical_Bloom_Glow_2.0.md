# PRD — Optical Bloom & Glow 2.0: Emissive Halo Restoration

**Status:** Source implementation complete; standalone policy and adapted GLSL tests passed; native engine build and in-game visual acceptance pending.  
**Timestamp:** 2026-12-03 17:30 NZDT (Pacific/Auckland, UTC+13).  
**Source baseline:** User-uploaded `platform.zip` and `linuxdoom-1.10.zip`; no remote source substituted.  
**Suggested commit:** `Fix optical halo sampling and separate bloom/glow energy`

## 1. Problem and requirements

Bright LED pixels in the reported current game image have little visible soft diffusion compared with the reference. Full-bright shading and optical diffusion are distinct. Restore compact emissive halos without changing WAD artwork, world lighting, exposure, gameplay, or the eligibility rules for emitting surfaces. Preserve separate Bloom and Optical Glow controls and compatibility with Legacy Bloom.

The uploaded source confirmed that Bloom-only presentation bound a sampler with maximum LOD 0 despite sampling the last mip for whole-view metering; Glow depended on the Dystopian artwork sampler; both optical channels shared the same material coefficients and, in the combined presentation variant, shared a global suppression factor. The existing selective Gaussian blur was limited to a narrow footprint. These are source findings; the exact material classification and GPU state for the reported screenshot are not verified.

## 2. Implementation

| File | Change |
| --- | --- |
| `platform/gpu3d/device.cpp` | Allocate a dedicated linear/trilinear, clamp-to-edge mip-enabled optical sampler; release it during shutdown. Log allocation failure without failing the world renderer. |
| `platform/gpu3d/internal.h` | Declare the optical sampler. |
| `platform/gpu3d/pipelines.cpp` | Glow resource availability uses the optical sampler rather than the Dystopian sampler. |
| `platform/gpu3d/frame.cpp` | Bind the dedicated sampler for both optical channels. If unavailable, disable both effective pass flags and reset the shader's Bloom mode, retaining valid placeholder bindings. Existing target allocation, depth extraction, blur, mip generation and fallback logic are reused. |
| `platform/optical_bloom.h` | Raise compact LED/strip weights to 1.0, fixtures to 0.85, diffusers to 0.35, displays to 0.25. Keep dense coverage suppression; clamp invalid coverage conservatively. |
| `platform/optical_glow.h` | Add a separate broad-halo material policy with 65% maximum coverage reduction. Compact lights use 1.0; fixtures 0.75; diffusers 0.25; displays 0.18; text 0.10. Glass remains excluded. Existing pixel eligibility and settings policy unchanged. |
| `platform/gpu3d/draw.cpp` | Select the appropriate material policy at emission binding; interpolate current/next material weights through existing texture crossfades. No uniform layout changes. |
| `platform/shaders/emission.frag` | Allow the new 1.0 maximum selective material weight; reduce neutral-color attenuation for compact/high-weight non-sprite, non-pool sources. Retain Legacy neutral penalty and pool/sprite handling. |
| `platform/shaders/present.frag` | Use shared Bloom compositing in both presentation variants; meter each active channel independently using its own last mip. Selective Bloom mixes base blur (70%) with LOD 1.5 (30%) and gain 1.20; Legacy retains base blur and gain 0.80. Broad Glow retains LOD 2/3 (65%/35%) with gain 1.35. Suppression thresholds: Legacy 0.08, Selective 0.10, Glow 0.06; exponent 0.75. Clamp mip requests to available levels. No inactive-channel sampling. Existing HUD coverage, Glow overlay masking, palette quantization and screen-like optical blend retained. |

### Design choices and constraints

- Existing Gaussian blur kernel and pass count unchanged. A mip shoulder widens Selective Bloom without more render targets or full-screen passes. The additional LOD sample costs some fragment work; actual FPS impact is unknown.
- Existing Bloom intensity (0.65), Glow intensity (0.35), and Glow opt-in default are retained. No settings migration. The revised default Selective Bloom operates even when broad Glow is disabled.
- The new weights, gains and thresholds are initial artistic tuning constants, not a claim of exact visual matching or photometric accuracy. Separate suppression removes cross-channel coupling, but each channel still responds to its own whole-view average.
- Legacy local blur/gain and emission policy retained. Its visible output may change because the broken mip metering is corrected and combined-mode suppression is separated.
- No changes to material classification, WAD masks, dynamic environmental lighting, sprite eligibility, world geometry, gameplay, build version or README. Existing palette quantization may still remove subtle halo gradients.
- No generated shader header supplied: regenerate it with the repository's native build tooling. The uploaded sources reference `platform/gpu_shaders.h` and `scripts/compile_gpu_shaders.cmake`, neither of which was included in the archives.

## 3. Verification performed

| Check | Result |
| --- | --- |
| Standalone C++17 policy test, GCC 14.2.0, `-Wall -Wextra -Werror -pedantic` | PASS, 9,823 checks; all material kinds, coverage bounds/monotonicity, signal overrides, glass exclusion, toggle and intensity gating, optical pixel exclusions. |
| `scene3d.h` C++17 syntax-only integration check against uploaded headers | PASS. |
| Software OpenGL 4.5 GLSL syntax compile, Mesa 25.0.7 / llvmpipe | PASS for both modified fragment shaders, with/without `OPTICAL_GLOW` and `METAL` defines (8 variants). In-memory adaptation removed Vulkan set qualifiers, expanded includes and renamed a pre-existing Mesa-reserved `packed` identifier. Original project files were not rewritten for Mesa. |
| Synthetic offscreen presentation test, adapted actual shader | PASS: Off baseline, halo outside the synthetic LED core, Bloom parity between both presentation variants, additive optical-depth independence, monotonic combined contribution. |
| Native Vulkan/SPIR-V and Metal shader compilation | NOT RUN: glslangValidator, SPIR-V tools and native shader build files unavailable. |
| Full SDL3 engine compile, gameplay reproduction, GPU profiling | NOT RUN: root build files, generated header, SDL3 toolchain and IWAD absent. |

Test files (new): `tests/optical_halo_policy_test.cpp`, `tests/optical_halo_mesa_test.py`, `tests/validate_optical_halo_shaders.py`. The latter is provided for local toolchain verification; its Python syntax was checked, but its native shader compilation has not been run here.

## 4. Local integration and acceptance

1. Extract the ZIP at the local committed repository root, preserving directories. Review the changed files in Git. Do not replace entire source folders.
2. Regenerate embedded shaders via the project's existing build workflow (both ordinary and `OPTICAL_GLOW` variants, Vulkan/SPIR-V and Metal where applicable). Rebuild the executable; merely copying GLSL into a source tree without regenerating the embedded shader binaries will not update the running game.
3. Run `c++ -std=c++17 -Wall -Wextra -Werror -pedantic tests/optical_halo_policy_test.cpp -o optical_halo_test` and execute the binary (or equivalent MSVC command). Run `python tests/validate_optical_halo_shaders.py` with glslangValidator on PATH; optional SPIR-V validation and MSL translation if installed. Linux with Mesa/EGL may additionally run `python3 tests/optical_halo_mesa_test.py`.
4. Reproduce the reported wall LED scene with the same IWAD, camera, render scale, and brightness. Enable accelerated rendering, emissive textures, Selective Bloom (0.65), disable Doom palette colors, and close settings before observation. Compare Off, Selective, Legacy, Glow-only, combined, and maximum intensity. Start combined tuning at Bloom 0.85 / Glow 0.55. Those values are optional tuning suggestions, not new defaults.
5. Verify visibly soft colored diffusion beyond the LED edge without whole-room washout; texture detail preserved; bright ceiling diffusers restrained. Check camera movement, multiple LEDs, lava/fire rooms, animated signal LEDs, disabled lamps, stained glass, occluded emission, HUD, weapon overlays, palette mode, render scale changes, MSAA changes, resize and settings toggles. Test that Glow does not reduce the Bloom contribution, and that zero intensity disables the corresponding pass.
6. Compare GPU frame time with the old build on the same scene/settings. No new render passes are expected, but additional presentation sampling should be measured.

## 5. Remaining acceptance blockers

The source patch and focused tests are complete. This is not a verified production-stable engine build: native shader generation, native compilation and the reported in-game visual comparison remain required. The screenshot's actual texture material and runtime settings are not known; if halos still fail after rebuilding, inspect emission target contents, GPU pass activation and the affected texture's emissive mask/classification before modifying world lighting.
