# Abyssal Creatures 1.2 — BloodyLostSoul: Corruption of the Night

## Scope and baseline
Implementation against the two latest uploaded archives, without previous production overlays. The prior DarkLostSoul/Ghoul regression fixtures were imported from the approved 1.1 patch because the latest archives do not include the root tests directory, then extended for this release.

## Native creature and eligibility
- Stable creature ID 3, Common, base MT_SKULL, spawn health 100. Ordinary Lost Souls, Mancubi and prior variants retain their native actor types and default definitions.
- On eligible Mancubus death (MT_FATSO, not a filename), 20% default roll with an independent map-seeded generator. Pending release lasts 70 tics; valid corpse, floor/ceiling and native placement required. Recheck night throughout pending release, cancel on dawn, removal, resurrection or blocked placement. Successful sources are reserved once per corpse lifetime. Default four active/pending, up to eight configurable, eight total successful map releases. Failed reservations are released. Surviving creature persists during daylight.
- Snapshot before native thinkers uses the existing dynamic clock or sampled local clock, with known stock sky/palette classification cached by level/texture. Strict night intervals 00:00–04:59:59 and 20:00–23:59:59. Unknown sky fails closed, static moonlight allowed on compatible environments; an eclipse alone does not qualify. Dynamic Hell requires existing immersive sky mode 4. Real-time sampling is independent of visual interpolation; visual clock can lag slightly. Accelerated renderer required for automatic spawn eligibility. Disable accelerated renderer clears night; existing creatures are not removed. Existing multiplayer/demo/arcade gates remain. `-abyssalnight` explicitly overrides the night policy for development, `-forcebloodysoul` bypasses random roll; neither removes native spawn checks, master switch or population limits.
- Actor-specific pursuit 150% (100–200% configurable); charge 26 rather than 20 units/tic. Existing native attack states choose ranged attack if visible target is 64–640 units away and cooldown permits, otherwise native charge. No global MT_SKULL modification.

## Projectile and statuses
- Registered MT_HEADSHOT projectile instance with speed 18 units/tic, independent 8–16 HP direct damage before native armor/protection handling, no additional radius damage. Registration precedes first half-step; native collision and normal state animation retained. 88-tic cooldown, 16 projectile slots, five-second maximum lifetime. Explicit source identity persists after source death; removal clears references safely. Ordinary Cacodemon projectiles retain existing behavior. DeHackEd projectile definition must have valid missile flags/states, but arbitrary modified state actions have not been tested.
- Corrupted status: 105 tics, 2 HP each 35 tics (6 HP for an uninterrupted full application), 64 slots, no stacking; refresh preserves next damage tick. Latest supernatural burn replaces violet/corrupted predecessor. Only confirmed living-target health loss triggers new status; god/invulnerability rejects ignition. Player hit serial independent of burn setting drives visor. Native protection/damage remain authoritative. No damaging floor hazards.

## Presentation and settings
- New mode bits select crimson skull and projectile shader profiles; existing optical passes, local light budget and vertex/Camera/Presentation ABI unchanged. Indexed SKUL artwork uses a bounded 128-entry cached eye-mask treatment when existing stock/heuristic detector succeeds, otherwise dark crimson shader fallback. No new authored sprite sheet; exact eye removal in every WAD frame is not guaranteed. Crimson emergence uses particles around carcass and native actor release, not a separate animated rising skull. Liquid particles reuse existing bounded pixel effect pipeline. Crimson floor marks use BCONT splat bank, material ID 5, up to 64 records, 30s lifetime, only valid near-floor impacts/deaths. No new wall marks or dedicated heat-refraction pass. Visor uses existing BCONT runoff and tint 5; no dedicated thermal shimmer. Existing visor master and blood control must be active, with Abyssal visuals and creature visor control. Classic visor artwork may not show intended tint; use BCONT mode. MK-II scanner uses existing visibility restrictions and new identity/ability labels; floor marks classified as spectral corruption.
- F4 Monsters / Abyssal Creatures: nine new keys `abyssal_bloody_enabled`, `abyssal_bloody_chance`, `abyssal_bloody_limit`, `abyssal_bloody_speed`, `abyssal_bloody_shot`, `abyssal_bloody_burn`, `abyssal_bloody_visor`, `abyssal_bloody_lighting`, `abyssal_bloody_liquid`. Individual defaults ON, chance 20%, limit 4, speed 1.5. Existing master default OFF. Gameplay options map-latched, visual options live.

