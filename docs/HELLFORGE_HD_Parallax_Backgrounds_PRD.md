# HELLFORGE — HD Layered Backgrounds & Atmospheric Parallax

**Product requirements document (PRD) / technical implementation standard**  
**Version:** 1.0 · Inferno-approved reference architecture  
**Status:** Approved Inferno visual baseline; mandatory standard for subsequent background implementations  
**Audience:** Codex, renderer engineers, environment artists, technical artists and QA  
**Scope:** All future Dystopian Ambient and other layered immersive background profiles, including redesigns of Phobos, Deimos, Earth Megacity, Earth Industrial and Lunar.

---

## 1. Executive decision and source authority

The Hell / Inferno implementation establishes the visual and technical baseline. The developer reports that all in-game tests passed and that the design, depth, placement, view and effects are fully approved. Future artwork must achieve this quality by preserving the approved HD artwork and separating it into authored depth plates, rather than approximating the composition with procedural rectangles or a single flattened sky image.

This PRD is grounded in the actual delivered `HELLFORGE_Inferno_Ambient_Overlay.zip`, the supplied `platform(2).zip` and `linuxdoom-1.10(3).zip`, and the developer's subsequent report of a Codex compiler-memory correction. The archive predates that correction: it contains the original byte-initializer generator and loader. The exact post-fix local source was not supplied. Consequently, the chunked-string contract in §11 is mandatory, but its example is a proposed safe encoding pattern, not a purported transcription of Codex's local patch.

**Source precedence:** the current committed, locally tested HELLFORGE workspace is authoritative; this PRD is the acceptance contract; the archived Inferno implementation is the reference for visual behavior. Inspect and reconcile actual local code before editing. Never overwrite newer local changes with an old overlay. Do not fetch, clone, pull, reset or switch branches to obtain source. Do not commit automatically. Preserve the approved Inferno and Mars artwork and all unaffected profiles.

### Evidence labels used in this document

- **Baseline:** directly inspected archived Inferno implementation or its recorded validation artifacts.
- **Reported approval:** developer's successful in-game acceptance and Codex's embedding fix; no independent access to the post-fix executable or source.
- **Requirement:** mandatory for new work; may go beyond the baseline where needed to reproduce quality safely.
- **Optional improvement:** requires separate visual/performance approval; not part of the already approved implementation.

## 2. Product goals, non-goals and success criteria

### Goals

1. Preserve the original artist-approved pixel-art detail, recognizable silhouettes, geometry, lighting relationships, scale and composition at the intended in-game field of view.
2. Create a believable world beyond the playable DOOM map with near, middle, far and overhead scenery that responds independently to camera movement.
3. Preserve player-relative perspective, stable horizon alignment, vertical placement, correct depth order and apparent world-space anchoring. No visual swimming, unintended tilt, stretched ground or layer gaps during normal movement.
4. Produce convincing atmospheric perspective using distance-specific haze, colour convergence, texture filtering and renderer-side sector illumination. Maintain strong but localized emissive effects.
5. Preserve existing sky, clouds, stars, sun/moon/Mars, eclipse, weather, lightning, fog, reflections, transferred skies, optical bloom and native map occlusion.
6. Provide a reproducible offline asset pipeline, bounded GPU/CPU memory and compiler-friendly binary embedding. Every approved background can be rebuilt from its checked-in source artwork, masks, metadata and generator.

### Non-goals

No changes to native gameplay geometry, collision, actors, thinkers, AI, gameplay RNG, gameplay light levels, WAD assets or save semantics. No required runtime Python, Blender, OpenCV or generative service. No per-frame texture construction, repeated texture uploads, unbounded per-pixel searches or new fullscreen blur pass. No change to approved environments unrelated to the current task. No claim that a single concept image provides a true 3D scene or metric depth buffer.

### Release gate

An implementation is not approved merely because a shader compiles. It must pass asset-integrity tests, native compilation, renderer regressions and actual gameplay visual review against an approved mockup. If it looks like a prop lineup, generic skyline, flat poster or miniature model collection, revise the artwork or placement before requesting approval.

## 3. Art direction and authoring input contract

### 3.1 Reference workflow (required)

1. Collect references for architecture, geology, materials, colour, illumination, scale and the original DOOM sky identity. Determine what is distinctive about the new profile.
2. Create an original, wide horizontal artwork from the player's viewpoint. Approve the composition and a mockup over a real in-game screenshot before writing code.
3. Establish coherent ground datums, engineered foundations where appropriate, distant terrain, foreground texture, negative space and dominant landmarks. Do not use an overhead miniature/isometric view for player-eye scenery. Architecture should be upright unless intentional deformation is part of the design (e.g. Inferno).
4. Author the actual renderable HD artwork and its depth decomposition. Preserve the approved source unchanged; do not redraw it into simplified procedural buildings. Use neutral grey building/scene studies when new forms or hidden surfaces need clarification.
5. Plan the full azimuth coverage and vertical viewing envelope. A single 90-degree composition can be mirrored as in Inferno, but this is an accepted limitation, not a unique 360-degree world. For a unique panorama, author all sectors with compatible endpoints, depths and lighting. Verify wrap continuity at each sector boundary.

### 3.2 Required source assets

| Asset | Purpose / format |
|---|---|
| `original.png` | Lossless authoritative RGB artwork at native resolution. Inferno: 2172 × 724 (3:1). No destructive rescaling or colour grading. |
| `z_depth_16bit.png` | Artistic inverse-depth authoring reference, grayscale uint16; black = far/sky, white = near. Not metric Z, not runtime geometry. |
| `layer_ids.png` | Literal integer ID per pixel (8-bit grayscale for ≤256 labels). ID 0 = live sky. Never rescale IDs with interpolating filters. |
| `layer_ids_refined.png` | Approved refined segmentation, same coordinates and dimensions. |
| `layer_color_map.png` | Optional false-colour review visualization; never use as the runtime ID map. |
| `layers.json` | Stable IDs, semantic names, depth order, radii, masks, authored anchor, intended azimuth and vertical projection. |
| Per-layer RGBA cutouts / clean plates | Original RGB, coverage alpha and reconstructed hidden regions where necessary. |
| Emission masks | Aligned control data; identify actual luminous sources, not every bright surface. |
| Generated atlas + manifest | Packed crops, padding, mip levels, dimensions, channel semantics, byte lengths and hashes. |
| Review references | Original, depth map, segmentation, composite, representative camera displacement and game mockup. |

Naming above is a reusable convention; keep the existing repository's naming patterns. Do not introduce dependencies into gameplay simply to consume authoring files. Runtime should use embedded pre-generated data.

