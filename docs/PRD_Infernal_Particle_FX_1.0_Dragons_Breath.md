# HELLFORGE — Infernal Particle FX 1.0
## Dragon's Breath Evolution / Fluid Ammunition 2.0 corrective patch

**Date:** 2026-12-04 NZDT
**Base:** latest supplied platform and linuxdoom-1.10 archives with Fluid Ammunition 2.0: Dragon's Breath applied. The 526 archive entries (overlay precedence: native source, platform source, Fluid Ammunition patch) matched the inspection tree byte-for-byte before modification. Apply this ZIP to a repository that already has Fluid Ammunition 2.0.

## Approved objectives
Replace the original cartoon-like Hellfire flame masks with a reusable, layered cinematic effect. Retain the existing optional ammunition, status, and save architecture. Fix the unused SH12W0 dependency. Change the fictional Super Shotgun Hellfire attack to five native-style short-range game-space traces.

## 1. Corrective fixes
- `doomfluid::hellfireRequiredAssets` and `hellfireAssetsPresent` define the required SSG artwork. SH12W0 is not required because `Weapons::baseLayers` skips its age-41 body layer; the split-barrel I0 layer remains. A missing real required frame still fails availability. The PK3/IWAD itself was not supplied for verification.
- `FA_HELLFIRE_PELLETS=5`, `FA_HELLFIRE_RANGE=96`. `P_HellfirePellets` uses the same angular and slope variation arithmetic as the ordinary DOOM SSG, but uses multiplication instead of undefined signed left shifts. The actual game attack delegates to P_LineAttack through the native Hellfire callback. Range is horizontal map distance; 32 map units per approximate metre is an explicit presentation convention, not an engine-defined physical conversion. No additional physical projectile actors or changes to ordinary buckshot.
- The previously approved fantasy thermal damage policy (base 100 per unique target before native susceptibility/protection, one application per victim per discharge) is unchanged. The unique-hit table grows from four to five so the fifth trace can affect a distinct target. Repeated hits on the same actor remain deduplicated; the patch does not multiply thermal damage by pellet count or switch to ordinary pellet damage. The new spread consumes native random draws only for actual Hellfire discharges; the cosmetic renderer consumes none.
- Hellfire reserve, two-shell consumption, reload, blindness, charring, burn, FA02 and DR02 data layouts remain unchanged. The shot slope and height are exposed to the renderer synchronously on the muzzle callback; visual origin is nominal and does not track a separate animated barrel transform or peek offset.

## 2. Reusable cosmetic simulation
`platform/infernal_fx.h` implements a separate fixed-capacity visual pool, layer profiles, staged emitters, deterministic hash RNG, lifetime curves, a reusable fire palette, drag, buoyancy and coherent flow variation. It has no native gameplay calls. The `platform/scene3d/infernal_fx.inc` adapter binds it to the native muzzle and thermal-status notifications, tick, scene and level lifecycle.

Layers: ignition flash, direction-aligned core, expanding main flames, embers, surface flame, non-emissive smoke, and rain/water steam. The primary emission occurs at the discharge and over the following two simulation ticks. Core streaks use projected velocity alignment; clouds use continuously varying rotation, color, size, density and opacity. Existing monster burn notifications emit new soft clouds rather than legacy pixel masks in cinematic mode. Only Hellfire is migrated; the existing other creature and environmental effects are not changed.

| Preset | Core | Main flames | Embers | Smoke (100% density) | Ignition | Capacity | Moving traces/tic | Additional FX lights |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Low | 8 | 20 | 12 | 6 | 1 | 128 | 64 | 1 |
| High | 16 | 40 | 24 | 12 | 1 | 256 | 128 | 2 |
| Ultra | 24 | 64 | 40 | 20 | 1 | 384 | 192 | 3 |

Counts are nominal at 100% configured flame and smoke density before capacity clipping. Default smoke density is 65%, so default High emits fewer smoke records than the table. Four simultaneous staged emitters max; six new surface contacts per tick, each with up to two secondary particles. On pressure the same pool may evict old vapor/surface particles to leave room for new ignition/core. It cannot evict legacy impact particles. Untraced displacement is accumulated and applied only after a bounded sweep; no unchecked teleporting. Simulation step is 35 Hz; rendering interpolates previous/current positions and age. No particle save serialization: map serial changes or level-time rewind clear visual state. Classic restores prior pixel fire.

## 3. Atlas and compositing
`platform/infernal_fx_atlas.h` generates a deterministic 512x512 RG8 atlas: 4x4 tiles, 128x128 each, eight fire and eight vapor frames, two-pixel padded edges. Four-octave noise/domain warping gives soft, irregular density structure. CPU and base GPU image each have 524,288 bytes of texels, excluding allocator/driver overhead. Generation is cached; GPU image follows existing image lifecycle. The included PNG is an actual grayscale coverage preview from the generator, not an in-game screenshot.

One textured quad per particle per batch, with back-to-front sorting of the new shared alpha batch. Alpha blends main flames and dark vapor; additive blends ignition/core/embers and controlled flame overlay. Existing DECAL shader reads coverage from green channel. A decal-only mode uses existing vSun tile offset and vStatic normalized blend weight to interpolate adjacent frames with linear filtering, avoiding new vertex layout or shader resources. Non-infernal DECAL paths unchanged. `infernalEmissionVertices` uses the same atlas material with depth-tested, additive HDR extraction in existing Bloom and Optical Glow passes. No extra full-screen pass, targets, or vertex attributes. Smoke/steam never enter the optical emission batch. The new particle alpha ordering is local to this atlas, not a global transparency-sort rewrite. Real GPU overdraw and optical appearance require profiling.

