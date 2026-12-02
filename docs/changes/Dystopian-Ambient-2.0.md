# Dystopian Ambient 2.0 — Cinematic HD Architectural Scenery

Artwork manifest generated on 2 December 2026 at 16:41:32 NZDT
(`2026-12-02T16:41:32+13:00`).

## Artwork

The source consists of original architectural meshes modeled in Python from
faceted prisms, curved profiles and structural framing. A depth-buffered
rasterizer bakes fixed three-quarter views with projected roofs, shadowed
sides, separate glazing, construction joints, and quantized material shading.
Five supplied concept sheets guided the materials and composition. The local
`reference-art/dystopian/` directory was missing, so the eight additional
references were available through their written descriptions.

| Profile | Featured architecture |
| --- | --- |
| Phobos | Cantilevered cargo terminal, deep hangar portal, mine and radar facility |
| Deimos | Terraced laboratory, isolated quarantine platform, cold-lit research tower and suspended transport |
| Earth Megacity | Archival megastructure, emergency-light tower, habitat megablocks and layered transit |
| Earth Industrial | Cooling towers, domed reactor, refinery stacks, transmission pylon and pipe racks |
| Lunar | Pressure-sealed habitat, excavation wheel, remote communications and sealed corridor |

The shared library contains 18 distinct designs. Reused forms include the
service block, transit corridor and industrial pipe rack. Sprite dimensions,
atlas bounds, ground anchors, view, profile eligibility, landmark eligibility
and baked payload hashes are in the [atlas manifest](../assets/dystopian/atlas.json).

[Architectural contact sheet](../assets/dystopian/architecture.png)

The following Vulkan captures are cropped to the skyline from a test ledge
with an unobstructed view of the scenery rings.

- [Phobos](../assets/dystopian/phobos.png)
- [Deimos](../assets/dystopian/deimos.png)
- [Earth Megacity](../assets/dystopian/earth-megacity.png)
- [Earth Industrial](../assets/dystopian/earth-industrial.png)
- [Lunar](../assets/dystopian/lunar.png)

## Rendering

Two RGBA8 atlases share the same **2048 × 1424** grid. The first stores
premultiplied surface RGB and coverage. The second stores warm windows, cool
windows, amber infrastructure and red beacons in R, G, B and A respectively.
The five mip levels are generated from independent channel averages and
separated by transparent, 16-texel aligned guards. The combined raw payload
is **22.25 MiB** at the base level and **29.64 MiB** with levels 0–4. These
figures exclude driver allocation overhead and upload staging.

Medium and High prepare both GPU textures once per renderer lifetime.
Assets are embedded with lossless compression and decoded through the
existing miniz dependency. The upload goes through the renderer's texture
copy queue, which is submitted before rendering. Failed allocation, upload
preparation or decoding selects the original procedural path. The GPU
textures are released through the image cache shutdown.

The shader reuses the 36,000, 12,000 and 3,600 unit cylinders and the bounded
camera displacement. A map-seeded candidate per angular sector selects a
profile-specific sprite. District weights vary the spacing, and terrain
elevation sets the anchors before both terrain and architecture are composited
back to front. The archival complex, quarantine station, cargo terminal and
pressure habitat are each reserved for a single landmark placement. Wide
structures fit within their sectors at their baked aspect
ratios. Built-in bridges, piers and service installations continue across
each landmark sprite. Orientation stays fixed during the level.

All sky bindings now use six fragment samplers, including full-screen sky,
sky surfaces, transferred skies, reflections and the bloom source. Statically
valid stand-ins cover the disabled and procedural paths. The existing uniform
block size is preserved. Each covered atlas sprite uses at most two texture
lookups, with the mask lookup skipped when its emission is off. Visible and
bloom passes share coverage and power logic. Atmospheric extinction and
foreground coverage both attenuate emission. Local scattering is added to
visible sky colour and the existing depth-masked bloom pass receives direct
emission. The existing global fog, whiteout and celestial effects remain in
the composite.

| Quality | Scenery |
| --- | --- |
| Low | Procedural middle ring |
| Medium | HD far and middle rings |
| High | HD far, middle and near rings, with local industrial plumes |

## Verification

