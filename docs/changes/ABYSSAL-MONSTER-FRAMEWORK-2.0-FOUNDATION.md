# HELLFORGE Abyssal Monster Framework 2.0 — Foundation

Date: 07 December 2026, 00:33:31 NZDT (Auckland). Scope: first integrated native foundation, Abaddon and baseline Azazel. Status: focused checks passed; full Windows build and game acceptance pending. This is **not** the completed advanced-ability milestone.

## Baseline and method

Only the latest user-provided `duct-tape-doom-main(2).zip` and `platform(20261206-105657).zip` were used as working source. The latter is placed at `duct-tape-doom-main/platform/`. Assets were selected from `Abaddon.pk3` and `Azazel.wad`. The original executable DECORATE/ZScript and GLDEFS were not copied. No native actor structure sizes, stable legacy IDs, or shader sources were changed. The source pack does not contain the complete parent build tree, launcher, SDL3 and stb dependencies, or a commercial IWAD. No complete engine build, Vulkan/Metal capture, real collision placement test or gameplay/audio listening test is asserted.

## Delivered functionality

- Stable IDs 1–5 and previous definitions retained; ID6 Abaddon (Unique), ID7 Azazel (Legendary). Native registry rows, individual attack profiles, common availability/spawn/lifecycle/persistence and isolated resource loading. `monsters/` sits beside `weapons/`. This is a two-module native foundation, not a generic external scripting or plugin ABI. Adding a future module still needs an explicit compiled registration and state controller; the five legacy controllers have not been relocated.
- Abaddon: default 8% deterministic map-level roll, at most one eligible original Cacodemon replaced, 1,200 health, speed target 12 through existing native movement, retained stock Cacodemon collision dimensions/state durations. Alternates two Cacodemon-type shots and three Imp-type shots; native damage/collision, custom sprite frames. Preserves original kill accounting. No new resurrection capability.
- Azazel: default 2% deterministic roll upon first eligible original Baron death; at most one additional encounter, with a 3-second portal delay using native teleport fog/sound and existing bounded Ghoul placement probes, revalidated on actual spawn. 2,400 health; speed target 12; alternating native Baron/Cacodemon projectile attacks and a three-shot combination, cooldown-limited regeneration on pain (up to 60 HP every 8 seconds, never above max). Keeps stock Baron collision and state timing. Excludes episode maps 8/9 and commercial MAP07; additional actor excluded from stock boss-death triggers and kill count. If placement fails the encounter cancels. This is conservative, not universal custom boss-script protection. Uses stock projectiles and does not implement seeking, persistent ground fire, nighttime-only gates or configurable explosion resistance yet.
- Independent module identity used in native missile same-species checks. Native scanner and existing rarity reward lookup use stable definitions. Renderer bypasses stock sprite deformation/skin/wound/voxel/ragdoll presentation for external artwork; native direct combat and ordinary host states remain. Not a replacement for dedicated custom anatomy, shadow and environmental-response profiles.
- Required artwork decoded and checked before module admission, separate per-module CPU banks, palette-aware PNG/Doom patch support, mirrored rotation lookup, cached lazy GPU uploads. No global WAD sprite replacement; native stock rendering is emergency fallback. Both modules use shared fixed maximum 32 custom projectiles; each has one record; no external trail actors, no additional per-frame disk decoding. Resource caps are design limits, not measured FPS gains.
- Sound definitions use isolated `abyssal/` namespace and separate monster sound archives, independent from Fluid/weapon addon sound selection. Native sound dispatch uses registered actor identity (not arbitrary positional origin dereference), stock fallback. Existing decoder/cache reused. Azazel pain falls back to the native sound because the referenced source lump GOATH2 is absent; projectile audio remains native. OGG/WAV headers verified but decoder/playback integration not executed.
- AB05 footer appends 508-byte module payload after existing AB01–AB04 save sections (including size and magic). Stores actor/portal/corpse and projectile indices, decision/attack/regen timers and RNG. For valid saves loaded with a missing module, Abaddon returns to stock Cacodemon with proportional health, and Azazel becomes a stock Baron with proportional health but retains its additional-actor marker to avoid boss or kill-count effects. Pending encounter canceled for unavailable module; projectile graphics revert to native. This is not a destructive removal of the already saved additional actor. A malformed footer is rejected by validation, but full corrupted-save recovery and old-save interoperability have not been exercised through the real engine. Do not infer compatibility with older binaries reading AB05.

