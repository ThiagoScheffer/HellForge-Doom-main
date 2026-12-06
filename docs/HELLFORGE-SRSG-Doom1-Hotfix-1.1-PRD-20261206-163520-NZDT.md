# Weapon Categories Expansion 1.1 — SRSG Doom 1 compatibility

**Date:** 2026-12-06 16:35:20 NZDT (Pacific/Auckland)  
**Base:** previously delivered Weapon Categories Expansion 1.0 ZIP applied to the uploaded source baseline.  
**Status:** Source delta complete; focused tests passed; Windows build and actual IWAD playtests pending.

## Acquisition policy

SRSG retains module ID 9 but uses `wp_shotgun`, `MT_SHOTGUN`, and map thing type 2001. Remove the old `wp_supershotgun` / type 82 binding and SRSG-specific commercial-game guard. Preserve the existing global alternative map pickup probability (25% default) and deterministic map/position hashing. At 100%, every eligible map Shotgun converts to SRSG when available; at 0%, none do. A converted-only pickup grants the variant rather than guaranteeing stock Shotgun ownership. A subsequent stock pickup independently unlocks the original. No forced original spawn, extra backpack acquisition, cross-category replacement or reroll is added. Other WCF modules and existing session/asset availability guards remain unchanged. Monster drops remain excluded by the existing WCF policy.

## Implementation

- Use native Shotgun ready, raise, lower, attack and flash states; remap SRSG animation poses and relocate both reload cues. Stock SSG reload behavior is restored. Missing custom reload cues are omitted instead of depending on Doom II SSG audio.
- Birdshot remains ten pellets, 5–10 base damage per pellet and two shells per discharge. Bolo remains 45 direct base damage, one Bolo round, and the same bleeding policy. Module timing tables total 31 and 62 tics respectively; actual sustained cadence needs gameplay validation. Native hitscan spread remains; Bolo is hitscan, not a travelling projectile.
- Route SRSG ammo affordability and switching by the Shotgun host plus module ID. Slug belongs to stock Shotgun, Hellfire to SSG. Weakpoint discharge attribution follows the new native host; SRSG-specific exclusion of SSG frenzy and face-quota effects remains.
- Wheel uses the existing Shotgun sector. Slot 3 cycles Shotgun → SRSG → SSG when independently owned; Doom 1 omits SSG. Speedrun HUD uses two-shell Birdshot and one-round Bolo warning thresholds.
- WV01 version 4 preserves the v3 record layout and marks new host semantics. Old SRSG ownership migrates to Shotgun; synthetic old SSG carrier ownership is removed while independently acquired SSG ownership remains. Active old SRSG restores to the new ready state without replaying a discharge; pending SRSG requests are rerouted. FA01/FA02/FA03 unchanged. New v4 saves are not claimed readable by the previous build.

## Focused verification

Passed `bash tests/run_srsg_native_test.sh`, `SANITIZE=1 bash tests/run_srsg_native_test.sh`, and `python tests/srsg_assets_test.py` in the merged tree. Tests exercise linked native WCF, ammunition and bleeding implementations with shareware, registered, retail and commercial game-mode fixtures; 0%, 25% and 100% deterministic Shotgun conversion; SSG and dropped-pickup exclusion; independent ownership and mode selection; Bolo switching in Doom 1; zero/one/two-shell affordability; state timing and reload cue dispatch; WV01 v4 roundtrip and v3 module-only carrier migration; prior Beretta, bleeding and FA03 assertions. Asset checksums, offsets and native sound-definition resolution passed. GCC syntax checks passed for `p_pspr.c`, `p_user.c`, `p_enemy.c`. Assets unchanged. These are not complete engine firing-loop or actual IWAD runtime tests.

## Local acceptance

1. Apply after 1.0, rebuild with `Build-Hellforge-V2.bat`; no shaders changed.
2. Test Doom 1 and Doom II with Weapon Categories enabled. At 100% alternative pickups, verify map Shotguns convert even if only one exists; SSG pickups stay stock. At 0%, stock Shotguns remain.
3. Confirm converted-only ownership, independent stock acquisition, keyboard cycle and wheel. Check all three options when independently owned in Doom II.
4. Test actual Birdshot/Bolo firing, reload audio/animation, ammo checks, HUD, bleeding and old/new save restoration. Verify Slug and Hellfire isolation, and existing weapon variants.
5. The full Windows dependency/build/launcher tree and actual IWADs are missing from the uploads; MSVC linking, actual rendering, launcher asset packaging and runtime regression are unverified.

## Commit

`fix(weapons): move SRSG to shotgun host for Doom 1`

## Delta manifest (relative to 1.0)

- `docs/changes/WEAPON-CATEGORIES-EXPANSION-1.1-SRSG-DOOM1.md`
- `duct-tape-doom-main/linuxdoom-1.10/p_ammunition.cpp`
- `duct-tape-doom-main/linuxdoom-1.10/p_enemy.c`
- `duct-tape-doom-main/linuxdoom-1.10/p_pspr.c`
- `duct-tape-doom-main/linuxdoom-1.10/p_weakpoints.cpp`
- `duct-tape-doom-main/linuxdoom-1.10/p_weapon_categories.inc`
- `duct-tape-doom-main/platform/scene3d/modern_hud.h`
- `duct-tape-doom-main/tests/srsg_native_test.cpp`
- `duct-tape-doom-main/weapons/srsg/definition.h`