- The offline tests reproduced both embedded payloads from the meshes,
  validated metadata and profile pools, and checked registered masks and
  transparent guards at all five mip levels.
- The Release engine and standard Windows launcher package compiled. The
  repository shader compiler regenerated the Vulkan binaries and translated
  the Metal variants. Only the two sky fragments changed across Vulkan and
  Metal. Both Metal fragments assign atlas textures and samplers to slots 4
  and 5. Metal execution was unavailable on Windows.
- The full-screen sky grew from 18,187 to 20,108 SPIR-V instructions and the
  sky-surface variant grew from 18,160 to 20,081, including the retained
  procedural fallback. Both binaries gained two explicit texture sample
  sites. These static counts include code on inactive branches.
- Vulkan captures exercised the five High profiles, Medium, Low, fog and
  optical bloom toggles, a transferred sky and a liquid-reflection view.
  Auto also ran on the stock E1M1, E2M1 and MAP12 levels.
  Fixed-view comparisons matched the 1.0 skyline within one 8-bit code value
  with the feature Off and with Low. Blackout and Architectural emission Off
  matched within the same tolerance. Wrapped camera headings matched, and
  isolated illumination was static between tics 10 and 75 with motion Off.
- A test copy of the Release executable with a deliberately invalid atlas
  stream logged the failure once and matched the 1.0 High skyline within
  one 8-bit code value.
- The isolated native harness saved the test map and recovered that save
  twice with the High Megacity profile active. It verified the player state.
  A 250 × 180 skyline crop clear of the harness's foreground effects matched
  before and after reload within one 8-bit code value.
- The atmospheric-cycle and episode-profile unit tests passed. The targeted
  F4 test applied Auto and switched through the detail tiers, then verified
  the settings round-trip. The broader F4 navigation test stopped at its
  Windows-page assertion, outside the Dystopian test.

## Performance

The native performance harness measured a fenced full GPU frame on an
Intel Arc 130T using Vulkan at 960 × 540 with 1× sampling. It used the same
MAP12 outdoor fixture, four headings at one position, Balanced density,
Abandoned power, Fog and Selective bloom for both versions. GPU times in
milliseconds are medians followed by the range across those headings.

| Detail | 1.0 | 2.0 |
| --- | ---: | ---: |
| Low | 4.09 (3.81–4.97) | 5.78 (5.58–5.98) |
| Medium | 4.85 (4.15–5.99) | 5.85 (5.82–6.60) |
| High | 4.56 (4.50–5.57) | 4.52 (4.38–4.59) |

All six medians were below the fixture's 16.7 ms frame budget. Low and
Medium cost 1.69 ms and 1.00 ms more. High was within 0.04 ms of the 1.0
median. Fenced CPU medians were about 1 ms across the six cases. These
measurements cover one device, map fixture and resolution.

Sky openings, tall walls and wide floors limit the visible architecture
on stock maps. The preview ledge exposes the terrain rings and foundations
that are sometimes hidden in gameplay. The artwork uses one fixed view
per design, so camera travel changes parallax without exposing new facades.

## File inventory

| Area | Files |
| --- | --- |
| Renderer | `platform/gpu3d/device.cpp`, `draw.cpp`, `frame.cpp`, `internal.h`, `pipelines.cpp` |
| Lifetime and packaged art | `platform/scene3d.h`, `platform/scene3d/images.cpp`, `platform/scene3d/dystopian_art.generated.h` |
| GLSL and embedded binaries | `platform/shaders/sky.frag`, `sky_dystopian.glsl`, `sky_dystopian_art.glsl`, `dystopian_art.generated.glsl`, `platform/gpu_shaders.h` |
| Offline tooling and tests | `tools/dystopian_models.py`, `tools/generate_dystopian_art.py`, `tools/tests/test_dystopian_art.py`, `tools/README.md`, `tests/settings_navigation.cpp` |
| Documentation | `README.md`, `docs/changes/Dystopian-Ambient-2.0.md`, `docs/assets/dystopian/atlas.json` |
| Previews under `docs/assets/dystopian/` | `architecture.png`, `phobos.png`, `deimos.png`, `earth-megacity.png`, `earth-industrial.png`, `lunar.png` |

Renderer paths and the native F4 test are relative to `duct-tape-doom-main/`.
