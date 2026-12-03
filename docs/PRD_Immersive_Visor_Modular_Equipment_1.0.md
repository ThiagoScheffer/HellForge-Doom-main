# HELLFORGE — Immersive Visor & Modular Equipment 1.0

**Milestone:** Environmental glass, stored PVISA0 equipment and tactical vision.
**Baseline:** the two latest user-uploaded source archives, `linuxdoom-1.10.zip` and `platform.zip`. No previous production patch has been reapplied. Documentation context: the repository's root master README.md only.
**Patch timestamp:** 2026-12-03 22:03:22 NZDT (Pacific/Auckland).
**Release status:** source patch; focused tests passed, native SDL3 build and IWAD playtest pending.

## Scope and expected behavior

Two opt-in masters, independent cosmetic and gameplay controls. Normal pickups remain vanilla unless the accelerated DOOM visor and stored equipment are both enabled in a supported single-player session. No changes to player/actor structure size, weapon damage, collision, RNG or lighting bake identities.

### Glass presentation
- Use the existing chromatic aberration strength and settings; when visor reuse is on, constrain its coverage to a maximum of 35%. It does not turn on a disabled CA effect. Disabling visor CA reuse leaves the existing non-visor CA policy intact.
- Radial curvature has an aspect-compensated central dead zone (`r² <= .16`), maximum coefficient .04 and default slider .25. Glass strength .35 produces peripheral shading and a narrow reflected edge.
- Existing presentation pass transforms the scene and corresponding optical signals. When enabled, the HUD atlas and crosshair are drawn after the presentation pass using swapchain-format pipelines, preserving sharp counters and existing camera-kick crosshair compensation. No extra fullscreen render target or render pass. Existing weapon sprites remain part of the scene image. Glass does not affect the central aiming geometry; small peripheral distortions of weapon sprites are possible.
- A separate fatal-contact callback occurs after confirmed health loss, before death presentation. Requires local-player shotgun/SSG pellet or slug contact, biological count-kill target, and actor-center horizontal distance <=128 world units. No new damage, injury, RNG or particles. One contamination addition per nonzero discharge identity; fallback deduplicates per tic. Bounded peripheral stains clear over roughly 9 seconds at maximum amount, faster in ordinary water rain.
- Water streak state uses the existing outdoor rain exposure query and accumulates at 35 Hz. Default indoor drying time 4 seconds (1–10 adjustable). Blood Hell haze provides a separate restrained crimson moisture input using the outdoor wetness factor; this is a themed approximation, not individual droplet collision. Water rain accelerates removal of existing crimson film and contamination. Procedural streaks use stable glass coordinates and downward flow. No separate wind-driven visor streak direction in 1.0.
- The master disables glass and clears film; level reset clears film. Cosmetic state is not serialized. Menus/automap/director/photo and unsupported views suppress the effect.

### Native inventory
`p_inventory.h` declares stable IDs, state, accessors, input, lifecycle and serialization. `p_inventory.inc` is included by existing `p_user.c`, avoiding new native translation-unit build registration. `p_inventory_scan.inc` is included by existing `p_map.c`. New equipment can add a registry definition and effect handler; changing the saved record count requires a format-version/migration update. This is a fixed-size first-version equipment registry, not a general RPG inventory UI.

| Rule | Implementation |
|---|---|
| First PVISA0 | MK-I, 4200 tics (120 seconds), initially inactive |
| Second PVISA0 | MK-II, adds 4200 tics, selects mode 2 |
| Later pickups | Recharge 4200 tics, cap 8400 tics (240 seconds) |
| Full MK-II | A further pickup remains uncollected |
| Activate | V by default, non-repeating keydown dispatched to native tick |
| Select MK-II mode | B by default, toggles amplification vs scan/spectral |
| Consumption | One tic per eligible active simulation tick |
| Depletion | Automatic shutdown; upgrade retained |
| Disabling masters | Suspend effects and consumption without losing inventory |
| Level transition | Retain inventory; reset on reborn/new game |
| Save/load | Preserve level, active flag, mode and energy |
| Unsupported sessions | Classic immediate-use PVISA0; conversion disabled in multiplayer/LAN/deathmatch/demos/arcade, non-DOOM and software renderer |