### 3.3 Profile-specific visual identity

| Profile | Future HD art target | Atmospheric treatment |
|---|---|---|
| Phobos | UAC Logistics, connected cargo/mining complexes, crater belt and far industrial megacity | Warm orange dust, golden-yellow source glow |
| Deimos | Quarantine laboratories, stepped research blocks, radomes, isolated terraces and bridges | Cold blue-grey depth, restrained warm lights |
| Earth Megacity | Monumental archival/corporate structures, dense habitation districts and elevated transport | Dark teal/cyan haze, occasional amber-red emergency lighting |
| Earth Industrial | Reactors, cooling towers, refinery networks, pylons, large pipe corridors | Polluted grey-green air, source-local steam/soot |
| Lunar | Sealed habitats, excavators, pressure tunnels, remote installations, impact basins | Vacuum-like contrast; no broad added atmospheric extinction; localized dust only |
| Hell / Inferno | Obsidian monoliths, glowing portals, pyramids, skeletal ruins, lava and suspended tentacles | Deep crimson shadows, scarlet and molten-orange emission, red distance haze |

These are approved directional concepts, not authorization to replace the current five profile assets before their new designs are reviewed. Each must be recognizably distinct with effects disabled. Avoid filling the entire field with equal-size landmarks or cloning the same building across every depth.

## 4. Exact Inferno reference decomposition

**Baseline:** source size 2172 × 724; eleven visible-surface IDs including sky, ten runtime scenery plates; nine distinct High-tier virtual radii. IDs are semantic labels, not draw order. The renderer uses authored radii and cropped source coordinates, not the continuous 16-bit Z image.

| Draw order (far → near) | ID | Plate | Radius (DOOM units) | Source rectangle `(x,y,w,h)` px | Relative parallax* |
|---:|---:|---|---:|---|---:|
| 1 | 1 | Far infernal skyline | 144000 | 0,251,2172,219 | 2.50% |
| 2 | 2 | Distant lava plains | 100000 | 0,365,2102,226 | 3.60% |
| 3 | 3 | Infernal pyramid | 72000 | 329,178,575,267 | 5.00% |
| 4 | 5 | Tentacle-bound tower | 36000 | 1686,0,389,470 | 10.00% |
| 5 | 8 | Far hanging tentacles | 36000 | 25,0,1650,239 | 10.00% |
| 6 | 10 | Floating rocks | 24000 | 368,151,1742,94 | 15.00% |
| 7 | 4 | Monolithic gate | 20000 | 1184,33,345,497 | 18.00% |
| 8 | 6 | Ruins, bridges, lava terraces | 12000 | 0,88,2172,636 | 30.00% |
| 9 | 9 | Near hanging tentacles | 8000 | 99,0,986,282 | 45.00% |
| 10 | 7 | Near volcanic cliffs | 3600 | 0,432,2172,292 | 100.00% |
| — | 0 | Live sky/clouds | Infinite | Not packed | 0% translation |

*Small-displacement ratio `3600 / radius`, not a linear screen-space offset. The actual projection is cylindrical and perspective-aware. Radius controls apparent parallax, not an independent resizing of the artwork.

Maintain a stable painter order even where radii coincide; the tower and far tentacles are an example. For future profiles, choose radii according to actual visual scale rather than forcing precisely ten plates. Use separate groups for overhead elements and distinctive landmarks where depth would otherwise be lost. Do not collapse nearby and distant objects into one texture plane merely because their image heights overlap.

## 5. Offline segmentation, hidden surfaces and original-pixel preservation

### 5.1 Refine the masks (baseline algorithm)

The original Inferno IDs were manually estimated from the approved panorama. The archive's `tools/inferno/refine_masks.py` performs constrained OpenCV GrabCut refinement against the sky only:

- Compute Euclidean distance transforms of foreground (`id != 0`) and background. Establish foreground cores and bounded exterior bands. For skyline ID 1 use core 23 px and exterior band 32 px; for IDs 5/6 use 14/24 px; for other IDs use 6/16 px. Keep existing foreground below row 450 marked definite foreground.
- Seed OpenCV with 7367; run five iterations with a mask initialization. Newly recovered pixels inherit the nearest original foreground ID; removed foreground becomes ID 0. Internal scenery-to-scenery IDs are not reassigned by the sky refinement.
- Save the refined ID map and inspect it against a contrasting synthetic sky. Fine tendrils, roof silhouettes, bridge gaps and thin spikes are critical. The archive records 20,470 removed and 27,623 added foreground pixels; these are reference-run counts, not targets for new artwork.

**Requirement:** manually refine or use additional authored masks when automatic refinement removes fine shapes, leaks painted sky or produces jagged boundaries. Do not declare segmentation correct solely because every pixel has an ID.

### 5.2 Disocclusion reconstruction (baseline algorithm)

A cutout of visible pixels alone is inadequate: translation exposes areas formerly covered by nearer objects. For plate ID `i`, let `rank[i]` be its draw order, with sky rank zero. Use the original visible mask for `i`, distance to its nearest same-layer pixel and its nearest coordinates. Reconstruct only pixels originally assigned to nearer plates within the authored margin:

```text
visible = (ids == i)
hidden = (rank[ids] > rank[i]) AND (distance_to_visible <= margin[i])
filled_RGB = nearest same-layer RGB
filled_RGB[visible] = original_RGB[visible]
```

Inferno margins in pixels by ID: `{1:36, 2:44, 3:25, 5:28, 8:16, 10:15, 4:32, 6:145, 9:18, 7:0}`. The generator uses deterministic RNG seed 7367, with ±3 px candidate source jitter accepted only if still inside the same visible layer, to break up long edge streaks. Never fill hidden regions by sampling another object's colour.

The approved implementation uses approximate edge reconstruction, not complete hidden objects. Future complex silhouettes may need separately authored clean plates or inpainting limited to hidden areas. Preserve all originally visible opaque RGB pixels. Determine required margins from maximum allowed camera translation, elevation and filter footprint, then visually verify disocclusion. A new reconstruction method is acceptable only if it preserves the approved visible composition.

### 5.3 Coverage, premultiplication and fidelity

The reference uses a sky-facing feather width of 18 px for far skyline, 2 px for all other plates. `inside` is distance to the sky boundary of the combined foreground; `edge = smoothstep(0,width,inside)`. Visible pixels receive this coverage; reconstructed hidden pixels get full coverage; the rest are transparent. Internal object boundaries should remain opaque; verify where they meet sky.

