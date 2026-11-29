# Reactive Decorations 1.0

Enable **F4 → World detail → Decorations → Reactive Decorations**. The master defaults to Off. Organic decorations and light fixtures default to On. Light fixtures also require Shootable lights. Turning an option off stops new damage in that category. Existing damage lasts for the current level session. Level setup, including savegame load, restores the original presentation.

Direct single-player gunfire can damage the opaque body or lamp-head pixels of the supported stock sprites. Each qualifying pellet can apply its native damage value to a separate cosmetic integrity counter. A bounded blockmap lookup runs after the native trace and clips candidates to its resolved endpoint. Actor flags, collision, health, native animation, gameplay RNG, and savegame records retain their original behavior.

## Artwork and presentation

| Stock artwork | Doom types | Cosmetic integrity | Destroyed presentation |
| --- | --- | ---: | --- |
| GOR1 A–C | MT_MISC51, MT_MISC60 | 35 | Frame A. Pass-through bodies retain the chain and a small remnant. Solid bodies retain a darkened silhouette. |
| GOR4 A | MT_MISC54, MT_MISC57 | 25 | Frame A. Pass-through bodies retain the chain and a small remnant. Solid bodies retain a darkened silhouette. |
| POL1 A | MT_MISC74 | 45 | Darkened body with the full stake and blocking silhouette. |
| COLU A | MT_MISC31, thing 2028 | 20 | Standing fixture with a dark lens and environmental lighting. |
| TLMP A–D | MT_MISC29, thing 85 | 25 | Extinguished frame A with the original post and base. |
| TLP2 A–D | MT_MISC30, thing 86 | 25 | Extinguished frame A with the original post and base. |

Damaged artwork is shared across actors. Hanging bodies briefly sway on impact, and destroyed bodies stop generating ordinary body drips and attached scavengers. Organic destruction requests four to six pieces from the existing physical giblet system. Blood, recognizable pieces, fragment capacity and contact deposits follow its existing settings and admission rules.

Lamp failure reuses the existing debris sparks, electrical sound and temporary flash. Each emitter is switched off individually for dynamic lights and fog. Baked source indices stay stable, and the existing regional worker updates wall, floor and static sprite lighting even when Moving Sector Relight is Off. It also applies the existing ambient lamp-loss calculation where appropriate. Full bakes cache the nominal map, then queue removal again. Grid and bounce calculations that include broken lamps bypass persistent caching. Some precomputed indirect illumination or baked decoration shadows can remain. Destruction does not schedule a map-wide bounce rebuild.

## Verified source fingerprints

The original local Doom II IWAD (`test-references/DOOM2.WAD`, MD5 `30e3c2d0350b67bfbf47271970b74b2f`) supplied the sprite data. The local Doom and Ultimate Doom IWADs have matching organic patches and COLUA0. Values below are FNV-1a over the raw WAD patch. Lamp offsets are listed as left, top.

| Patches in frame order | Raw patch fingerprints | Lamp dimensions and offsets |
| --- | --- | --- |
| GOR1A0, GOR1B0, GOR1C0 | `06854e3c`, `7d88d796`, `1d9c4818` | |
| GOR4A0 | `c7552c58` | |
| POL1A0 | `6cd3eac9` | |
| COLUA0 | `3926b4b6` | 23 × 48, 9 and 43 |
| TLMPA0, TLMPB0, TLMPC0, TLMPD0 | `9645015d`, `a41e6c85`, `9edd89b5`, `e5e2d64c` | 23 × 80, 11 and 77 |
| TLP2A0, TLP2B0, TLP2C0, TLP2D0 | `e024b115`, `c118fee2`, `e628e9c1`, `c279ae19` | 21 × 60, 10 and 57 |

The feature requires a matching actor type and verified artwork for every native frame. Replacement art with a different fingerprint, rotating sprites, families supplied by the loaded voxel pack, other decoration types, projectile and explosion damage, multiplayer, demos, and classic software rendering use their existing behavior.

## Limits and verification

The level keeps up to 512 impacted actors and the renderer shares up to 24 generated variants. Each trace keeps its nearest eight candidates. Up to eight destruction bursts per tic can emit effects. Additional destructions still change the sprite and remove lamp illumination. Physical fragments retain the existing 64-piece maximum, with 24 resting, eight attached and 12 per burst. Lamp sparks and flashes use the existing debris and light containers and share the single regional relight worker.

Milestones 1–8 are implemented in source. Review was static. Compilation, automated tests, shader compilation, game execution and runtime validation were intentionally deferred.

### Files

- Created `duct-tape-doom-main/platform/reactive_decoration_rules.h`, `duct-tape-doom-main/platform/scene3d/reactive_decorations.cpp`, and this report.
- Modified `duct-tape-doom-main/CMakeLists.txt`, `linuxdoom-1.10/p_local.h`, and `linuxdoom-1.10/p_map.c`.
- Modified `platform/scene3d.h`, `platform/settings_panel.cpp`, `platform/settings_layout.h`, and `launcher/settings-schema.xml`.
- Modified `platform/scene3d/` files `internal.h`, `scene.cpp`, `decoration_ambience.cpp`, `geometry.cpp`, `images.cpp`, `voxels.cpp`, `blood.cpp`, `spray.cpp`, `shot_lights.cpp`, `lights.cpp`, `bake_lights.cpp`, `relight.cpp`, `thing_light.cpp`, and `bake_indirect.cpp`.

