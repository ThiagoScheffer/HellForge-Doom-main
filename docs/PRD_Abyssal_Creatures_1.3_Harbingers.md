# HELLFORGE — Abyssal Creatures 1.3
## Harbingers & Fallen Soldiers

Status: source implementation and focused validation complete; native executable acceptance pending. Baseline: latest uploaded `linuxdoom-1.10.zip`, `platform.zip` and approved 1.2 patch, verified 567 file entries byte-for-byte in overlay order. No subsequent local commits were available. Existing Abyssal master remains opt-in; gameplay policies latch at map initialization, presentation settings are live. Multiplayer/demo/arena compatibility follows the native Abyssal gating.

### Native design

- Stable IDs 4 (Legendary HellRevenant) and 5 (Rare DemonMarine), keeping IDs 1–3. Both retain native base actor layouts and state numbering. Registry, status, projectile and presentation queries are independent of renderer ownership.
- HellRevenant: 3% single roll after effective original Revenant completion, at least one qualifying original required, no ordinary living Revenant (including reinforcements) remaining. All deaths count regardless of killer. The Director's resolved deferred population is indexed by type (constant-time query, updated on selection, materialization, clear and load); eager originals are checked through native actor identities and Director ownership. Ordinary live-actor completion is checked at most once per second plus relevant death notifications and final portal validation. Completion in daylight can remain dormant. Night required at start and completion; dawn or revival cancels; probability does not reroll. Failed clearance exhausts the manifestation attempt. If the original corpse disappears, recorded floor coordinates can serve as a conservative fallback. Three-second native TFOG portal. One successful manifestation per map, no recursion into DarkLostSoul release, no ordinary resurrection/respawn. Double effective Revenant health (stock 600), native melee and one non-homing MT_FATSHOT per native missile attack. Normal damage rules; additional entity excluded from original kill totals.
- Fury: 384 units, 16 records, 128 blockmap actor visits per refresh, 18-tic refresh interval, 105-tic residual. Requires sight from source to victim. Player-directed target override, 125% movement and native missile state chain timing scaled 75% for first state and 65% thereafter (round up, minimum one tick); bypass selected native attack delays, never modify global Nightmare/fastparm, native damage or respawn. Excludes registered/summoned actors, players, arena monsters, uncounted monsters (including ordinary Lost Souls), and conservative boss/miniboss types Cyberdemon, Spider, Baron, Arch-vile, Keen, Mancubus and Arachnotron. Existing blind/feeding/visibility rules remain authoritative; native target memory may persist after fury expires.
- DemonMarine: 8% map roll after 105 consecutive ticks at >=15% water rain; up to two conversions. Convert original MT_SHOTGUY slots in place, retaining actor address, native state/actions and MF_COUNTKILL, no extra monster total. Requires pristine health, idle state, no target/threshold, outside player's geometric LOS (more conservative than view frustum). Deferred originals can be considered only after materialization. Selection is periodic (one second) and a map may have fewer qualifying candidates than the configured limit. No conversion on dry maps; no removal when rain stops. Native health 120, movement 110%. PLAY frame map A-D walk, E/F attack, G pain, H-N death sampled into five SPOS death states, O-W extreme death. If a required sprite frame is unavailable, retain native artwork for that state. No external plasma-rifle sprite art; the existing PLAY weapon silhouette is retained. Three native MT_ARACHPLAZ shots: first in native attack action, two follow-ups 4 tics apart while firing, interrupted by departure from firing state or loss of valid visible target. Recovery 53 tics. Native projectile speed/damage/sound; no added damage multiplier. Drops stock cell pickup (MT_MISC20), not shotgun. Original kill accounting retained, no normal resurrection/respawn.
- Variant projectile slots: 32, registered before initial collision. Source removal retains projectile profile but clears stale ownership; overflow uses ordinary projectile presentation. No changes to native missile damage/physics. Portal placement reuses Ghoul native position/sight checks. Actual SOLID collision must be verified in game.

### Environmental bridge

Existing native tick night interface extended to HellRevenant; strict [00:00,05:00) or [20:00,24:00) under supported clock configuration, static moon mode as in 1.2. Rain is passed from the pre-thinker snapshot. Dynamic fronts when Marine is enabled use the same existing Front event generator with deterministic map seed and absolute level tick, reconstructing previous events by skipping their duration; other cosmetic configurations preserve existing front initialization. Weather reproduction assumes identical map and weather settings. Water rain excludes Blood Hell. No real-world weather service. Environment-dependent natural spawning requires accelerated renderer. Testing overrides bypass only the respective probability or environmental requirement, not native source/clearance/eligibility rules.

### Presentation

Indexed hard-sprite metadata uses bit 31 plus six existing high profile bits (profile 1–5), guarded against soft sprites/wounds/screen. Existing IDs 1–3 use existing visual flags. HellRevenant dark gray, warm emissive red-purple fire, bounded pixel flame particles, nearby aura embers, red-purple portal and projectile light. Marine muted green-gray armor and native green plasma emission. Existing Bloom/Glow and local lights, no new uniform layout or full-screen pass. Four shared Abyssal light candidates and existing 512 particle cap; no dedicated new smoke or refraction pass. Sprite variant uses actual WAD pixels, not independently authored artwork. Custom voxels, specialized gore, reflections and WAD overrides may not produce an exact appearance. Scanner adds both identities, effective health and top-center ability labels. Actual IWAD visual results remain unverified.

### Save format