## Save and lifecycle
- AB03 = 3,180 bytes (existing 1,364-byte AB02 payload plus 1,816-byte footer). Footer stores 12 header words, eight five-word release records, 16 five-word projectile records, 64 five-word status records, total-length word and AB03 magic. Validates flags, ranges, references and duplicate identities; invalid Bloody extension disables its state while retaining valid older payload. AB01/AB02 load with Bloody disabled until next map. Dynamic clock phase saved to milliseconds and restored on next eligible simulation tick; local-time mode resamples wall clock. No change to mobj_t/player_t or native state/actor numbering. Cosmetic marks and visor impact serial history not serialized. Separate bounded records extend registry rather than implement a universal data-driven ability language.

## Validation performed
Command: `python tests/validate_abyssal.py --ubsan --mesa`.
- Eight native C units and one native C++ unit syntax checks PASS.
- All three creature fixtures PASS with undefined-behavior sanitizer: prior DarkLostSoul and Ghoul behavior, day/night/dawn cancellation, clearance/resurrection cancellation, survival, movement isolation, projectile identity/deduplication, burn timing and independent burn control, floor deposit age, population limits, AB03 clock and status restoration, AB02 migration and malformed record handling.
- 172,800 per-second checks plus 11 explicit environmental boundary/fallback assertions PASS.
- 16 actual world/emission/present GLSL configurations adapted to Mesa OpenGL compile PASS. Actual GLSL color functions executed: existing violet/crimson/portal profiles, corrupted skull/projectile emission, dark texel rejection, visor tint and sprite mode PASS.
- These are isolated engine-service fixtures, not a full native game or native Vulkan/Metal shader build. Root build system, SDL3 SDK, generated shaders and IWAD not available. Renderer C++ translation units not fully compiled. No FPS, actual WAD eye-mask accuracy, SOLID gameplay collision, native save migration, MAP07 progression or audiovisual quality claims.

## Installation and acceptance
Extract at repository root (Abyssal 1.1 already present), regenerate all embedded shaders and clean rebuild. Run `python tests/validate_abyssal.py` or optional Mesa/UBSan command above on compatible Linux setup. Enable Abyssal master and BloodyLostSoul, use `-forcebloodysoul -abyssalnight` and kill a Mancubus to test valid emergence. Remove flags, test day/night boundaries, spawn caps and actual dynamic/local-time/known-sky policies. Test ranged vs charge, projectile hits/misses, player invulnerability/armor, source death, BCONT contamination with visor disabled/enabled, floor clipping, MK-II, old creature behavior, save/reload mid-emergence/in-flight/burning, and MAP07 boss actions. Confirm FPS in native renderer. No new passes/targets or shader uniform size changes, but new mode bits/shader logic require regeneration.

## Input SHA-256
- `linuxdoom-1.10.zip`: `0385f0120109ad8a0574275d215c2ba9be4190677207e5188043feeadf31ca57`
- `platform.zip`: `5a0b73dbc926e1a0a887bac609b12a700bedb502718ee84f1cb530e5bc9c739a`

## Patch manifest
- `linuxdoom-1.10/p_abyssal.h`
- `linuxdoom-1.10/p_abyssal.inc`
- `linuxdoom-1.10/p_abyssal_bloody.inc`
- `linuxdoom-1.10/p_abyssal_ghoul.inc`
- `linuxdoom-1.10/p_enemy.c`
- `linuxdoom-1.10/p_fluid.c`
- `linuxdoom-1.10/p_map.c`
- `linuxdoom-1.10/p_mobj.c`
- `linuxdoom-1.10/p_weakpoints.cpp`
- `platform/abyssal_environment.h`
- `platform/scene3d.h`
- `platform/scene3d/blood.cpp`
- `platform/scene3d/fluid_effects.inc`
- `platform/scene3d/geometry.cpp`
- `platform/scene3d/images.cpp`
- `platform/scene3d/impact_particles.inc`
- `platform/scene3d/internal.h`
- `platform/scene3d/lights.cpp`
- `platform/scene3d/monster_projectiles.inc`
- `platform/scene3d/scene.cpp`
- `platform/settings_panel.cpp`
- `platform/shaders/abyssal.glsl`
- `platform/shaders/vertex_modes.h`
- `platform/shaders/visor.glsl`
- `platform/shaders/world.frag`
- `platform/visor_effects.h`
- `tests/abyssal_native_test.c`
- `tests/abyssal_night_policy_test.cpp`
- `tests/abyssal_shader_test.py`
- `tests/validate_abyssal.py`
- `docs/PRD_Abyssal_Creatures_1.2_BloodyLostSoul.md`
