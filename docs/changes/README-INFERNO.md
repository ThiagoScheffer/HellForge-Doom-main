# HELLFORGE — Dystopian Ambient: Hell / Inferno pilot

This is a source overlay for the uploaded `platform(2).zip` and `linuxdoom-1.10(3).zip` baseline. The native DOOM tree is unchanged. Existing Phobos, Deimos, Earth Megacity, Earth Industrial, Lunar and Mars artwork files are NOT replaced.

## Apply in VS Code

1. Back up the current repository or create a local working branch. Compare the SHA-256 values in `source_manifest.json` against your source. The paths are relative to the directory containing `platform/` and `linuxdoom-1.10/`.
2. Merge the 12 files under this ZIP's `platform/` directory into the corresponding existing directory. Do not replace the entire platform tree. `artwork/`, `tools/` and `validation/` are development materials only.
3. Regenerate the embedded GPU shaders using your existing shader generation workflow (including fullscreen and SURFACE variants and supported Vulkan/Metal variants). The new `sky_inferno.glsl` includes `inferno_art.generated.glsl`, through `sky_dystopian.glsl`. Ensure recursive includes are handled. Shader bundle and root build scripts were absent from the archives. Rebuild the C++ application, not just the shaders. If your scripts are still named `Recompile-Shaders.bat` and `Build-Hellforge.bat`, run those in that order.
4. Open a stock DOOM E3 map (SKY3) and DOOM II MAP21–30 map (RSKY3) with outdoor sightlines. Enable accelerated rendering, Immersive Sky Environment and Sky Environment 2.0. Under F4 Dystopian Ambient choose `Hell / Inferno` or `Auto` (recognized stock artwork/palette only). Explicit manual override can also be tested on other skies. Off restores the original scenery. The existing graphics.cfg key accepts `dystopian_profile 7`; no new config keys. Auto now recognizes Inferno and BloodHell; unknown/custom artwork remains unchanged in Auto. Any separately maintained launcher schema will need profile value 7 if it enumerates the options.
5. Begin at High detail, Abandoned, emission On, haze On, Balanced (100), global Fog On and optical bloom On. Compare haze disabled, Light, Dense and Cinematic; also test Blackout, motion disabled, and movement/360 rotation. Check reflected and transferred skies, F4 persistence and GPU timing.

## Artwork and projection

- The original 2172 x 724 panorama is kept unchanged in `artwork/`. The original Z map is an estimated inverse depth reference; runtime uses refined discrete ID masks and authored virtual radii, not a metric Z-buffer.
- Ten independently sampled scenery plates; the original cloud/sky layer is not baked into runtime scenery. The original artwork is not replaced with procedural building primitives. Refinement uses GrabCut within a constrained band around sky-facing silhouettes, and soft mattes on sky edges. Non-sky opaque interiors retain exact source RGB; mip filtering and runtime lighting change displayed colors. Hidden pixels are approximate same-layer edge extensions, not fully reconstructed geometry. Some edge contamination and disocclusion may remain at large movement.
- Back-to-front order: skyline 144000, lava plains 100000, pyramid 72000, tentacle-bound tower 36000, far tentacles 36000, floating rocks 24000, gate 20000, ruins/bridges 12000, near tentacles 8000, near cliffs 3600 virtual units. High uses all ten groups at nine distinct radii. Medium groups into five distances; Low groups into two. Lower tiers retain the same composition, with increased mip bias; they do not remove whole plates, and still perform up to ten plate evaluations. Medium and High use a small additional halo sample. All use bounded existing skyDepthEye and cylindrical skyShellDirection. No native sectors or world geometry are added. The scene is authored as a 90-degree sector, mirrored at successive seams (four sectors around 360 degrees); not a unique complete 360-degree world. The density setting intentionally does not alter this fixed authored composition. The lower ground uses a short reflected rock strip faded into dark mottled stone.
- New atlas cache is allocated lazily for relevant primary or transferred Hell skies and released by imagesShutdown. It reuses existing bindings 4 and 5 in the sky shader. Mars binding 6, sampler count, uniform ABI and GPU pipeline definitions are unchanged. When the Inferno cache or sampler cannot load, the stock Hell background is retained. Both caches may coexist after profile switching until imagesShutdown.
- Separate RGBA8 color/coverage and R8 emissive fraction atlases, aligned, five isolated mip levels. Atlas dimensions and bytes are in `artwork/inferno_atlas_manifest.json`. Original approved architecture and Mars atlas hashes are in `source_manifest.json`.
- Red atmospheric extinction is tied to each depth and the existing Fog/haze settings. Local glow is separate from bloom; emission is sourced from estimated bright warm regions of approved art and split from the base at runtime. Source artwork includes baked lighting/haze, so Blackout is zero extra emission, not a fully unlit albedo, and haze Off does not remove the artwork's original painted haze. Motion animates a subtle deterministic light pulse, not physical tentacle deformation. Legacy sky/weather/celestial paths remain, with an Inferno-only red horizon grade and avoidance of the redundant old Hell horizon veil. Existing scene lights are not changed.

## Reproduce development assets (optional)

From this ZIP root with Python, numpy, scipy, opencv-python and Pillow:

```
python tools/inferno/refine_masks.py
python tools/inferno/generate_inferno.py
```

Runtime is embedded and has no Python dependency. Generator expects the included original artwork and masks. `validation/` contains actual standalone scenery shader renders with a synthetic sky (not gameplay screenshots).

## Verification

Both uploaded ZIPs passed ZIP integrity checks. Generated atlas decompression/lengths, padding, opaque source RGB and source profile selection were checked. Fullscreen and SURFACE GLSL compile on Mesa llvmpipe after flattening includes and adapting Vulkan set qualifiers; this is not native Vulkan or Metal validation. `validation/shader_test_results.txt` records the exact standalone tests. 30 existing-profile outputs (five profiles, three detail tiers, visible and emission) were bit-identical against the supplied pre-change shader functions. C++17 static assertions/header syntax passed with g++; full C++ build and SDL backend integration were not compiled here. The generated header is sizable and compiler memory usage can be higher. Test in the actual game before approving the art or extending this approach to the other five profiles.

To rerun standalone tests on Linux with Mesa EGL/GL and extracted *unmodified* baseline platform:

```
HF_BASELINE_PLATFORM=/path/to/baseline/platform python validation/render_inferno_mesa.py
g++ -std=c++17 -fsyntax-only -Iplatform -I/path/to/baseline/platform validation/check_profile.cpp
```

Native shader-generation/build scripts, generated GPU shader bundle and full game build environment were not supplied. No native HELLFORGE gameplay test or GPU frame-time measurement was performed. No source change to native DOOM gameplay code, map geometry, collision or AI.