AB04 suffix is 712 bytes (176 little-endian uint32 words plus total-length and magic). Appended to AB02 (1364 bytes) or AB03 (3180 bytes), total 2076 or 3892 bytes respectively. Stores map-latched configs, independent RNG, completion and roll flags, pending portal/source/last death coordinates, actor index references, fury timers, Marine replacements and burst/recovery state, variant projectile references, rain qualification and dynamic clock phase. Old AB01/AB02/AB03 are loaded by existing handlers with new encounter policies disabled for that loaded map. No mobj_t/player_t enlargement. New malformed suffix rejects new identities; this is not a recovery mechanism for arbitrary native corrupted actor records. Cosmetic particles are not serialized. Existing AB02/03 payload and native record layouts preserved.

### Settings / developer controls

F4 > Monsters > Abyssal Creatures. Keys: `abyssal_hellrevenant_enabled`, `_chance`, `_health`, `_fury`, `_radius`, `_speed`, `_lighting` (each with `abyssal_hellrevenant` prefix); `abyssal_marine_enabled`, `_chance`, `_limit`, `_health`, `_rain`, `_lighting` (each with `abyssal_marine` prefix). Defaults 1,3%,2,1,384,1.25,1 and 1,8%,2,120,15%,1. Overall master off by default. Use `-forcehellrevenant -abyssalnight` and `-forcedemonmarine -abyssalrain` for independent tests. Both require the master and corresponding creature option and a map restart. Hell needs actual original Revenants defeated; Marine needs an original unseen unengaged Shotgun Guy and three simulation seconds of rain qualification.

### Validation performed

Command: `python tests/validate_abyssal.py --ubsan --mesa`. Passed 8 native C and 2 native C++ syntax units, native fixture paths for DarkLostSoul, Ghoul, BloodyLostSoul, HellRevenant, DemonMarine (isolated native engine-service stubs, UBSan), 172,811 night checks, 14,120 deterministic weather reconstruction cases plus 8 rain policy checks, 16 adapted GLSL configurations in Mesa OpenGL 4.5 and executed GLSL color-profile checks. AB04 round trips with AB02/03 bases, old formats, malformed suffix, pending manifestation, frenzy, plasma burst and projectile identity covered by fixture. Actual Encounter Director map streaming tested by syntax and stubbed deferred count, not integrated map runtime. Pre-existing z_zone.h literal suffix warning remains. Full renderer C++ syntax attempt blocked at missing SDL3/SDL.h. Root build configuration, SDL3, IWAD, native generated GPU shaders unavailable. No claim of full native build, actual gameplay, save migration on real maps, SOLID compatibility, native Vulkan/Metal performance, or visual acceptance. Shader regeneration required, though uniform layouts unchanged.

### Native acceptance checklist

1. Rebuild with all embedded shaders regenerated; keep master off for baseline replay. Check classic Revenants, Shotgun Guys and Arachnotrons unchanged.
2. With force/night flags, eliminate the last ordinary Revenant on a map with and without Director streaming. Verify no portal with deferred or resurrected Revenants; verify single manifestation, 600 stock HP, no new DarkLostSoul on death, unchanged map progression and kill counts.
3. Verify affected ordinary monsters pursue player, bounded aura and restoration of movement/attack policy after three seconds without source. Confirm immunity/resistance of previous variants unaffected.
4. With force/rain flags, allow 105 unpaused tics near an unseen idle original Shotgun Guy. Confirm 1–2 replacements, PLAY animation, plasma burst, cell drop, exact original kill totals. Test natural sustained rain and dry rejection.
5. Save/load during pending portal, fury, active Marine burst and deferred original streaming. Load earlier AB01–03 saves. Test disabling masters at restart.
6. Inspect sprites, death frames, color and lighting with real WADs, native GPU backends, rain and SOLID geometry. Profile huge maps; check no visible frame-time regressions.

### Input SHA-256

- linuxdoom-1.10.zip: 0385f0120109ad8a0574275d215c2ba9be4190677207e5188043feeadf31ca57
- platform.zip: 5a0b73dbc926e1a0a887bac609b12a700bedb502718ee84f1cb530e5bc9c739a
- Abyssal 1.2 patch: f5fd8b5d56be98d00f9e21f33415bfba6d649795b8ff2791b6e6ee5b6d88e0d4

### Changed/new source manifest

- `docs/PRD_Abyssal_Creatures_1.3_Harbingers.md`
- `linuxdoom-1.10/p_abyssal.h`
- `linuxdoom-1.10/p_abyssal.inc`
- `linuxdoom-1.10/p_abyssal_bloody.inc`
- `linuxdoom-1.10/p_abyssal_ghoul.inc`
- `linuxdoom-1.10/p_abyssal_harbingers.inc`
- `linuxdoom-1.10/p_encounter.cpp`
- `linuxdoom-1.10/p_encounter.h`
- `linuxdoom-1.10/p_enemy.c`
- `linuxdoom-1.10/p_inter.c`
- `linuxdoom-1.10/p_inventory_scan.inc`
- `linuxdoom-1.10/p_mobj.c`
- `linuxdoom-1.10/p_population.inc`
- `platform/abyssal_environment.h`
- `platform/scene3d/fluid_effects.inc`
- `platform/scene3d/geometry.cpp`
- `platform/scene3d/impact_particles.inc`
- `platform/scene3d/internal.h`
- `platform/scene3d/lights.cpp`
- `platform/scene3d/monster_projectiles.inc`
- `platform/scene3d/scene.cpp`
- `platform/scene3d/weather.cpp`
- `platform/scene3d.h`
- `platform/settings_panel.cpp`
- `platform/shaders/abyssal.glsl`
- `platform/shaders/vertex_modes.h`
- `tests/abyssal_native_test.c`
- `tests/abyssal_night_policy_test.cpp`
- `tests/abyssal_shader_test.py`
- `tests/validate_abyssal.py`
