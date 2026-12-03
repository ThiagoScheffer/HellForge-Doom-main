# HELLFORGE — Abyssal Creatures 1.0: The Dark Soul

## Status and baseline

Experimental, opt-in gameplay feature. Implemented against the supplied `linuxdoom-1.10.zip` and `platform.zip`, not a remote checkout or a previous patch. Timestamp and source manifest are recorded below. Full native build and gameplay acceptance are pending.

## Requirements and architecture

- Stable registered creature IDs and rarity categories (Common, Rare, Unique, Legendary). DarkLostSoul is ID 1, Rare, based on MT_SKULL, with 125 HP, native flight/charge and separate ability bits. No actor/state enumeration or native struct layout change. This first registry is intentionally specialized: future creature IDs need their own spawning/ability handlers and capacity/serialization review; categories alone do not enable new encounters.
- Native sidecar in `p_abyssal.inc`, included by `p_mobj.c`, with a bounded three-record emergence/creature registry and 64 burn records. No new translation unit. Simulation owns identities, damage, targets, timers and save state. Rendering reads those via const visitor queries. Spawn rolls use private deterministic xorshift state seeded by episode/map. Normal actor spawning and combat still use the existing engine RNG when this gameplay feature is enabled.
- Map-latched gameplay configuration; disabled by default; DOOM single-player only, excluding LAN, demos, deathmatch and arcade. Saved encounters restore saved policy. Live visual/scanner switches are independent. Disable the master and restart/new map to stop new encounters; loading a saved encounter may restore its previous policy.

## DarkLostSoul behaviour

| Parameter | Implementation |
|---|---|
| Origin | Eligible Revenant death before corpse flag is set |
| Chance | 5% default, 0–20% configurable |
| Emergence | 58 simulation tics; purple spirit uses pending timer; valid spawn via native P_TryMove, with height/actor definition checks |
| Caps | 2 active/pending default, selectable 1–3; 3 successful releases per map |
| Source reuse | Successful source corpse identity retained across resurrection while actor exists; blocked/canceled pending releases free reservation |
| Health | 125, feeding capped to 125 |
| Search | 384 units, nearest blockmap rings, up to 64 visited actors, every 18 tics while eligible |
| Predation | Ordinary living MT_SKULL only, line of sight, charge contact with vertical overlap |
| Feeding | 28 tics, interruptible by health loss, loss of sight/range, dead prey; kill via native damage, heal 25 only on successful consumption; 210-tic success cooldown, shorter interrupted cooldown |
| Fire | Surviving living monster/player contacts, 140 tics, 3 damage per 35 tics, refresh not stack, no self/variant ignition, invulnerability/god-mode check on application; native periodic damage pipeline |
| Immunity | Direct rocket/barrel and non-fire concussion radius; direct rocket weakpoint path guarded before notifications. BFG, plasma, normal Revenant missile, conventional fire, acid and lava retain native policies |
| Population | Excluded from ordinary Pain Elemental skull cap and arch-vile raise; no new counted kills |

The feeding state holds pursuit and movement updates, not the entire thinker, and uses the existing sprite states and purple effects instead of custom feeding frames. Contact means native charge collision, not passive overlap. A blocked emergence does not relocate or force-spawn. Successful release records remain reserved for the map even after the creature dies.

## Presentation

- New hard-sprite mode bit 25; shared `abyssal.glsl` remaps warm WAD texels to violet flame and neutral texels to charcoal/bone, and extracts selective purple radiance for existing emission passes. No original IWAD sprite asset is redistributed, no CPU-generated image bank; shader hue classification is an approximation, especially for custom artwork. The software renderer retains the base sprite. Existing Emissive/Bloom/Glow toggles remain authoritative.
- Reuse existing purple-tinted pixel flames (max 64 active/12 new per three tics, existing particle ceiling); bounded nearest four local light candidates; pending Revenant spirit appearance reconstructed from native emergence time; timed purple deflection response. No new render passes, GPU texture or uniform layout. Visual feedback is procedural; no custom feeding artwork or new creature sound bank. Purple burn timer HUD for the local player. Existing native pain/attack/death sounds retained.
- MK-II scanner recognizes ordinary uncounted Lost Souls and registered creatures; reads registered health cap and rarity, with compact ability labels in top placement. Existing visibility rules are unchanged.

## Save/lifecycle

AB01 footer, version 1, 1168 bytes, little endian, appended after inventory footer; restored first on load. References use the same 1-based native archived thinker order (0=null); validates bounds, record identity, duplicates, actor types, timers, count/cap and compatible mode before committing. Old saves have no AB state. A malformed or incompatible extension is rejected and registry cleared; full-game save migration, restored native actor references, and combinations with other extensions require native acceptance. Cosmetic deflection timer is transient. No changes to mobj_t or player_t. Settings apply on map entry; map policy is stored in saves.

## F4 settings