## Settings and deployment

F4 Abyssal Creatures → Monster Modules: `abyssal_abaddon_enabled`=1, `abyssal_abaddon_chance`=8, `abyssal_azazel_enabled`=1, `abyssal_azazel_chance`=2. Master Abyssal switch and accelerated Doom renderer required. New settings are snapshotted at map reset; in-progress encounters are not dynamically removed by F4. Controls are unavailable if the required art did not validate. Existing session guards remain (no LAN, demos, Arcade). New modules are disabled for new maps in software renderer; switching renderer mid-map is not a supported migration. `-forceabaddon` and `-forceazazel` set map chance to 100% only when enabled, with normal eligibility intact. See `duct-tape-doom-main/monsters/PACKAGING.md` for optional resource root and future launcher copies. Existing `-wcf-root` can serve both directories; `-monsters-root` overrides. Restart after changing assets. No shader recompile expected; full native rebuild required.

## Local assets and rights

Abaddon: 52 sprite files, 4 OGG sound definitions. Azazel: 127 sprite files, 4 WAV sound definitions. 528 native frame/rotation entries across both. The selected local asset archives are provided for the user's private development/testing; included credits and SHA-256 records. No public redistribution permission has been established. Abaddon credits list third-party commercial game art/sound; Azazel references Diablo II audio and lacks a clear license. Do not publish these archives or bundle them in public releases until rights clearance or original substitutes. Packaging code not available for modification; the future launcher step is documented, not implemented.

## Verification performed

Commands: `sh tests/run_abyssal_modules_test.sh` from `duct-tape-doom-main/` (GCC optimized and UBSan actual module C include with mocked surrounding engine, geometry and legacy-footer adapters; C++ native lookup test; Python archive checks). Passed: missing-package/no chance behavior, exactly one Abaddon replacement and native count flag, module species match, optional sound-role identity, attack alternation, 32 projectile cap and release, AB05 roundtrip and proportional fallback, stock finale exclusion, Azazel portal timer and failed-clearance cancellation, regen cap/cooldown, fixture legacy footer fallback. All 528 C++ lookup entries pass; Python verifies exact manifest mapping, ZIP CRC, SHA, PNG chunk checks and offsets, Doom patch columns, sound headers and namespace. Syntax checks passed for `p_mobj.c`, `p_enemy.c`, `p_map.c`, `p_inter.c`, `s_sound.c` with GCC GNU11 and `platform/mod_soundbank.cpp` with G++ C++17. Tests do **not** run the entire native engine, actual geometry probe, AB01–04 engine parser, actual sound decoder/mixer or renderer. Full MSVC/CTest and gameplay verification blocked by missing parent dependencies. Native code is not represented as release-certified.

## Local acceptance checklist