Invulnerability has vision priority; active equipment still consumes energy during otherwise eligible ticks. Menus, pause, automap, photo input gating and focus loss prevent consumption and activation. Keyboard choices are restricted to unused nonreserved letter keys; conflicts with peek/plasma and native movement/fire/use bindings are not consumed by equipment. V/B may need rebinding if already assigned. No selector/menu for future additional equipment yet.

### Live vision and scanner
- Auto uses adaptive albedo-based low-light lift only under supported Enhanced illumination (`bakedLights && emissive`). Otherwise it uses native infrared colormap 1. Adaptive explicitly enables the live lift; Classic explicitly selects the colormap. Invulnerability retains precedence. No lighting-model switch, additional light source or rebake. The live lift approximates the desired Enhanced visibility; it is not a bit-for-bit recreation of the Enhanced global lighting model.
- MK-II selected mode 2 optionally applies spectral rendering. Existing semantic blood/wound data and living non-fuzz monster sprite/voxel flags drive violet biological marks and restrained cyan actor relief. Blood floor/wall marks and biological footprints are tagged; acid and non-blood footprints are excluded. No red-pixel detection, no new optical-emission source. Ordinary red geometry and lamps are not spectral targets. The effect is stylized fictional multispectral technology, not physical UV imaging. Existing palette/retro restrictions still apply. Airborne particles, every corpse rendering variant and every custom actor are not separately classified in this first version.
- Scanner is independent of the spectral-color option, provided selected MK-II mode 2 is active. It samples current native health and spawn health; stock species labels, fallback MONSTER. It uses a 1024-unit pitch-aware geometry ray with native blockmap intercepts, rejects closed portals and masked midtextures, and clips against SOLID visibility when active. Concealed/fuzz actors, dead actors and unsupported actor classes are not acquired. It never changes native aiming globals or actor state; traversal does use normal engine scratch/validcount and SOLID ray caches. SOLID trace outputs are null (its hit-output contract requires six floats, not three). No actor pointer retained in the HUD snapshot. Query refreshes on a simulation tic or changed aim/position, rather than a fixed 10 Hz, to reduce stale readouts. It is not an exact per-pixel occlusion test; translucent/cutout surfaces can conservatively hide a target, and dense fog/sprite-silhouette visibility is approximate. Actual SOLID performance and map visibility need native validation.
- Compact equipment status panel inside the view, remaining time and charge bar. Scanner top center by default (below FPS region), or above-ammo placement. Uses existing HUD glyph/atlas, honors speedrun-only HUD and menus. Layout overlap across unusual viewport sizes and HUD configurations still needs native checks.

## Settings (`graphics.cfg`)

F4 → HUD → Immersive Visor:

`visor_enabled=0`, `visor_curve=1`, `visor_curvature=.25`, `visor_chromatic=1`, `visor_glass=1`, `visor_glass_strength=.35`, `visor_blood=1`, `visor_blood_strength=.6`, `visor_rain=1`, `visor_rain_strength=.6`, `visor_drying=4`.

F4 → Mods → Equipment:

`equipment_inventory=0`, `equipment_mode=0` (Auto, Adaptive=1, Classic=2), `equipment_spectral=1`, `equipment_scanner=1`, `equipment_scanner_position=0` (top center; above ammo=1), `equipment_key=25` (V), `equipment_mode_key=5` (B). Both masters opt-in. Existing CA controls remain authoritative. All 18 new settings use the existing option registry. The external launcher schema/root build was not supplied and is not modified.

## Save format and compatibility

New EOF footer `EQ01`: 4 byte magic, 1 byte version=1, 2 byte little-endian payload length, fixed records with stable ID, level, active flag, mode and 16-bit little-endian energy. Current one-item/four-player footer is 31 bytes. Written after Fluid Plasma and read first, with save capacity updated. Older saves without this footer start with empty equipment; supported malformed/truncated footer records reset to empty. Native `player_t`, `mobj_t`, vanilla archive layouts are unchanged. This is not a claim that older executables can load newer saves or that end-to-end save migration has been playtested. Save/restore tests exercise the production inventory serializer itself.