Store `RGB_premul = round(original_or_filled_RGB * alpha / 255)`, with alpha also stored. Do not premultiply again in the shader. At alpha 255, RGB must equal source RGB byte-for-byte. At a soft edge, RGB intentionally changes to premultiplied form. Verify the combined alpha footprint matches the refined foreground, and a painter-order composite of opaque interiors matches the original. Preserve the immutable original image and SHA-256 even though runtime displays filtered, atmospherically graded artwork. Never claim that every displayed pixel is bit-identical to the concept under arbitrary weather or camera conditions.

## 6. Material atlas and generated metadata

**Baseline:** one profile-specific pair of atlases, same dimensions 2624 × 2768; RGBA8 premultiplied surface/coverage and R8 premultiplied emissive fraction. Five levels (0–4). Exact total decoded texture payload 48,374,260 bytes (46.1333 MiB); colour 38,699,408 bytes and mask 9,674,852 bytes. This excludes allocator overhead, staging and temporary decompression buffers.

### Packing procedure

1. Crop each plate to nonzero alpha bounds plus up to 2 px transparent guard, retaining the full original source rectangle `(sx,sy,w,h)` in metadata.
2. Allocate 16 px padding on each edge and round allocation width and height up to multiples of 16. Shelf-pack sorted by descending width then height, search bounded atlas sizes (reference widths 2240 through 4096 in steps of 128, height ≤4096), minimize texel area. For other profiles choose suitable bounded dimensions based on actual device support and asset count; do not hard-code Inferno dimensions for different art.
3. Align tile origins and padded extents to 16 px. Extrude crop boundary texels including alpha into padding; retain any internal transparent guard pixels. Colour and mask rectangles must match exactly.
4. Generate each mip by rounded 2×2 area averages of premultiplied channels. The aligned/padded reference packing isolates footprints through level 4. Sample only approved levels; avoid global GPU mip regeneration that would cross tile boundaries. If changing mip count, adjust alignment, padding and isolation tests.
5. Serialize levels in order 0 through 4, tightly packed row-major, independently for colour and emission. Compress each byte stream with zlib level 9; assert round-trip decompression equals the raw stream. Emit compiler-friendly chunks (§11) and generated GLSL metadata from the same packing result.

Runtime metadata must include source size, atlas size, plate count, source rectangles, atlas rectangles, radii and stable far-to-near order. Archive example: gate ID 4 at source `(1184,33,345,497)`, atlas `(2224,16,345,497)`. Atlas cropping is a storage optimization only: the source origin is mandatory to preserve the approved composition. Never recenter or fit cropped assets independently.

Texture sampling clamps local texel coordinates to `[0.5, size-0.5]` within the crop; reject samples outside source rectangles. Use the same UV and primary LOD for surface and emission. Validate allocation bounds, mip footprint isolation, exact base-level source crops, channel alignment, decoded byte lengths and hashes.

## 7. Projection, image positioning and view contract

### 7.1 Shared camera rays (baseline)

`sky.frag` uses `normalize(vWorld-c.eye.xyz)` for SURFACE and the existing perspective camera basis for fullscreen: `normalize(forward + right*screen.x/projection.x - up*screen.y/projection.y)`. Here `screen=vUV*2-1`. The two paths must agree for the same viewing direction. Compute `angle=atan(ray.y,ray.x)`, `rise=ray.z/max(length(ray.xy),1e-4)` and derivative footprint `max(length(dFdx(ray)), length(dFdy(ray)))` before divergent control flow. Keep the current camera FOV, aspect ratio and sky conventions.

### 7.2 World-relative cylindrical horizon shells

Reuse `skyDepthEye()` and `skyShellDirection()` in `shaders/sky_depth.glsl` rather than applying screen-space scrolling. The reference bounds camera displacement relative to a stable `depthOrigin` with nearest radius 3600:

```glsl
vec3 delta = eye - origin;
delta.xy /= 1.0 + length(delta.xy)/(3600.0*0.0875);
delta.z  /= 1.0 + abs(delta.z)/(3600.0*0.025);
vec2 axis = vec2(cos(angle), sin(angle));
vec3 eyeBasis = vec3(dot(delta.xy, axis),
                     dot(delta.xy, vec2(-axis.y,axis.x)), delta.z);
vec3 relative = eyeBasis/radius;
float travel = sqrt(1.0-relative.y*relative.y)-relative.x;
vec2 direction = vec2(angle+asin(relative.y), rise*travel+relative.z);
```

The reference bounds horizontal displacement asymptotically to 315 units and vertical displacement to 90 units, keeping the camera inside every cylinder. The angle/rise vary with camera translation, not time. Keep `skyDepthOrigin` stable using the existing origin lifecycle; do not recenter on each frame or on incidental view changes. Preserve world anchoring when save/reload, map restart, reflected and transferred sky rendering use the existing camera context. Test those paths explicitly.

### 7.3 Exact Inferno panorama mapping

Inferno authors one nominal 90° panorama and repeats it as four mirrored sectors over one turn. The mapping in `infernoPlatePoint()` is:

```glsl
float t = fract(-direction.x / skyTurns * 2.0 + 0.25) * 2.0;
float u = 1.0 - abs(t - 1.0);
vec2 p = vec2(u, 0.59 - direction.y * 1.05) * infernoSourceSize;
vec2 local = p - sourceRect.xy;
// Outside crop: no coverage; do not clamp out-of-bounds objects into view.
vec2 uv = (atlasRect.xy + clamp(local, vec2(0.5), atlasRect.zw-vec2(0.5))) / atlasSize;
```

`skyTurns = 2π`. At reference heading 0, zero eye offset and level ray, `u=0.5`, `v=0.59`. That is the intended centre and vertical placement, not the image centre in both axes. All plates share this mapping so the reference composition is registered at the origin. Each plate evaluates its own radius before mapping. Do not replace this with arbitrary offsets, random rotation, planar billboard facing or independent scaling. Mirrored sector endpoints are continuous in position but have a direction reversal; avoid distinct landmarks being cut in half at these seams. Full unique 360° content is an optional separately approved improvement.

For new art, author the horizontal span, centre heading, horizon fraction and vertical rise scale as profile metadata; use Inferno's values as the regression baseline, not universal constants. For natural cliffs and terrain, bounded horizon shells are sufficient; optionally use renderer-side relief/virtual horizon sectors or actual renderer-only 3D horizon geometry where the flat plate assumption fails. Do not add physical gameplay sectors or modify native sector lights. A new geometry path requires a visual and performance comparison and must obey existing sky masking, reflections and fallback.

### 7.4 Ground and overhead continuity