1. Apply to the stated new baseline, run `Build-Hellforge-V2.bat`. Do not overlay an older source snapshot. Ensure the runtime resource root contains both optional archives; use `-monsters-root` or `-wcf-root` if needed. Verify no compile/link errors and no new warnings.
2. Enable master Abyssal Creatures and Monster Modules; use `-forceabaddon` on a map with ordinary Cacodemons and `-forceazazel` on a non-finale map with a Baron. Repeat for Doom 1 and Doom II. Confirm at most one each, actual navigation, hitbox/art alignment, mirrored angles, projectile appearance, attack audio, death animation, scanner and rarity reward. Confirm ordinary monsters remain normal and module toggles are honored on next map.
3. Verify progression on E1M8 and MAP07, and protected/custom maps. Check crowded portal placement, obstructed spawn and removal. Confirm count/intermission and no duplicated encounters.
4. Save before the Azazel portal, during combat and after death. Reload; test with each archive removed and with required sprite missing. Confirm native fallback and no crash. Test legacy saves, multiple transitions, restart and excluded modes.
5. Confirm art rendering and audio in an actual Windows/Vulkan run with both Fluid add-ons on/off. Check death effects, room visibility, shadows and low ceilings. Compare real large-map performance before claiming improvement.
6. Complete deferred Azazel seeking, controlled ground fire, optional explosion/night policies and dedicated visuals only after foundation acceptance. Add launcher optional packaging and rights-cleared assets before public release.

## Files in the source patch

- `duct-tape-doom-main/linuxdoom-1.10/p_abyssal.h`
- `duct-tape-doom-main/linuxdoom-1.10/p_abyssal.inc`
- `duct-tape-doom-main/linuxdoom-1.10/p_abyssal_bloody.inc`
- `duct-tape-doom-main/linuxdoom-1.10/p_abyssal_ghoul.inc`
- `duct-tape-doom-main/linuxdoom-1.10/p_abyssal_harbingers.inc`
- `duct-tape-doom-main/linuxdoom-1.10/p_abyssal_modules.inc`
- `duct-tape-doom-main/linuxdoom-1.10/p_enemy.c`
- `duct-tape-doom-main/linuxdoom-1.10/p_inter.c`
- `duct-tape-doom-main/linuxdoom-1.10/p_map.c`
- `duct-tape-doom-main/linuxdoom-1.10/s_sound.c`
- `duct-tape-doom-main/linuxdoom-1.10/s_sound.h`
- `duct-tape-doom-main/monsters/PACKAGING.md`
- `duct-tape-doom-main/monsters/abaddon/ASSET_SHA256.txt`
- `duct-tape-doom-main/monsters/abaddon/CREDITS.md`
- `duct-tape-doom-main/monsters/abaddon/assets.pk3`
- `duct-tape-doom-main/monsters/abaddon/behavior.inc`
- `duct-tape-doom-main/monsters/abaddon/definition.h`
- `duct-tape-doom-main/monsters/azazel/ASSET_SHA256.txt`
- `duct-tape-doom-main/monsters/azazel/CREDITS.md`
- `duct-tape-doom-main/monsters/azazel/assets.pk3`
- `duct-tape-doom-main/monsters/azazel/behavior.inc`
- `duct-tape-doom-main/monsters/azazel/definition.h`
- `duct-tape-doom-main/monsters/monster_definition.h`
- `duct-tape-doom-main/monsters/presentation.h`
- `duct-tape-doom-main/monsters/registry.h`
- `duct-tape-doom-main/platform/i_sdl_sound.c`
- `duct-tape-doom-main/platform/mod_soundbank.cpp`
- `duct-tape-doom-main/platform/mod_soundbank.h`
- `duct-tape-doom-main/platform/scene3d/geometry.cpp`
- `duct-tape-doom-main/platform/scene3d/internal.h`
- `duct-tape-doom-main/platform/scene3d/monster_modules.inc`
- `duct-tape-doom-main/platform/scene3d/scene.cpp`
- `duct-tape-doom-main/platform/scene3d.h`
- `duct-tape-doom-main/platform/settings_panel.cpp`
- `duct-tape-doom-main/tests/abyssal_assets_test.py`
- `duct-tape-doom-main/tests/abyssal_modules_test.c`
- `duct-tape-doom-main/tests/abyssal_presentation_test.cpp`
- `duct-tape-doom-main/tests/run_abyssal_modules_test.sh`
- `docs/changes/ABYSSAL-MONSTER-FRAMEWORK-2.0-FOUNDATION.md`

Commit: `feat(monsters): add native Abyssal module foundation and two creatures`
