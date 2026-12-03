# PRD — Abyssal Creatures 1.1: Ghoul — Harbinger of the Dead

Implementation timestamp: 2026-12-04 03:03:31 NZDT (+1300) — Pacific/Auckland.

Status: source patch implemented; focused native fixtures and adapted Mesa shader tests pass. Native executable build and in-game acceptance pending.

## Baseline and installation

The baseline is the latest uploaded native/platform archives with the previously approved Abyssal Creatures 1.0 patch applied. No subsequent local commits were supplied. The archive contains only files changed relative to that reconstructed baseline. Extract into the repository root **after** Abyssal 1.0. Regenerate embedded GPU shaders and rebuild using the existing VS Code workflow. No new compilation unit or generated uniform ABI is required: the new native implementation is included by the existing Abyssal module. Do not copy the entire baseline from these source archives over your local tree.

SHA-256 of inputs:

- `linuxdoom-1.10.zip`: `92326214301564153ac2f0ce97e0e81eb23272630ee3898f96b27f01493fee1b`
- `platform.zip`: `f81f070e4a212dde1f22316a261dfc98bc849adf6e582dee257946c6efc44b64`
- `HELLFORGE_Abyssal_Creatures_1.0_2026-12-04_NZDT.zip`: `abe00c6b52fe9d380202ade76db1be64f02ab9475468ffded7bce6fa97f1f1bc`

## Requirements and implementation

- Stable registry ID 2, Legendary rarity, native MT_VILE. Health is effective native spawn health multiplied by configured percentage (default 200%, stock 1400). No new mobj_t/player_t fields or native actor numbering changes. DarkLostSoul ID 1 retains its separate policy and save records.
- One deterministic map-scoped roll (default 1%, tenth-percent precision); reservoir selection of one native decoration among MT_MISC73 (POL3), MT_MISC78 (HDB1), MT_MISC74 (POL1), MT_MISC70 (POL2). No repeated random rolls per decoration. Map-level policy is latched. Player within 192 units with sight starts an 88-tic manifestation. At completion, a bounded position search checks floor, clearance, native collision and sight. Failure or source removal cancels the attempt. Decoration remains intact. `-forceghoul` bypasses the probability roll, not the master switch or placement checks.
- Native Arch-vile pursuit/fire remains; ordinary single-corpse resurrection is bypassed for Ghoul. Special actions are exclusive. Corpse query: 384 units, max 128 visits, up to three unique candidates, existing raise state, finished death, fit, sight, non-acid and non-Abyssal. Cast 63 tics, then restore valid candidates within one simulation tick via shared native restoration. Maximum four successful rituals, twelve restorations, no repeat restoration by this Ghoul; default cooldown 12 seconds. Damage/pain, death and invalid candidates can interrupt/cancel. Retain normal Arch-vile restoration bookkeeping.
- Purple native TFOG marks a pending portal (49 tics). Summon ordinary native MT_BRUISER, two alive and three successful summons maximum, default cooldown 25 seconds. Spawn position checked again on completion; no telefrag. Explicit summoned identities exclude them from ordinary resurrection, nightmare respawn, original kill count and Baron boss-death participation. Ghoul also does not add to original map kill totals. No new map boss triggers. Summons persist until killed.
- Native registry holds actor identity, pending casts and timers; presentation callbacks are read-only. Renderer applies separate indexed-art heuristics for VILE charcoal/crimson, crimson FIRE and violet TFOG; existing sprite animations remain. Bounded flame/smoke particles and existing dynamic-light, optical, fog and wet-light integration. Black aura is a dark smoke shroud, not negative light or screen refraction. No new full-screen passes or render targets.
- Pitch tint 4 extends the current liquid palette, BCONT blood splats, native blood sprite tint, drip/pool/decal and visor paths. Floor/wall spectral tag is distinct. Oily deposits have extended wet/dry response; splat and pool rain washout is half the ordinary rate and wall runoff grows at half speed. Independent non-damaging trail: 96 fixed records, approximately 28 units of grounded travel, 90-second lifetime, wet sheen fades between 30 and 45 seconds. Footprint geometry uses existing decal clipping and conservative native/SOLID support. No barrel ignition registration. No new gameplay fire or slip effect from pitch.
- Existing MK-II scanner uses native max health and registry rarity and exposes enabled ritual/summon abilities. No new visibility bypass. No multiplayer, demo, arcade or LAN support (existing feature gating).

## Settings

The existing Abyssal master is off by default. Ghoul suboptions are on by default. Configuration keys use the current settings registry. Gameplay options are latched per map; cosmetic options update live.

| Key | Default | Range / meaning |
|---|---:|---|
| abyssal_ghoul_enabled | 1 | Enable independently of DarkLostSoul |
| abyssal_ghoul_chance | 1.0 | 0–10%, step .1 |
| abyssal_ghoul_health | 2.0 | 1–3, step .25 |
| abyssal_ghoul_raise | 1 | Triple resurrection |
| abyssal_ghoul_raise_seconds | 12 | 6–30 |
| abyssal_ghoul_summon | 1 | Baron portals |
| abyssal_ghoul_summon_seconds | 25 | 15–60 |
| abyssal_ghoul_aura | 1 | Dark shroud |
| abyssal_ghoul_pitch | 1 | Pitch blood |
| abyssal_ghoul_trail | 1 | Oil traces |
| abyssal_ghoul_lighting | 1 | Crimson and portal visual profile |

## Save compatibility