Inferno's nearest plate (array index 9, ID 7) continues below the source image using a reflected 34 px band with period 68 px; never clamp the last image row across the downward view. For excess source y: `reflected=34*(1-abs(fract(excess/68)*2-1))`, `p.y=H-0.5-reflected`; darken toward 0.42 with `smoothstep(0,95,excess)`, fade emission with `1-smoothstep(0,80,excess)` and transition to mottled dark stone with `smoothstep(24,115,excess)`. The mottling is stable world-direction noise (reference sin frequencies 431/193 and 881/307, weights .23/.20). Preserve a coloured textured terrain continuation rather than a pure black band, stretched pixels or an obvious repeating mirror. For overhead array indices 3,4,8 (IDs 5,8,9), top fade is `smoothstep(-55,18,p.y)`; for negative y sample row .5 under that fade. Inferno returns empty above `ray.z > .90`. Reauthor top/bottom extensions and cutoffs for different artwork; inspect looking up and down as well as straight ahead.

## 8. Atmosphere, sector lighting, materials and effects

### 8.1 Compositing contract

Reuse the existing `DystopianSample { color, emission, coverage }` and `dystopianOver()` in `sky_dystopian.glsl` for consistent premultiplied colour, alpha and emission:

```glsl
out.color    = back.color * (1-front.coverage) + front.color;
out.emission = back.emission * (1-front.coverage) + front.emission;
out.coverage = front.coverage + back.coverage*(1-front.coverage);
```

Render far-to-near; opaque nearer plates extinguish both distant colour and distant emission. Do not illuminate through opaque scenery or multiply premultiplied alpha twice. Composite over the existing dynamic sky, not a new flattened sky image. Use existing map depth testing; scenery must remain beyond the player map.

### 8.2 Exact Inferno atmospheric parameters

Reference `infernoScene()` starts with air `vec3(.52,.105,.055)` and a low horizon veil: `(1-smoothstep(-.03,.45,rise))*min(.32,.12*haze)`. Haze is enabled only if architectural haze and global Fog are enabled, then multiplied by `1 + .45*clamp(c.haze.w,0,1) + .22*clamp(c.weather.x,0,1)` and the clamped intensity multiplier in `dystopianPass.z` (0–2). User intensity values 50/100/150/200 percent. This is a depth-based shader approximation of sector illumination and atmospheric perspective, not a modification of native map sector lighting.

| Plate order | Extinction τ | Exposure |
|---|---:|---:|
| Skyline | .62 | 1.00 |
| Lava plains | .47 | 1.00 |
| Pyramid | .34 | 1.00 |
| Bound tower | .25 | .99 |
| Far tentacles | .26 | .97 |
| Floating rocks | .18 | 1.00 |
| Gate | .12 | 1.00 |
| Ruins | .075 | 1.00 |
| Near tentacles | .055 | .98 |
| Near cliffs | .018 | .98 |

Use `T=exp(-tau[i]*haze)`. The farther layer converges toward air colour instead of simply becoming black. The baseline coefficients are per-plate art-directed values, not a physical metric-density model and not strictly monotonic for every individual landmark. For other profiles use matching air and extinction; for Lunar no broad added haze. Keep the renderer's established colour-space conventions; do not silently apply new gamma conversions.

### 8.3 Emission and controlled glow

The baseline derives a scalar estimate from RGB normalized to [0,1]:

```text
warm = clamp((r-.35)/.52,0,1) * clamp((r-max(b,g)*.45-.20)/.48,0,1)
hot = clamp((g-.12)/.52,0,1)
glow = clamp(warm*(.52+.48*hot),0,1)
```

For IDs 8/9/10 multiply glow by .07; skyline ID 1 by .55; gate ID 4 takes the maximum of glow and `clamp((r-.38)/.60,0,1)*.65`. Store `round(glow*alpha)` as R8. This is a heuristic for bright molten/portal regions, not a recovered physical material. For future art prefer explicitly authored masks that distinguish luminous surfaces from bright non-emissive rock or metal. Do not classify all warm paint as emissive.

The runtime samples premultiplied colour `surface` and emission fraction `fraction=clamp(mask.r/max(surface.a,.0001),0,1)`. With applicable top and ground modifiers, `source=surface.rgb*top*groundDark`, `a=surface.a*top`. The deep apron may replace the source with textured dark stone under its fade. Compute:

```glsl
vec3 radiance = source * (.72*fraction);
vec3 base = (source-radiance)*exposure[i];
vec3 color = base*T + air*a*(1-T);
vec3 emission = radiance*power*pulse*T*groundEmission;
```

Power multipliers with lights On: Operational 1.10, Abandoned .88, Emergency .42, Blackout 0. Lights Off also 0. Motion On uses deterministic pulse `.96+.07*sin(time*.65+i*1.91)+.035*sin(time*1.37+direction.x*8)`; Motion Off uses exactly 1. Do not animate the location of a plate. The existing reference does not deform tentacles or independently animate lava geometry. New effects may be separately approved, bounded and gated by motion settings.

For Medium/High when haze and power are nonzero, take a soft emission sample at `min(4,lod+2.5)`, multiply by top and ground-emission factors, then compute `max(0,soft-fraction*a*.45)*min(haze,2)*power*T*.14` and add `vec3(1,.16,.025)*scatter` to `scene.color`. This adds a modest halo in adjacent air within sampled plate bounds. Do not feed that halo back to the bloom source. Use existing optical extraction with the same surface projection, emission and coverage. Existing eclipse extraction may contain separate non-architecture radiance: test architectural emission independently, not that the entire sky is black.

**Baked lighting caveat:** the source has painted red glow, haze and shadows. Blackout means zero additional architectural radiance, not removal of all warm pixels. Haze Off removes added haze, not painted atmosphere. If future art must support a truly unlit material state, author separate neutral albedo and lighting/emission data rather than promising to reconstruct them from one flattened image. Keep permanent wear stable when power states change.

### 8.4 Existing sky and weather integration

In `sky.frag`, enable `separateScenery` only for resolved active profiles and eligible render passes (`c.effects.z==0`). Suppress legacy painted scenery/depth bands only while the new profile is valid. Use the existing dynamic atmosphere; on manually overridden unrecognized skies without validated separation masks, the baseline uses the upper WAD palette and a conservative gradient instead of reinserting inseparable legacy scenery. Never claim exact separation of unknown WAD sky art.

At Inferno composition, the additional horizon grade is `grade=(1-smoothstep(.04,.86,rise))*.30`, with `mix(sky,sky*vec3(1.12,.56,.49)+vec3(.12,.014,.006),grade)`. This artistic grade is not switched off by the architectural haze option. Avoid duplicating the old Inferno/Blood Hell horizon veil when profile 7 is active. Keep existing mood, independent atlas emission, final global fog and optical factors in their established order. Preserve corona occlusion by scenery coverage. Fullscreen and SURFACE shaders must execute the same profile compositor. Do not bake clouds, lightning, stars, sun/moon/Mars or weather into the runtime plates.