Monsters → Abyssal Creatures: `abyssal_enabled=0`, `abyssal_dark_soul=1`, `abyssal_chance=5`, `abyssal_active_limit=2`, `abyssal_predation=1`, `abyssal_contact_fire=1`, `abyssal_explosive_immunity=1`, `abyssal_visuals=1`, `abyssal_scanner=1`.

## Validation performed

`python tests/validate_abyssal.py --ubsan --mesa` passed: seven modified native C translation units and p_weakpoints.cpp syntax; actual registry included in isolated native fixture with stubbed movement/sight/damage/actor allocation, UBSan enabled; twelve adapted GLSL world/emission variants compiled on Mesa 25.0.7 llvmpipe OpenGL 4.5. The fixture checks private RNG/disabled mode, map latch, delayed and blocked/revived emergence, no repeated successful release, active/total caps, deflection and ability disabling, prey search, feeding/healing/interruption, burn refresh/height/timers, valid and malformed save footer and network gating. These are isolated integration checks, not an executable gameplay test. Shader test compiles actual source with Vulkan set qualifiers removed and pre-existing reserved identifier adapted; does not render frames or validate native SPIR-V/Metal.

## Native acceptance checklist

1. Extract patch into repository root. Regenerate all embedded GPU shaders (new shader include); clean rebuild. Root build setup, SDL3 SDK, generated native shaders and IWAD not available in supplied archives. Check shader dependency discovery, C++ rendering integration and F4/launcher config persistence locally.
2. Default OFF baseline; enable and restart map with Revenants. Test increased chance in F4, then repeated deaths and blocked/low-ceiling/SOLID spawn positions. Verify pending animation is correctly anchored and no duplicate after resurrection. Check normal Lost Souls and Pain Elemental cap unchanged.
3. Observe prey choice, interruption, healing, contact height, 4-second fire and player HUD. Try invulnerability, armor, repeated contact, no prey, and multiple simultaneous predators. Verify actual damage classification across rockets, barrels, fire radius, plasma, BFG and Revenant missile, and that immune contacts do not produce confirmed damage feedback. Test interactions with optional Smart AI/Swarm, tactics, weakpoints and SOLID; not verified at runtime.
4. Save/load before emergence, during feeding, and during burn; compare actor identity, timers, count and policy. Load an older save. Test changing settings, death/restart, map progression and feature disabled. Validate native load order of all existing extensions and demo/network restrictions.
5. Verify purple flames, atmosphere, wet reflections, Bloom/Glow, scanner, custom palette and software fallback. Profile large SOLID maps. No performance or balance claims yet.

## Deferred / implementation decisions

No new Legendary/Unique/Common actors, global campaign uniqueness, custom attack states, new sounds, new sprites, passive contact burn, fluid/particle physics replacement, or new actor types. Active limit selector capped at 3 to match the map lifetime budget (rather than the prototype's 8). No independent runtime change of latched gameplay abilities. Visual approximation, actual pursuit and spawn correctness under native map collision/optional mods, full save migration and FPS remain unverified. Existing native actor-reference lifecycle remains authoritative.


## Patch manifest

Auckland timestamp: 2026-12-04 02:01:12 NZDT (+1300)

- `linuxdoom-1.10/g_game.c`
- `linuxdoom-1.10/p_abyssal.h`
- `linuxdoom-1.10/p_abyssal.inc`
- `linuxdoom-1.10/p_enemy.c`
- `linuxdoom-1.10/p_inter.c`
- `linuxdoom-1.10/p_inventory.h`
- `linuxdoom-1.10/p_inventory_scan.inc`
- `linuxdoom-1.10/p_map.c`
- `linuxdoom-1.10/p_mobj.c`
- `linuxdoom-1.10/p_setup.c`
- `linuxdoom-1.10/p_tick.c`
- `linuxdoom-1.10/p_weakpoints.cpp`
- `platform/scene3d/geometry.cpp`
- `platform/scene3d/impact_particles.inc`
- `platform/scene3d/internal.h`
- `platform/scene3d/lights.cpp`
- `platform/scene3d/revenant_soul.inc`
- `platform/scene3d/scene.cpp`
- `platform/scene3d.h`
- `platform/settings_layout.h`
- `platform/settings_panel.cpp`
- `platform/shaders/abyssal.glsl`
- `platform/shaders/emission.frag`
- `platform/shaders/vertex_modes.h`
- `platform/shaders/world.frag`
- `tests/abyssal_native_test.c`
- `tests/abyssal_shader_test.py`
- `tests/validate_abyssal.py`
- `docs/PRD_Abyssal_Creatures_1.0.md`

Baseline SHA-256:
- `linuxdoom-1.10.zip`: `92326214301564153ac2f0ce97e0e81eb23272630ee3898f96b27f01493fee1b`
- `platform.zip`: `f81f070e4a212dde1f22316a261dfc98bc849adf6e582dee257946c6efc44b64`