AB02 consists of the intact 1168-byte AB01 block plus a 196-byte trailer: 47 little-endian 32-bit values, total length, AB02 magic. Total size 1364 bytes. Uses existing actor archive indices, not raw pointers. The extension preserves the map policy, random state, selected decoration, Ghoul, cast, portal/fire, pending and restored corpses, summoned identities and cooldowns. The native save buffer size is computed through the existing P_AbyssalSave(NULL) path. AB01 loads preserve DarkLostSoul and disable Ghoul for the restored map (next map may enable it). No inventory or base save-layout changes. Malformed Ghoul payload is rejected while valid AB01 is retained; invalid data is not a guarantee of restoring a corrupted encounter. Cosmetic pitch records and transient particles are not serialized; existing native encounter resumes using the saved timer and identities. Live-save migration in the complete engine is an acceptance requirement.

## Validation actually executed

Command: `python tests/validate_abyssal.py --ubsan --mesa`

- GCC native syntax: p_mobj.c, p_inter.c, p_map.c, p_enemy.c, p_tick.c, p_setup.c, g_game.c. G++ syntax: p_weakpoints.cpp. Passed.
- Existing DarkLostSoul fixture: map latch, placement, rarity caps, immunity, predation, burn and save corruption. Passed under UBSan.
- Ghoul fixture: four decorations, independent policy, effective health, bounded awakening, canceled/blocked spawn, triple raise, ritual/actor limits, interruption and invalid corpses, portal caps, summon identity, pitch spacing/expiry, AB01 migration, AB02 round trips (including mid-cast) and corruption. Passed under UBSan. Engine movement/allocation/sight services are mocked in the isolated fixture.
- 16 world/emission/present shader configurations compiled with Mesa OpenGL 4.5 llvmpipe. Vulkan layout syntax adapted in memory. Not a native SPIR-V or Metal build.
- GLSL compute fixture executed actual color profile functions: legacy violet parity, crimson and portal color dominance, charcoal non-emission, hard-sprite guard and black visor tint. Passed. Not a scene rendering comparison.

## Decisions, limits, and next steps

- Full native C++ renderer build, SDL3 integration, real SOLID placement, actual gameplay, native Vulkan/Metal and frame-time profiling not performed: complete root build files, external map headers, SDK and IWAD were not included. Tests are not a production-stability certification.
- Legendary uniqueness is per map rather than per campaign. One chosen decoration may be unreachable; no reroll/teleport fallback. Renderer-only decoration damage that does not remove the native actor is not a native removal event.
- Summoning is only Baron of Hell for this version. Uses native animations/sounds, existing flame/portal particles rather than bespoke portal geometry or ritual beams. Normal Arch-vile attack damage remains unchanged. No new external art or audio. Software rendering falls back to native sprites.
- Pitch trails use age-based drying rather than cumulative rain removal, while ordinary pitch splats/pools/walls use slower existing rain washout. No viscous fluid solver, transferable trail puddles, or universal custom gore recoloring. Specialized type-only gore artwork can retain native colors. Trails are cosmetic and expire, and are omitted on unsupported/edited floor surfaces.
- Native position and corpse queries are bounded; local performance must be profiled. Default probabilities, cooldowns, visible appearance and encounter balance are initial tuning values.

## Native acceptance checklist

1. Build clean, regenerate embedded shaders, enable master and Ghoul, optionally launch with `-forceghoul` then start an eligible map. Confirm one manifestation, normal geometry, no second Ghoul.
2. Test each decoration and obstructed/hanging placement, especially SOLID geometry. Verify no telefrag or invalid spawn.
3. Check 1400 stock health, normal damage rules, distinct crimson fire and dark aura, purple portal and pitch trails. Verify normal Arch-vile and DarkLostSoul visuals/AI unaffected.
4. Observe three simultaneous resurrections; test pain interruption, dead/acid/blocked/previously raised corpse rejection. Test no more than four rituals, twelve restorations.
5. Observe two living/three total Baron caps, boss-trigger guard (E1M8), original kill totals, and summon resurrection/respawn exclusion. Kill Ghoul during a portal or ritual.
6. Save/load during awakening, ritual, portal and after summons, and load previous AB01 saves. Verify identity and population accounting.
7. Check settings persistence and disabled baselines, MK-II scanner visibility, BCONT/visor pitch tint, wet decals, trail expiration. Benchmark SOLID performance against baseline.

## Source manifest

- `linuxdoom-1.10/p_abyssal.h`
- `linuxdoom-1.10/p_abyssal.inc`
- `linuxdoom-1.10/p_abyssal_ghoul.inc`
- `linuxdoom-1.10/p_enemy.c`
- `linuxdoom-1.10/p_inter.c`
- `linuxdoom-1.10/p_inventory_scan.inc`
- `linuxdoom-1.10/p_map.c`
- `linuxdoom-1.10/p_mobj.c`
- `linuxdoom-1.10/p_setup.c`
- `platform/scene3d/blood.cpp`
- `platform/scene3d/geometry.cpp`
- `platform/scene3d/impact_particles.inc`
- `platform/scene3d/internal.h`
- `platform/scene3d/lights.cpp`
- `platform/scene3d/scene.cpp`
- `platform/scene3d/spray.cpp`
- `platform/scene3d/vile_effects.inc`
- `platform/scene3d.h`
- `platform/settings_panel.cpp`
- `platform/shaders/abyssal.glsl`
- `platform/shaders/emission.frag`
- `platform/shaders/vertex_modes.h`
- `platform/shaders/visor.glsl`
- `platform/shaders/world.frag`
- `platform/visor_effects.h`
- `tests/abyssal_native_test.c`
- `tests/abyssal_shader_test.py`
- `docs/PRD_Abyssal_Creatures_1.1_Ghoul.md`