## 9. Texture filtering and quality tiers

The Inferno runtime uses `fp=max(footprint,0.00001)` and:

```glsl
float lod=clamp(log2(max(1.0,fp*max(sourceWidth/(skyTurns*.25),sourceHeight*1.05)))
                + float(3-quality)*.7,0.0,3.5);
```

Use explicit `textureLod` after derivative evaluation. The maximum primary LOD is 3.5; the soft halo may reach level 4. Preserve pixel-art detail near the camera and suppress shimmer at distance. Do not apply conventional photographic blur over the complete sky or player scene. Tune per-profile footprint for actual authored angular span and projection. The reference optical extraction uses an atlas footprint factor of 0.5 to accommodate its pass resolution.

| Setting | Inferno distance mapping | Plates / cost implications |
|---|---|---|
| Low (1) | radius ≥72000 →100000; otherwise →12000 | All 10 plates; 2 radii; LOD bias +1.4; no halo sample |
| Medium (2) | ≥72000 →100000; ≥24000 →36000; ≥12000 →12000; ≥8000 →8000; otherwise 3600 | All 10 plates; 5 radii; bias +0.7; conditional halo |
| High (3) | Original authored radii | All 10 plates; 9 radii; bias 0; conditional halo |

Lower tiers preserve composition rather than remove landmarks. They still iterate up to ten plates; grouping distances alone does not guarantee fewer shader evaluations. Optimize only after profiling. For future profiles, keep art recognizable on Low and Medium; document any different tier strategy. Maintain bounded plate count and texture reads. Density is intentionally inert for the fixed Inferno panorama; expose that limitation accurately rather than randomly moving approved landmarks.

## 10. Runtime integration and compatibility

### 10.1 Source ownership (archived twelve-file overlay)

| File under `platform/` | Responsibility |
|---|---|
| `dystopian_ambient.h` | Stable profile values, Auto resolver and deterministic seed (no gameplay RNG) |
| `scene3d.h` | Settings defaults and new cache declarations |
| `settings_panel.cpp` | F4 profile choice, descriptions and existing setting keys |
| `gpu3d/internal.h` | Artwork preparation declaration |
| `gpu3d/frame.cpp` | `prepareSkyDystopianArtwork()` before pending world drawing |
| `gpu3d/draw.cpp` | Profile resolution per sky image, cache selection, uniforms, visible/optical bindings |
| `scene3d/images.cpp` | Lazy atlas decoding/upload, error fallback and shutdown |
| `scene3d/inferno_art.generated.h` | Generated embedded texture streams; new format mandatory (§11) |
| `shaders/inferno_art.generated.glsl` | Generated source and atlas rects, radii and dimensions |
| `shaders/sky_inferno.glsl` | Authored plate projection and compositor |
| `shaders/sky_dystopian.glsl` | Dispatch and shared compositing helpers |
| `shaders/sky.frag` | Scenery separation, live-sky composition and optical integration |

Also inspect dependencies without gratuitously editing them: `shaders/sky_depth.glsl`, `gpu3d/pipelines.cpp`, GPU texture creation, atmosphere/profile recognition, configuration persistence, launcher schema, actual build scripts and generated shader bundle. Existing Mars sampler and atlas remain unchanged. Use one shared reusable HD compositor parameterized by metadata if a later refactor is proven equivalent, rather than duplicating arbitrary shader logic for every profile.

### 10.2 Profile selection and settings

Stable profile values: 0 Off, 1 Auto, 2 Phobos, 3 Deimos, 4 Earth Megacity, 5 Earth Industrial, 6 Lunar, 7 Hell / Inferno. Default Off; accelerated rendering, Immersive Sky and Sky Environment 2.0 are prerequisites. Auto relies on existing artwork/palette classification, not just filename. Stock SKY3 / RSKY3 recognized as Inferno / BloodHell map to 7; unknown and unsupported E4 environments remain Off in Auto; manual selection can override. Do not renumber saved values or silently change other profiles' automatic behavior.

Preserve `dystopian_profile`, `dystopian_detail` (1–3), `dystopian_density` (0–2), `dystopian_power` (0–3), `dystopian_lights`, `dystopian_haze`, `dystopian_haze_intensity` (50/100/150/200), `dystopian_motion`. Archived defaults: profile 0, detail 3, density 0, power 1, lights/haze/motion 1, haze intensity 100. Existing configuration and launcher values must load; update separately maintained launcher enumeration only if needed. Validate persistence and help text. No new settings key solely to reproduce the approved background.

### 10.3 GPU resources and uniform ABI

`prepareSkyDystopianArtwork()` prepares artwork for the primary and any non-empty transferred sky batches before drawing. `requestedDystopianProfile()` checks prerequisites and resolves each sky image. `dystopianProfileFor()` returns 0 for Inferno when either texture or sampler is unavailable; do not suppress stock scenery on failed allocation. `prepareInfernoArtwork()` attempts allocation once per image-system lifetime, decodes zlib through miniz, validates exact decoded length, calls `gpuCreateTexture` with the correct format, dimensions, stride and five levels, and publishes the cache only after both textures succeed. Handle bad allocation and decode failures without leaving partially active scenery. `imagesShutdown()` releases and resets the cache and attempt flag. Both existing and Inferno caches may coexist until shutdown; plan total memory accordingly.

Baseline sky bindings use seven sampled images: 0 WAD art, 1 palette, 2 clouds, 3 legacy depth art, 4 Dystopian colour atlas, 5 Dystopian emission atlas, 6 Mars. Profile 7 selects its own atlas pair for slots 4/5; others use the existing pair. Unavailable artwork uses the established dummy binding and a safe profile state. No new bindings or pipeline count changes in Inferno. Keep primary, transferred, reflected and optical paths consistent.

`SkyUniforms` is 672 bytes, aligned to 16; offsets for `dystopian`, `dystopianOptions`, `dystopianPass` are 624,640,656 in the archive. Preserve matching C++/GLSL ABI and static assertions. Fields: `dystopian=(profile,detail,density,power)`, `dystopianOptions=(lights,haze,motion,seed)`, `dystopianPass=(optical pass,atlas available,haze multiplier,reserved)`. The seed is derived from episode/map/profile/art fingerprint, masked to 16 bits for exact float representation. Do not use load serials or gameplay RNG. Retain existing optical-pass meanings (ordinary, architecture extraction, eclipse extraction variants). No ABI changes unless explicitly justified and all shader variants regenerated.

## 11. Mandatory compiler-memory correction — chunked embedded artwork