## Source layout and GPU ABI

- `linuxdoom-1.10`: new registry/serialization/scan includes; native input event, pickup conversion, confirmed fatal presentation callback, tick, load/save and reborn hooks.
- `platform`: settings registry/layout/key validation, SDL input, scene/frame preparation, existing blood/sprite/voxel classifications, presentation shader, world shader, pipeline lifecycle, shared camera layout and pure visor policy.
- Camera uniform grows **432 → 448 bytes**. Present uniform grows **112 → 144 bytes**. All shader variants MUST be regenerated together, including Metal/Vulkan and world/sky variants. No new external textures, art or generated assets. New `visor.glsl` must be available to the existing include-expanding shader build.
- Root tests from the previous approved optical/atmospheric/eclipse patches are included with updated uniform allocations; those root files were not in the latest source archives. The previous test copies are the approved patch versions, not presumed newer local edits. Review local test changes before overwriting if you modified them independently.

## Validation performed

Command: `python tests/validate_visor_equipment.py --mesa`

- 8,495 native inventory checks (real implementation, stubbed input/session environment); 1,192 visor policy checks; UBSan enabled, passed.
- Native scanner callback fixture: visible actor, dead/invisible actor, wrong mode, pitch rejection, one-sided wall, open/closed portal, masked midtexture, SOLID cutoff; passed. Uses synthetic intercepts and stubbed SOLID, not a real map.
- Syntax checks: p_user, p_inter, g_game, p_map, r_main, d_main. Standalone native checks for r_main/d_main use pre-included existing platform declarations/standard headers. Camera header ABI static assertion 448 bytes, passed.
- Mesa OpenGL adapted GLSL: 8 optical variants, 18 world/sky/glass/mist variants, world vertex normal/REFLECT and eclipse rendering variants via prior regression harness. Previous optical, atmosphere and eclipse rendering assertions passed. New actual present shader offscreen tests passed: clean master parity, center stability, curvature, edge shading, water/crimson tracks, peripheral contamination, disabled baseline. Spectral world shader compiled; full world-material spectral appearance not rendered/verified in an IWAD.
- Mesa adaptation strips Vulkan descriptor set qualifiers, expands includes and renames a pre-existing reserved identifier in memory. This is not a native SDL3 GPU pipeline/Metal/SPIR-V test.

## Native acceptance checklist (pending)

1. Regenerate all shaders and build the complete native target in VS Code. Verify shader include dependency tracking, SDL3 pipeline creation and native link.
2. Toggle visor and each sub-option, compare clean/off, different aspect ratios, classic and modern HUD, CA and camera kick crosshair, screenshot capture. Check menus and pause. Enable rain in an exposed sector then move indoors; confirm runoff fades in approximately configured time. Test a nearby eligible fatal shotgun contact and a distant/nonfatal contact.
3. Enable stored equipment: pick up two PVISA0 items, verify upgrade and charge, toggle V, switch B, empty charge and recharge. Test pause/focus/menu, level transition, death/reborn and both old/new saves. Verify default disabled and unsupported sessions retain classic pickups.
4. Compare Auto under all three illumination models, Adaptive and Classic; verify invulnerability priority. Test actual spectral blood vs red wall/LED/acid, visible sprites/voxels, and concealment by doors/walls, masked texture and SOLID. Check scanner health, death and HUD placement. Profile large SOLID maps.

**Blockers/limitations:** root build configuration, generated shader binaries, SDL3 SDK and IWAD unavailable in the supplied environment. C++ renderer and SDL event integration not compiled natively; runtime GPU resource validity, visual quality, save migration in the executable and performance remain unverified. No production stability claim. The implementation uses conservative geometry acquisition, an approximate live light lift, procedural visor film, and an extensible but single-item v1 registry. Native playtest is the release gate.

**Commit:** `Add immersive visor and upgradeable stored equipment`
