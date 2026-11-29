# Storm & Environmental Immersion 3.0

## Rendering changes

| Milestone | Behavior |
| --- | --- |
| M1 · Layered sky lightning | A 14-tic envelope drives a world-anchored, seven-segment bolt with tapered forks. Close, medium and distant events use separate mountain depths where the sky has separated layers. Other skies keep bolts behind the skyline. The diffuse flash curve, reduced-flash cap, and distance-based thunder scheduler retain their original rules. |
| M2 · Crown strikes | Inferno and Blood Hell strikes descend to the highest connected covered texel on original TRE1 or TRE2 artwork. The renderer shares sprite floor fitting and applies the billboard offset at contact. A bounded extension of the existing virtual sky plane keeps the descent visible in low outdoor sectors. At contact, sparks begin at the crown and a narrower discharge travels down the trunk. Successful contact can replace the pending thunder with a close recording and can ignite the tree. |
| M3 · Pixel fire | The reusable `pixel_surface_fx.h` rules classify covered palette texels for scorch, warmth and embers. The render-thread image cache retains the original coverage, offsets and normals. Each tree artwork uses up to nine shared stage/frame variants. A separate additive layer uses ember coordinates from the same variant. Flames, motes and smoke use the existing particle paths. Ignition remains 20%, the fire lasts 24 seconds, and the limits remain four active fires and 64 charcoal records per level. |
| M4 · Environmental light | Exposed world and sprite materials receive the existing storm pulse through their lighting pass. A close event selects up to two window or entrance sources, and a tree strike can add one crown light. Openings are revalidated as doors and panes change. Intact glass transmits a reduced pulse. The same occluded lights feed the world, sprites, glass and wet-surface highlights. |
| M5 · Dynamic wind | Classic preserves existing wind. Dynamic and Aggressive vary speed and direction during active rainy storms. Rain streaks use a bounded displacement estimate with interpolated velocity and retain fixed landing positions. Wetness baking still reads the stable map heading. |

Storms start Off. The existing F4 graphics configuration persists these additions.

| F4 control | Default |
| --- | --- |
| Layered mountain lightning | On |
| Environmental lightning illumination | On |
| Enhanced burning wood | On |
| Storm wind | Dynamic |

## Integration and limits

The camera layout stays shared across passes. The sky decodes depth alongside the existing episode and branch seed. World materials read the signed flash pulse, while the sky reads its magnitude. This keeps environmental lighting independent of sky flashes with the existing feature flag word at capacity.

Open entrances are selected from nearby two-sided lines even when weather penetration is disabled. Detected windows use the existing pane geometry query. Local sources keep their positions and radii for the event and enter the existing blocker and light-mask pipeline after higher-priority lights. The static lighting and wetness bake inputs remain independent of the transient storm state.

Tree strikes require stock, non-rotating Doom sprite artwork with a connected crown. Unsupported replacement art and voxel models skip crown targeting. The sky column extension is limited to the selected sky sector and still uses world depth. Generated fire variants are capped at 18 with a 2 MiB combined CPU and base-texture payload budget. GPU allocator alignment and overhead are outside that payload figure.

## Verification

- Regenerated the Vulkan SPIR-V and Metal shader sources with the repository shader compiler workflow. An existing scratch file blocked the batch run, so the same compiler script ran in a fresh workspace build directory. The published header matched the generated file.
- Built the Windows Release engine and ran the focused storm rule executable. Assertions cover the bolt envelope, unchanged diffuse flash and thunder behavior, stable seeds, crown detection, descent/contact order, fire stages, and wind modes.
- Windows/Vulkan captures used the local Ultimate Doom IWAD. E1M9 showed a reduced flash on the wet courtyard with baked and dynamic lighting. E3M1 captures covered dry Inferno and the forced Blood Hell graphics profile with original TRE1 and TRE2 artwork in view.
- An E1M1 capture at `(1290, -3312)` looked east through an intact window with rain penetration disabled and baked lights off. The renderer detected six panes. At the close-flash peak, the sampled sill's mean RGB increased by about two values per channel on the 8-bit image scale. The sampled interior upright held steady.
- In that 640×400 Vulkan run, `-profileallframes` reported median CPU scene preparation of 5.308 ms before the flash (29 frames, tics 922–940) and 5.191 ms during it (16 frames, tics 951–958). This single run describes the sampled scene, with no performance baseline or GPU timing.

Remaining visual checks include the full ignition-to-charcoal sequence, native Doom II Blood Hell maps, broken-window and sealed-room comparisons, and cloud/bolt occlusion from multiple angles. Metal runtime and isolated GPU frame cost remain unmeasured.

## Files

- Added `duct-tape-doom-main/platform/pixel_surface_fx.h` and this change note.
- Updated `README.md` and `duct-tape-doom-main/tests/storm_rules_test.cpp`.
- Updated `duct-tape-doom-main/platform/` files `storm_rules.h`, `storm_atmosphere.h`, `lightning_interactions.h`, `scene3d.h`, `settings_panel.cpp`, and generated `gpu_shaders.h`.
- Updated `duct-tape-doom-main/platform/scene3d/` files `weather.cpp`, `geometry.cpp`, `images.cpp`, `internal.h`, `scene.cpp`, and `windows.cpp`.
- Updated `duct-tape-doom-main/platform/shaders/` files `sky.frag`, `sky_storm.glsl`, and `world.frag`.