**Priority: P0 / release blocker. Applies to every new HD artwork generator, not just Inferno.**

### 11.1 Problem and approved correction

The archived Inferno header is 23,100,395 bytes of C++ source and defines compressed streams as millions of comma-separated `unsigned char` initializers. It is included in `images.cpp`, so affected targets repeatedly parse large initializer expression lists. The archived C++ syntax check recorded peak memory of 757,784 KiB (about 740 MiB); that figure is a historical measurement for the old header check, not a full native build or a measurement of the fixed version.

The developer reports that Codex corrected this by changing the embedded artwork to chunked string literals, reconstructing the identical compressed byte sequence in the loader, and updating the generator to emit the new format. Preserve this fix. Never regenerate the old byte-initializer format from the archived script. Do not use the archived overlay to overwrite the tested local header/loader/generator. Inspect the current implementation and reuse its working encoding contract exactly where available.

### 11.2 Required binary contract

- Compress the raw mip payload deterministically. Store the compressed bytes losslessly in independently bounded string-literal chunks rather than an initializer expression for every byte. Use the actual validated local chunk size and format; 4096 decoded bytes per chunk is a conservative proposed example, not a confirmed Codex constant.
- Avoid a single enormous concatenated C++ string literal; respect the supported compiler's individual literal limits, including MSVC. Avoid arrays of millions of individual integer expressions. Keep only a modest number of chunk descriptors.
- Store explicit chunk lengths and total compressed byte count for each stream. Embedded `0x00`, `0x80`–`0xff`, quotes, backslashes and a final zero byte must survive unchanged. Never use `strlen`, C-string constructors without a length, or include each literal's compiler-added NUL terminator.
- Reassemble chunks in original order into an unsigned-byte buffer, checking overflow, total length and representability as `mz_ulong`. Hash and byte-compare the reconstructed compressed bytes against the compressor output; then verify decompressed length and hash against the original raw mips.
- Allocate only during the existing lazy cache upload. Release compressed staging and decoded CPU data as soon as texture upload ownership permits. Handle failed allocations/decode and restore the normal background, without publishing half a cache.
- Update validation tooling to decode the actual chunk format. The archived Mesa script `decode()` uses a regex for the old integer initializer; it will need migration or an independently generated binary fixture that is verified against the compiled loader. Update source manifests and regeneration docs together. Do not keep a stale generator that can regress the build.

### 11.3 Illustrative safe pattern if the local corrected implementation is unavailable

This is an example contract, not the exact local Codex patch. The real generator emits all chunks and explicit sizes; do not hand-edit generated headers.

```cpp
// Example: escaped bytes; each literal is independent.
inline constexpr char color_0000[] = "\x78\xDA\x00\xFF";
inline constexpr char color_0001[] = "\x2A\x00";
struct Chunk { const char* data; std::size_t size; };
inline constexpr Chunk colorChunks[] = {
    {color_0000, sizeof(color_0000) - 1},
    {color_0001, sizeof(color_0001) - 1},
};
inline constexpr std::size_t colorPackedBytes = 6;
```

The example byte stream demonstrates encoding only; it is not a valid zlib image payload. A generator can emit each byte as a two-digit `\\xHH` escape with each next byte starting its own escape. If the repository uses a different proven chunk encoding, keep it. Do not concatenate all chunks into a single compile-time string. A loader may reserve an exact-size buffer then append each chunk by explicit length:

```cpp
// Illustrative reconstruction; adapt to actual project types and error policy.
std::vector<unsigned char> packed;
packed.reserve(expectedPackedBytes);
for (const auto& chunk : chunks) {
    if (chunk.size > expectedPackedBytes - packed.size())
        return GpuTextureRef{};
    const auto* begin = reinterpret_cast<const unsigned char*>(chunk.data);
    packed.insert(packed.end(), begin, begin + chunk.size);
}
if (packed.size() != expectedPackedBytes) return GpuTextureRef{};
// Check mz_ulong capacity for packed.size() and expectedRawBytes.
// mz_uncompress into exact-size decoded storage; verify status and length.
// Upload with correct dimensions, channel stride, mip count and texture format.
```

A safe alternative, subject to repository build conventions, is to compile large asset data in one dedicated translation unit and expose declarations elsewhere, or use generated binary resource objects. Neither is required to reproduce the approved chunked-string implementation. Avoid including large definitions in common headers or gratuitously duplicating parsing across targets.

### 11.4 Mandatory acceptance for the next build

| Test | Required result |
|---|---|
| Encoding round trip | All 256 byte values, internal/final NUL, empty/tiny streams and multi-chunk boundaries reconstructed exactly |
| Compressed stream integrity | Identical length, bytes and SHA-256 before/after embedding migration |
| Raw mip payload integrity | Identical decoded length, byte sequence and SHA-256 |
| GPU texture contract | Same format, dimensions, mip levels, stride, source rectangles and emission alignment |
| Generator repeatability | Regeneration produces corrected chunk format; no per-byte initializer regression |
| Native compilation | All affected targets compile using the supported compiler(s); no compiler OOM or giant-string errors |
| Compiler resource measurement | Compare peak compiler RSS/working set and elapsed clean build against the old format when reproducible; report target, compiler, flags, parallelism and machine. No fabricated improvement percentage. |
| Runtime image equivalence | Fixed-format versus old-format render outputs identical under matched shader/camera/texture inputs (or a documented justified tolerance for backend differences) |
| Failure handling | Malformed lengths or truncated data cannot read beyond buffers or activate a partial cache |

The embedding change must not alter artwork, projection, colour, lighting, depth, mipmaps or effects. It is a build/storage representation fix, not an artistic redesign.

## 12. Reproduction workflow and implementation milestones

Use a staged process with explicit visual gates. Complete each stage before investing in all environments simultaneously.

| Stage | Work | Required output / gate |
|---|---|---|
| A — Source audit | Inspect local README, code, fixed embedding format, current build scripts, profile resolver, settings, atlas lifetimes, shader includes and approved assets | Baseline commit/hash, exact dependencies, scoped change plan |
| B — Art approval | Produce native-resolution panorama and player-view mockup; establish profile-specific palettes and forms | Developer-approved original artwork and expected gameplay view |
| C — Depth authoring | Create 16-bit artistic Z map, IDs, refined mattes, authored distances and source coordinates | Approved depth map, per-layer contact sheet, occlusion plan |
| D — Material bake | Reconstruct hidden edges, author emission, premultiply, crop, pad, pack, generate mips and chunked embedding | Deterministic atlas, metadata, manifests and integrity tests |
| E — Renderer integration | Reuse world-relative camera projection, depth sorting, lighting, live-sky separation, fallback and existing optical pass | Standalone actual shader renders, not AI concept images |
| F — Native build | Regenerate embedded shaders for fullscreen, SURFACE and all supported native backend variants; build affected targets | Compiler logs, memory measurements, no stale shaders |
| G — Gameplay approval | Test matched position/view, translation, rotation, elevation, weather, options, performance and compatibility | Developer-approved in-game screenshots and acceptance checklist |
| H — Release | Review diff, archive exact source overlay and development assets, update README and change report | Reproducible release, no unrelated modifications |