## 4. Surface, lighting and heat
The adapter sweeps current position through native sector boundaries, checking floor/ceiling, two-sided openings, and blocking lines, capped at 12 crossings and 256 line checks per trace. If SOLID is active it uses SV_Trace instead of original map walls so excavated geometry remains authoritative. A confirmed cosmetic contact reflects/attenuates movement and emits bounded surface fire and smoke/steam. Wetness uses outdoor rainfall and liquid-floor metadata. Collision center sweeps and depth testing do not perform exact volumetric particle surface intersection. The effects do not add gameplay damage, oil ignition or other native side effects. Actor contact appearance is driven by the native existing thermal status, not inferred from visual particle collision.

Existing muzzle pulse retained. Cinematic status-only lights are replaced by up to 1/2/3 spatially separated hot particle centers using the global light budget. Heat haze reuses the existing heat mask and adds up to four radial heat regions (High/Ultra), disabled on Low. Surface effects and heat masks are cosmetic. Existing rain cooling toggle governs steam. No depth-texture soft-particle intersection, physical fluid dynamics, raymarched volume, or true three-dimensional flame simulation.

## 5. Persistent F4 controls
Fluid Weapons > Infernal Particle FX. Eight new keys:
- `infernal_fx` 1: cinematic vs Classic.
- `infernal_quality` 1: Low/High/Ultra (0/1/2).
- `infernal_density` 100 (0–150%).
- `infernal_turbulence` 70 (0–100%).
- `infernal_smoke` 65 (0–100%).
- `infernal_emission` 75 (0–100%): optical and local particle-light gain.
- `infernal_surface` 1: secondary surface effects.
- `infernal_heat` 1: localized heat distortion, requires existing global heat-haze option; Low does not emit new masks.
Existing Hellfire particles/illumination master and `hellfire_steam` remain authoritative. No additional gameplay options, actor structure changes, or save footer revisions.

## 6. Build and validation
Regenerate embedded shaders (DECAL/shadow and all generated variants) using the repository's existing shader-build process, then perform a clean native rebuild. Run `python tests/validate_infernal_fx.py` (GCC/Clang optionally `--ubsan`; Linux/Mesa optionally `--mesa`). This runner invokes the existing Fluid Ammunition 2.0 validation script, so the preceding patch's tests must remain installed.

Focused tests pass: deterministic padded density atlas, age/color/opacity and non-emissive vapor, staged budgets and stress expiry, wet collision response, real renderer adapter using native layouts and stub services, portal/floor/ceiling/invisible line/SOLID trace adapter, alpha/additive/optical geometry, light/heat caps, map reset, Classic fallback, five native game-space traces and five unique victims, asset gate without W0 and both SSG animation paths, 11 native syntax units, six previous executable fixtures, five Abyssal creature paths, loot, weather and night policy. Mesa compiles eight adapted shader configurations and executes actual DECAL frame interpolation at five phases plus unchanged Classic opacity. See validation log for full output.

**Blockers:** SDL3 SDK, complete root build and generated GPU shaders, external artwork headers, actual Fluid Weapons PK3 and IWAD unavailable. Full native renderer/GPU pipeline build, actual sprite archive availability, gameplay, exact SOLID mesh interaction, hardware overdraw and visual quality remain unverified. The new atlas PNG is not a gameplay screenshot. No claim of measured FPS improvement.

## 7. Native acceptance checklist
1. Enable Fluid Weapons with the real PK3, Fluid Ammunition and Hellfire; start a commercial WAD map. Verify Hellfire is selectable with W0 absent, and collect reserve via backpack or box bonus.
2. Switch both directions, verify orange HUD and casing animation, check Slug and conventional SSG remain unchanged.
3. Fire at targets on both sides of the 96-unit horizontal game-space cutoff and observe five spread traces; verify existing thermal damage/refresh and fifth distinct target. Confirm no through-wall hits or new gameplay surface damage.
4. Inspect muzzle ignition, continuous fire body, expanding/smoldering particles and dark smoke. Inspect walls/floors/ceilings, rain steam and SOLID excavated geometry.
5. Toggle Low/High/Ultra, smoke/density/turbulence/emission, secondary fire, heat and Classic. Check Bloom and Optical Glow independently and together. Validate MSAA/backend pipeline recreation, weapon foreground occlusion, non-emissive smoke, and shader cache rebuild.
6. Fire repeatedly in a large SOLID map and profile frame time/transparent overdraw. Verify ordinary impacts, blood, Abyssal effects, DROPITEMS and Thermal Plasma remain available. Save/load or restart, ensure no stale emitters or duplicate thermal status.

Commit: `Add cinematic Infernal FX and fix Hellfire SSG assets and pellet range`

## 8. Input SHA-256

- `linuxdoom-1.10.zip`: `98122adecf1f777e8201bdf60dd75184a514e207ba827f6897eebc7a1f84c666`
- `platform.zip`: `348ce71e1f29dbf35f0da3cd52446dd9f8d21829ff706c0a5504952897d2f9d1`
- `HELLFORGE_Fluid_Ammunition_2.0_Dragons_Breath_2026-12-04_NZDT.zip`: `b7a944c6eb5ed7cdd1b988c3a4d95493ad324d22ce1fb0106f9dc21c614037ba`
