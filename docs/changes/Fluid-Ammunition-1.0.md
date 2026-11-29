# Fluid Ammunition 1.0 — Shotgun Alternative Ammunition

Enable **Alternative shotgun ammunition** under **F4 → Fluid Weapons → Fluid Ammunition**. It defaults to off and requires the accelerated renderer and a working Fluid Weapons pack. It is available for single-player games outside Arcade. Network games, LAN, deathmatch, demo recording, and demo playback use the ordinary weapon path.

## Reserves and controls

| Item or control | In-game effect |
| --- | --- |
| Standard shotgun | Stores buckshot in the original shell reserve and slugs in a separate reserve of 30, or 60 with a backpack. |
| Backpack | Grants the ordinary backpack rewards and up to 30 slugs each time. |
| Map-placed shell box | Grants the ordinary shells and has a default 5% chance to grant up to 10 slugs. A qualifying box can be collected with full shells if there is room for slugs. |
| Right mouse button | Switches ammunition while the standard shotgun is ready. The mode commits on game tic 14 and the pump sequence finishes on tic 29. Release and press fire again if it was held through the end of the switch. |
| R | Plays the existing manual reload animation. |

The box chance can be set from 0% to 25%. The roll uses the original map spawn point, actor type, and map identity. It is stable across touches and save/load at the same chance, with no use of the game RNG. Identical map things can share a result. Changing the chance moves the threshold for existing boxes. Enemy drops and individual shells use their usual pickup rules.

The shotgun stays available when either reserve has ammunition. Firing always uses the selected reserve. An empty selected reserve prompts the player to switch if the other reserve has rounds. When both are empty, the game falls back to another weapon. The super shotgun uses ordinary shells.

## HUD, artwork, and sound

The classic HUD shows the selected reserve in the ready-ammo number. Compact, Tactical, and Speedrun show the reserve and its ammunition label. Tactical also shows the alternate count. The blue HUD option controls the tint while the count and label continue to follow the selected mode. Speedrun retains its low-ammunition warning colors.

A separate artwork option colors the casing of the standalone slug sprite using PLAYPAL. The held and ejected rounds use the ammunition associated with each step or firing event. Pickup, selection, and empty-reserve messages use the shared notification queue. The original pickup sound still plays once.

The supplied sound bank contains pump and catch events. Enhanced ammunition sound uses the bank when Fluid Weapons SFX is enabled. The ordinary pump sound is the fallback for switching, and the existing shotgun report is used for both ammunition types.

## Combat and saves

The slug is one game damage event with a base value of 140, twice the average of the standard seven-pellet discharge. It uses the existing critical-part resolver, including verified head hits on supported unaware humanoids. Monster Weapon Vulnerabilities enables the Lost Soul interaction. With Enhanced Monster Weak Points, Monster Weapon Vulnerabilities, and Progressive Bleeding enabled, an Arachnotron can begin at bleeding tier two. Further qualifying hits use the current tier system, capped at three. Fatal Headshot Effects and existing boss rules continue to apply through their normal event paths.

The game saves the slug reserve and committed mode in a versioned `FA01` extension after Encounter Director. A save made during a switch restores the last committed mode. Loading and changing levels cancel the transient gesture. Starting a new game or rebirth clears the inventory. Disabling the feature preserves the reserve and committed mode for later use.

Legacy saves without `FA01` start in buckshot mode with zero slugs. Native compatibility was tested with active Weak Points, Acid, Incendiary, Boom, and Encounter Director records in the same save. Loading new saves in older executables was outside the verification scope.

The optional two-monster interaction is deferred. The shared line-attack traversal stops at its first recipient and also handles world geometry, glass, and critical regions.

## Verification

The Windows Release build succeeded. Nine focused CTest cases passed, including the fixture generators, native ammunition integration, Fluid Weapons animation, F4 navigation, Weak Points, Boom, and Encounter Director. The native test uses a local Doom II IWAD and a generated fixture with Boom features. Configure `DOOM_COMPAT_TEST_IWAD` to run that integration through CTest.

Vulkan captures using the local Fluid Weapons packs showed the blue classic digits, Compact and Tactical labels, the Tactical alternate reserve, and the Speedrun ammunition row. A simulated right-button press and release passed through the regular Doom event queue. Both runs committed at age 14 and returned to ready with the same 38 slugs. The dummy audio device recorded three named sounds with Fluid Weapons SFX enabled and one fallback pump with SFX disabled. Physical mouse and focus behavior on a desktop, plus audible output through a playback device, remain manual checks.

## Source inventory

Created files are `linuxdoom-1.10/p_ammunition.h`, `linuxdoom-1.10/p_ammunition.cpp`, and `tests/fluid_ammunition_rules.cpp` under `duct-tape-doom-main/`, plus this change record.

| Directory | Modified files |
| --- | --- |
| Repository root | `README.md` |
| `duct-tape-doom-main/` | `CMakeLists.txt` |
| `duct-tape-doom-main/linuxdoom-1.10/` | `d_event.h`, `d_main.c`, `g_game.c`, `p_combat_hud.inc`, `p_inter.c`, `p_pspr.c`, `p_user.c`, `p_weakpoints.cpp`, `p_weakpoints.h`, `st_lib.c`, `st_lib.h`, `st_stuff.c`, `v_video.c`, `v_video.h` |
| `duct-tape-doom-main/platform/` | `fluid_weapons.cpp`, `fluid_weapons.h`, `i_sdl_video.c`, `scene3d.h`, `settings_panel.cpp` |
| `duct-tape-doom-main/platform/scene3d/` | `internal.h`, `modern_hud.h`, `scene.cpp`, `weapon.cpp` |
| `duct-tape-doom-main/tests/` | `encounter_fixture.py`, `fluid_weapons.cpp`, `settings_navigation.cpp`, `weakpoints_rules.cpp` |

`P_TouchSpecialThing` awards reserves. `D_ProcessEvents` records the input edge and `P_PlayerThink` calls `P_FluidAmmoTick`. `P_CheckAmmo` and `A_FireShotgun` use the selected reserve. `P_WeakpointResolve` and `P_WeakpointAfterDamage` apply combat rules. `Weapons::ammunition` consumes the game-tic snapshot. `ST_updateWidgets`, `modernHud`, and `combatWidgets` use the shared HUD snapshot. `applySettings` transfers the F4 options, and `G_DoSaveGame` and `G_DoLoadGame` handle the save extension.