### Reference reproduction commands (archived workflow)

From the Inferno overlay root, with Python, NumPy, SciPy, OpenCV and Pillow available offline:

```sh
python tools/inferno/refine_masks.py
# IMPORTANT: first use the locally corrected chunked-string generator,
# not the old initializer-emitting version in the archived ZIP.
python tools/inferno/generate_inferno.py
```

The reference standalone tests use Mesa EGL/GL and an unmodified extracted baseline platform:

```sh
HF_BASELINE_PLATFORM=/path/to/baseline/platform python validation/render_inferno_mesa.py
g++ -std=c++17 -fsyntax-only -Iplatform -I/path/to/baseline/platform validation/check_profile.cpp
```

`render_inferno_mesa.py` imports the full-sky compile harness `check_glsl_mesa.py`; adapt its asset decoder to the corrected format first. Mesa checks adapt Vulkan descriptor syntax to OpenGL and are not native Vulkan/SPIR-V or Metal builds. In the real repository, use the existing shader toolchain and build script names (historical examples: `Recompile-Shaders.bat`, then `Build-Hellforge.bat`). Inspect actual scripts rather than assuming they exist. Ensure recursive includes, all supported variants and generated GPU shader bundle are current. Rebuild C++ after header/loader changes. Do not distribute stale generated shaders.

## 13. Acceptance and regression test specification

### 13.1 Asset and mathematical tests (automated)

- Original source hash and native size preserved; approved visible opaque RGB matches exactly; intentional alpha feather only changes edge coverage. No layer IDs missing or unexpected; all crops inside atlas; matching colour and mask footprints. Validate padded mip isolation through the maximum sampled LOD.
- Recomposition at reference camera origin with neutralized runtime lighting matches the authored placement; compare approved foreground registration and source coordinates. Do not use bit-identity as a requirement for a graded runtime render versus the original concept.
- Camera projection remains finite and bounded; verify stable yaw/pitch/roll behavior where supported, 360° wrapping, horizontal and vertical translation, positive cylinder hit and source crop rejection. Test both internal mirrored seams and the full revolution. Same scene at same camera/clock/setting must be deterministic.
- Check distinct parallax response for near cliffs, mid monuments, far skyline and overhead objects. Use independent camera positions, not just a static screenshot. Confirm the scene does not shift with time when motion is disabled.
- Validate emission/coverage equivalence across ordinary and optical paths; zero additional architecture emission with Blackout or lights Off, under each quality tier. Verify nearer opaque geometry attenuates far emission. Haze scattering must not be recursively extracted into bloom.
- Fog Off and architectural haze Off remove the added haze. Distinct intensity levels should produce distinct outputs where the profile has atmospheric extinction; Lunar uses local effects only. The original baked atmosphere and profile horizon grade may remain.
- Disable/load-failure restores legacy scenery; test both colour and emission texture failures, unsupported settings and custom Auto recognition. Confirm correct atlas selection on each transferred sky.
- Verify original approved profiles and Mars stay unchanged when redesigning a different profile. Preserve asset hashes; compare deterministic matched renderer outputs across tiers and passes.

### 13.2 Reference validation evidence (historical, pre-chunk-fix archive)

The archived `validation/shader_test_results.txt` records successful Mesa fullscreen and SURFACE compilation, depth/emission/power/motion/haze/wrapping/fallback tests, C++17 header/resolver assertions, and 30 bit-identical existing-profile outputs (profiles 2–6 × quality 1–3 × visible and emission). Wrap comparisons use mean absolute error <0.0002 and max <0.03; recorded mean/max are approximately 1.99e-6/.00497 at 0/2π and 1.47e-6/.00461 at −π/π. These tolerances apply to the reference standalone normalized float output, not a universal gameplay screenshot comparison metric.

The harness renders 1120×630 using a synthetic red sky, a reference eye `(0,0,41)` and origin `(0,0,41)`; it also samples translation `(350,-250,71)`, yaw .65 radians, haze extremes, power states and time changes. Its emission comparison exercises the shared scenery function, not a full native optical pipeline. Re-run analogous checks after changes, including the actual compiled binary resource reconstruction. The archived tests do not prove native backend execution, launcher parity or GPU performance. The developer's subsequent full gameplay approval is separately recorded as reported acceptance; do not manufacture individual local measurements or logs.

### 13.3 Native build and gameplay checklist (mandatory for each future release)

Use accelerated rendering and a fixed known outdoor view, initially High detail, Abandoned power, emission On, haze On/Balanced, global Fog On, Optical Bloom On, Living Infrastructure On. Enable the existing sky prerequisites. Compare with the approved concept/mockup at the same intended view and map wall occlusion.

- [ ] Correct profile in Auto and manual modes; Off returns original backgrounds without affecting sky/weather.
- [ ] For Inferno regression, stock DOOM E3 SKY3 and DOOM II RSKY3 both work; unrecognized custom skies are not overridden by Auto.
- [ ] Architecture/monuments retain original source detail, correct visual size, horizon placement and orientation; no procedural downgrade.
- [ ] Near terrain, main structures, distant terrain/city and overhead elements have convincing independent parallax.
- [ ] Move left/right, forward/back, up/down where available; rotate full 360° and look up/down; no swimming, abrupt seams, disocclusion holes, stray sky edges or stretched apron.
- [ ] Native map occludes the scenery naturally; no new collisions, actors, native sectors or gameplay lighting changes.
- [ ] Compare Light/Balanced/Dense/Cinematic and Fog Off; far surfaces converge toward the atmosphere without washing out primary landmarks.
- [ ] Compare Operational/Abandoned/Emergency/Blackout and emission Off; glow remains localized; no bloom through opaque scenery.
- [ ] Low/Medium/High keep the recognizable approved composition and behave as documented; Density is either effective or clearly marked fixed for the profile.
- [ ] Motion Off freezes new scenery animation; existing sky/weather systems still follow their own controls.
- [ ] Weather, clouds, lightning, particles, eclipse, stars, sun/moon/Mars retain their established behavior and expected occlusion.
- [ ] Reflected and transferred sky rendering uses correct profile, projection, resource bindings and optical coverage.
- [ ] F4 changes, configuration persistence, save/reload, map restart and renderer shutdown/restart are stable.
- [ ] Clean native build passes on all targeted platforms, including chunked-string memory correction; shader bundle regenerated.
- [ ] Measure actual frame-time and memory costs, including worst-case multiple cached profiles; no unacceptable regression.
- [ ] Developer explicitly approves gameplay visual quality before redesigning the next profile.

