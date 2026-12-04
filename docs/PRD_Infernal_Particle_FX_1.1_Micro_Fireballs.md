# Infernal Particle FX 1.1 — Hellfire Micro-Fireballs

## Scope and baseline
Apply to the repository containing Infernal Particle FX 1.0. Baseline reconstructed from the latest uploaded linuxdoom-1.10.zip and platform.zip, with Fluid Ammunition 2.0 and Infernal Particle FX 1.0 overlays. Local edits made after that patch are not available. Back up any local changes before replacing files.

## Approved game parameters
- `FA_HELLFIRE_PELLETS = 5`, `FA_HELLFIRE_RANGE = 192` in `p_ammunition.h`.
- `trace(actor,angle,FA_HELLFIRE_RANGE*FRACUNIT,slope+spreadY*32,200);` in `p_hellfire_pellets.h`.
- 192 horizontal game units are about six metres under the previous 32-unit/metre convention, not a real-world scale. 200 is the base game damage passed to the existing Hellfire policy; susceptibility and one application per distinct victim remain in effect. Burn damage, blindness, ammo cost, native random draws and FA02 format unchanged. Cosmetic recoil metric unchanged.

## Visual design
The existing hitscan remains authoritative and immediate. Native `P_LineAttack` records bounded start/end segments using its completed trace fraction and existing sky limit; `p_pspr.c` exposes a temporary five-segment snapshot to the synchronous muzzle callback. No new projectile actors, extra damage, RNG draws or save metadata. The renderer copies values, not actor pointers. New `infernal_microfire.h` animates a maximum of 20 visual cores, with finite lifetimes and swept cosmetic collision checks. It uses the native trace endpoints, and may stop earlier at changed or stricter cosmetic geometry. Degenerate segments are skipped, so five traces do not always mean five visible separated sprites. Trail and terminal effects are allocated in the existing capped Infernal pool. The MANFA0/MANFB0 alpha silhouettes are tinted in the existing effect pipeline, not full original palette-color renders; missing artwork falls back to the existing procedural atlas. Hot cores contribute to existing selective emission, shared light budget and trail-driven heat regions. No new shaders, GPU pipelines, texture assets or render passes.

## F4
Fluid Weapons → Infernal Particle FX → Hellfire discharge style (`infernal_style`): Classic (0), Cinematic (1), Fireballs (2), Hybrid (3, default). The existing enhanced-particle checkbox remains authoritative; off restores Classic. Classic retains the existing pixel particle and thermal light/heat paths. Fireballs displays the micro-cores with small trails and terminal effects; Hybrid additionally emits the 1.0 cinematic plume. Existing actor thermal visuals remain active in both. No dedicated projectile physics or delayed hit timing.

## Validation
`python tests/validate_infernal_fx.py --ubsan --mesa` passed in this container. Includes the updated actual pellet helper, micro-fireball playback/capacity/expiry, dynamic blocking, renderer fixture with MANF and missing-art fallback, and prior native fixtures. Native C/C++ syntax checks passed; adapted Mesa shader compilation and execution passed. The renderer fixture uses mocked engine services and sprite images. Full executable and real GPU pipeline, real WAD/PK3 art, actual trace endpoints with live engine/SOLID, frame rate, smoke and impact appearance require local verification. The root build configuration, SDL3 SDK, native generated shaders and IWAD/PK3 are unavailable here. No full-game build or playtest claimed.

## Local acceptance
1. Extract at repo root over 1.0 and clean rebuild (no shader regeneration needed).
2. Test Hellfire activation with missing SH12W0, switch both directions, fire and check five distinct short-lived visual cores in Hybrid.
3. Compare each style, confirm existing ammo, burn and blindness behaviour, and verify no change to normal SSG, Slug or Mancubus.
4. Test short-range hits, misses, oblique aim, close walls, SOLID geometry, changing doors and map reload. Confirm visuals stop at contacts and do not apply delayed damage.
5. Test missing MANF artwork fallback and optional Bloom/Glow/lighting/heat controls. Verify actual frame rate.

Commit: Add Hellfire micro-fireball visuals and update game-space range and damage
