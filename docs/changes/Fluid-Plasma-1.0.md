# Fluid Plasma 1.0 — Ion Discharge, Thermal Overcharge & Charged Energy Effects

Enable **Charged plasma alternative fire** under **F4 → Fluid Weapons → Fluid Plasma**. The feature defaults to off. It requires the accelerated renderer and the Fluid Weapons plasma artwork. It runs in single-player outside Arcade, LAN, deathmatch, demo recording, and demo playback. Fluid Ammunition has its own enable switch.

## Charging and controls

- Hold the right mouse button with the plasma gun ready. Release from tic 18 through tic 49 to fire. At 35 game tics per second, these limits are roughly 0.51 and 1.40 seconds. The shot costs 5 to 15 cells from the standard cell reserve. The HUD shows the charge you can afford.
- Select **Ion**, **Thermal**, or **Selectable** in F4. In Selectable mode the starting profile is Thermal. Bind **Switch plasma energy profile** to an unused key. The binding starts unassigned. A charge keeps its starting profile through discharge, and opening F4 cancels a charge.
- An early release, weapon change, death, focus loss, or menu cancellation costs zero cells. Pausing suspends charging. Releasing the alternate button while paused cancels the charge. A held alternate button cannot begin a new charge across a weapon switch or load.
- Discharge has a 21-tic recovery. If primary fire was held during the charge or recovery, release it before firing again. Ordinary plasma fire costs one cell. R continues to use the Fluid Weapons gesture outside charging and recovery.

## Ion and Thermal

| Profile | Direct damage | Confirmed impact |
| --- | --- | --- |
| Ion Discharge | 200–400% of the native plasma impact roll | Interrupts eligible walking monsters for 14 tics, or 7 tics for Revenants. Targets have 70 tics of immunity after an interruption. |
| Thermal Overcharge | 250–450% of the native plasma impact roll | With Elemental Damage Over Time, applies 5 damage every 35 tics for up to 175 tics. With Elemental Combat FX, eligible targets show heat effects, including charred corpses on supported artwork. |

The strongest applicable damage modifier wins. Charged shots have distinct impact identities, so ordinary plasma-specific vulnerabilities keep their original scope. Ion uses an explicit allowlist of former humans, Imps, Demons, Spectres, and Revenants. Momentum, gravity, bleeding, elemental effects, and floor hazards continue during the interruption. Bosses and actors with scripted or unsupported movement remain active. Ion runs independently of bleeding. Thermal shares the existing single elemental damage stream. Reapplying Thermal refreshes that stream at its current tick cadence. Weaker elemental hits cannot replace a stronger stream through the Thermal interaction.

## Presentation

Classic, Modern Compact, Modern Tactical, and Speedrun use the same charge display over the accelerated view. It shows the energy profile, actual cell reserve, current shot cost, and a separate affordable-limit marker. The existing ammo count and Speedrun warning colors stay in their respective HUDs.

The existing Fluid Weapons muzzle, flash and recovery layers take their timing from the native charge. Charge and discharge use cool Ion or warm Thermal lighting. The GPU reuses at most two recolored versions of each eligible projectile frame. Stock plasma flight and impact sprites provide the source art and retain their transparency. Monster sparks and heat particles use the shared pixel hash and existing particle budgets. The visual effects use particle overlays and scorch marks. Custom replacement sprites outside the plasma frame families and actor-specific melting or cross-frame sprite masks are outside the supported artwork treatment.

The local Fluid Weapons packs contain standard plasma audio. The engine checks for optional charge-start, ready, and discharge cues when Fluid Weapons SFX is enabled. The supplied packs have no dedicated charge cues. The stock plasma report and existing sound routing are the fallback. The feature keeps no looping sound handle.

## Saves and lifecycle

`FP01` follows `FA01` and stores each player's committed Selectable profile. Fixed F4 profiles take precedence at runtime. Older saves with or without `FA01` default to Thermal under Selectable. The engine validates the full profile record before restoring it. Charging and recovery are transient. The current cell count is stored in Doom's native player record.

The actor sidecar writes `WP01` version 9 when charged projectile metadata or plasma statuses are present. It preserves the native actor and owner mapping, projectile charge age, impact processing state, and relative Ion timers. Older sidecar versions retain their format. Confirmed projectiles preserve their original charge identity after switching profiles or disabling the feature. Turning the feature off clears optional Ion and Thermal statuses and prevents new applications.

## Verification

The MSVC Windows Release build produced `build/Release/doom.exe`. All 12 focused CTests passed. The native fixture verifies real event-queue routing, release and recovery, projectile identity at the first collision, and restoration of Ion, Thermal, charged projectiles, slug inventory, Acid, Incendiary, Boom, and Encounter Director in one save. The tests also cover older and malformed trailers, ordinary plasma and BFG cell costs, Fluid Weapons animation, and F4 navigation.

Vulkan contact sheets captured partial and full charging, release, impact, recovery, and ordinary fire in Classic, Compact, Tactical, and Speedrun-only. Full discharge reduced the reserve from 40 to 25, and the following ordinary shot reduced it to 24. The same captures showed blue-white Ion and orange Thermal lighting with the existing weapon recovery poses. The captures are under `build/fluid-plasma-visual/`.

The existing renderer profiler sampled the Classic fixture at 1280 × 800. Median sprite preparation was 0.067 ms over 34 sampled charging frames and 0.091 ms over 13 sampled release and impact frames. Release and impact showed a maximum of one plasma projectile light at a time. These samples cover the fixture only. The actor and rendering code uses bounded particle budgets, a read-only lookup for unaffected actors, and shared palette variants keyed by source frame and profile. Physical keyboard and mouse focus behavior, audible output, and sustained load with many simultaneous statuses remain unverified.

## Source inventory

| Directory | Created files | Modified files |
| --- | --- | --- |
| Repository root | — | `README.md` |
| `docs/changes/` | `Fluid-Plasma-1.0.md` | — |
| `duct-tape-doom-main/` | — | `CMakeLists.txt` |
| `duct-tape-doom-main/linuxdoom-1.10/` | `p_fluid_plasma.h`, `p_fluid_plasma.cpp` | `d_event.h`, `d_main.c`, `g_game.c`, `g_game.h`, `p_elemental.inc`, `p_local.h`, `p_mobj.c`, `p_pspr.c`, `p_user.c`, `p_weakpoints.cpp`, `p_weakpoints.h` |
| `duct-tape-doom-main/platform/` | `fluid_charge_rules.h` | `fluid_weapons.cpp`, `fluid_weapons.h`, `i_render3d.h`, `i_sdl_video.c`, `scene3d.h`, `settings_menu.cpp`, `settings_panel.cpp` |
| `duct-tape-doom-main/platform/scene3d/` | — | `fluid_effects.inc`, `geometry.cpp`, `images.cpp`, `impact_particles.inc`, `internal.h`, `lights.cpp`, `modern_hud.h`, `scene.cpp`, `weapon.cpp` |
| `duct-tape-doom-main/tests/` | `fluid_plasma_rules.cpp` | `fluid_ammunition_rules.cpp`, `fluid_weapons.cpp`, `settings_navigation.cpp`, `weakpoints_rules.cpp`, `weakpoints_stubs.cpp` |

`D_ProcessEvents` reuses the alternate-button route. `P_PlayerThink` advances the state and `A_WeaponReady` commits the release. The charged launcher registers provenance before the first `P_CheckMissileSpawn` call. `P_WeakpointResolve` and `P_CombatConfirmed` handle damage and statuses. Solid World uses the same native actor collision path. `applySettings` transfers the F4 options and the renderer consumes read-only state.