## 14. Performance, quality budgets and release management

The reference Inferno atlas adds 46.13 MiB of decoded texture payload, with the existing architectural atlas consuming 42.625 MiB; their combined payload when both remain cached is about 88.76 MiB, excluding Mars, other textures and overhead. Measure actual peak GPU residency, CPU decompression/staging memory and compile memory. Do not multiply that cost by every future profile without a cache policy. Load only needed profiles, share texture sampler slots and bound total resident resources; consider safe eviction or packing only with lifecycle/transfer/reflection tests. No added fullscreen passes or mandatory additional GPU samplers in the reference. High has up to ten primary colour/emission plate evaluations and conditional halo samples; skip out-of-bounds crops and measure actual cost. Avoid per-frame CPU work and unbounded loops.

Before proposing a different atlas size, sampler count, cache architecture, number of layers or geometry path, benchmark against the approved baseline on representative hardware. Record resolutions, settings, average and percentile frame times, GPU/backend and map. Set a performance acceptance budget with the developer based on those measurements; no universal FPS threshold was established in the approved pilot. Visual quality should not be silently degraded to fit an arbitrary budget.

### Release deliverables

Each future implementation must contain:

- Scoped source overlay with repository-relative paths and before/after SHA-256 manifest. No entire unrelated source tree, WAD collection, dependency caches or proprietary reference downloads.
- Immutable approved artwork; authored depth/ID maps; refined masks; atlas manifests; reproducible compiler-safe generator; source and mask hashes.
- Standalone shader previews at matched view, translated/rotated view, haze extremes, emission-only/Blackout and all relevant quality tiers; actual game screenshots from acceptance when available.
- Build logs, automated results, memory measurements, compatibility checks and explicit limitations. Distinguish static/synthetic tests from real native/gameplay tests.
- Updated project README and dated change documentation using actual Pacific/Auckland time at implementation. Preserve local naming and build conventions. Include the exact files changed, prerequisites, rebuild instructions and rollback path.

No automated Git commit. Final diff review removes unused experiments and ensures no approved unrelated asset or system was changed. Use the developer's current tested branch as the baseline for the next profile, not an obsolete ZIP.

## 15. Reference artifact register and known limitations

The PRD was prepared by inspecting the following supplied artifacts. Exact baseline archive hashes were rechecked during preparation; the reference implementation is pre-Codex-fix.

| Artifact | SHA-256 |
|---|---|
| `HELLFORGE_Inferno_Ambient_Overlay.zip` | `44df068f392d5e56f1a14bd27d53c6789c859578db05e12568d4f06f8aa21031` |
| `platform(2).zip` | `34be1b75025a64c7330b5b1f7bd22f742836c24ccf3efe702f815eeda7723a02` |
| `linuxdoom-1.10(3).zip` | `8c05632e4b29fe8b7db3606e69c0318bf2ab54888d6f756fda327102aa23e70a` |
| `artwork/inferno_original.png` (hash in atlas manifest) | `61450353b4e007ee2ad138448d71302efcfb59b73c2688ba9e50e1ebd225cf88` |

Authoritative archive references:

- `README-INFERNO.md`, `source_manifest.json`, `artwork/layers.json`, `artwork/inferno_atlas_manifest.json` — implementation notes and exact asset metadata.
- `tools/inferno/refine_masks.py`, `tools/inferno/generate_inferno.py` — segmentation, reconstruction, baking and old embedding format. **Use the current locally corrected generator for production.**
- `platform/shaders/sky_inferno.glsl`, `inferno_art.generated.glsl`, `sky_dystopian.glsl`, `sky.frag` — exact archived rendering contract.
- `platform(2).zip:shaders/sky_depth.glsl` — existing bounded camera and cylindrical intersection helpers.
- `platform/gpu3d/draw.cpp`, `frame.cpp`, `internal.h`, `platform/scene3d/images.cpp`, `scene3d.h`, `settings_panel.cpp`, `dystopian_ambient.h` — integration, settings and resource ownership.
- `validation/check_glsl_mesa.py`, `render_inferno_mesa.py`, `check_profile.cpp`, `shader_test_results.txt` — archived standalone test harness and recorded results.
- `validation/inferno_balanced.png`, `inferno_translated.png`, `inferno_cinematic.png`, `inferno_haze_off.png`, `inferno_blackout.png`, `inferno_emission.png` — actual standalone render references, not in-game screenshots.
- Developer messages: full in-game design and tests approved; Codex migrated embedded bytes to chunked string literals and updated loader/generator. The exact corrected local code and measured post-fix compiler usage are not in the provided archive.

Known approved limitations: mirrored rather than unique 360-degree panorama; estimated inverse depth and discrete shells rather than true geometry; approximate hidden-surface reconstruction; baked haze and lighting; fixed density; no physical tentacle deformation; renderer-side sector illumination rather than native sector changes. These do not invalidate the approved result. Treat full 360-degree unique art, fully separated neutral albedo, actual renderer-only geometry and physical animation as optional enhancements subject to separate approval.

---

## 16. Codex execution contract — copy into every new background task

> Work exclusively against the current locally tested HELLFORGE source. Read this PRD and the current approved Inferno implementation before changing code. Use the supplied approved HD artwork itself, not a simplified recreation. Preserve source coordinates and visible opaque pixel detail; construct independent refined depth plates with sufficient hidden-surface coverage, aligned premultiplied colour/emission atlases and explicit world-relative projection. Preserve the existing sky, weather, celestial, map depth, native gameplay and unaffected profiles. Use the locally corrected chunked-string embedded asset format for both generator and loader; do not reintroduce per-byte initializer arrays. Keep settings, resource ownership and optical paths consistent. Recompile all required shader variants, build the actual application, validate the asset round trip and inspect real gameplay. Deliver a minimal reproducible source overlay and measured validation report. Do not declare visual equivalence or a native build/test passed without evidence. Do not proceed to the next environment until the developer approves this one in-game.

**Definition of done:** the new background is accepted when its actual game view preserves the approved artwork's detail and composition, maintains stable independent depth across camera movement, integrates atmosphere/emission without compromising existing systems, builds reliably with the corrected binary embedding, and passes the documented regression and developer approval gates.
