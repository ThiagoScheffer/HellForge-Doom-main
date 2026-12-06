# HELLFORGE Weapon Wheel 1.0 — PRD and implementation report

**Date:** 06 December 2026, 19:19:38 NZDT (Pacific/Auckland)  
**Baseline:** uploaded platform and native-source archives dated 5 December 2026, overlaid with Weapon Categories Expansion 1.0, SRSG Doom 1 Hotfix 1.1, and Bolo Twin Impact 1.2 in that order. The uploaded main README is the documentation baseline; the user reported all earlier patch tests passed. No repository checkout or upstream license removal is claimed.

## Approved scope

Replace the existing wheel-specific code with HELLFORGE-specific native C++17 code. Use a clean, round pixel-art interface with live game weapon sprites, original palette colors, subdued charcoal fills, narrow gunmetal dividers, a red highlight, and minimal center information. Keep the existing controls, host slots, WCF behavior, ownership checks and slowdown. Do not introduce new gameplay features, new assets, new settings, shaders, dependencies, ammo modes, or wheel submenus.

## Implementation

- `hellforge_weapon_wheel.h`: independent state, cursor integration, deadzone, radial sector selection, layout grid, palette conversion, bounded WAD patch decoder and aspect-preserving nearest-neighbor sprite placement. The 320×200 grid is constructed once; no trigonometric background rasterization per frame. Invalid sprite data or missing art falls back to text without a fatal wheel error. Sprites are cropped to their opaque bounds and scaled to stay inside their sector. No external wheel sprite sheet or new GPU texture is required for stock icons.
- `scene3d/weapon_wheel.h`: integrates the core with the existing HUD canvas and the native game. Stock weapons use the loaded WAD pickup sprites, falling back to first-person sprite lumps where available (fists and pistol use view sprites). WCF variants use their actual module pickup art via the existing `wcfImage` bank. The stock art is refreshed when opening the wheel. Missing stock artwork produces a label rather than invented art. The selected module's full name is displayed in the center, with a small original red H mark and the existing release prompt. Unowned stock weapons are dimmed. No generated concept-art asset is shipped.
- `scene3d/scene.cpp`: delegates wheel opening, cancellation, movement and selection to the new state, retaining the existing pendingweapon and LAN weapon/serial dispatch paths. Updates the existing wheel-active consumers and interpolation test hook. All unrelated scene logic is unchanged relative to the supplied baseline plus prior patches.
- `scene3d/photo.h`: cancels the new state when entering photo mode.
- Existing `assets/weaponwheel/red_alt.h` include and `wheelArt` lookup are removed from the replacement code. The former asset itself was not present in the supplied archives; this package does not delete files from the user's local repository or remove upstream notices. The existing HUD font and engine resource/selection APIs remain shared, and the project retains its existing GPL/third-party obligations. No clean-room or legal independence assertion is made.

## Behavior retained

| Feature | Implementation |
|---|---|
| Open/confirm | Existing Q-key down/up SDL integration |
| Pointer | Relative mouse input, 0.35 sensitivity, 12-pixel deadzone, 76-pixel radius, 1.2 vertical aspect correction |
| Slots | Nine fixed native host sectors, clockwise from fists; existing native order and WCF host variant resolution |
| WCF | Shows current host variant; existing keyboard category cycling remains unchanged. No new variant-selection gesture is introduced. |
| Slowdown | Existing 5% single-player simulation and corresponding render interpolation; `p_tick.c` unchanged |
| Networking/demos | Original admission and slowdown guards retained; LAN uses original weapon/serial dispatch |
| Cancellation | Escape/F4/Pause/focus loss through unchanged SDL code, level/health/menu guards, photo mode |
| Unavailable sectors | Cannot equip unowned weapons; original shareware restrictions |
| HUD | Existing overlay placement and Speedrun HUD visibility retained; writes only the first 320×200 atlas layer |
| Ammunition | No changes to reserve, selection or combat rules; the wheel does not add a new ammo counter or input mechanism |

Implementation choices: red selected-sector border rather than bright decorative effects; small procedural H mark rather than the concept skull; source sprites may differ from the mockup and from the former wheel's baked silhouettes. Fixed nine-slot layout remains in Doom 1, with unavailable SSG retaining its existing ownership-based behavior. The user asked to keep existing functionality; the concept mockup's illustrative ammo readout/extra controls were not added.

## Verification performed

- GCC C++17 optimized test (`-O2 -Wall -Wextra -Werror`): PASS.
- GCC UBSan (`-fsanitize=undefined -fno-sanitize-recover=all`): PASS.
- Clang C++17 optimized and UBSan test: PASS (before adding explicit standard library includes, no semantic changes afterward; GCC rerun passed).
- 100,000 deterministic randomized relative-motion steps per executable, comparing selected sector and exact cursor coordinates against the previous formula: PASS.
- Deadzone, clamp, non-finite/oversized motion handling, confirmation, same-slot no-op, ownership, cancel, level serial, menu guard: PASS.
- Pixel-grid anchor agreement, selected/locked fill colors, in-sector sprite fitting, transparent pixels, malformed/truncated Doom patches, relative tall posts, WCF SRSG art and name, missing palette/art fallback, shareware ownership, first-layer-only writes: PASS.
- The test compiles the actual production core and scene wheel adapter with a minimal host/WAD fixture and stubbed shared HUD text function. It does not compile the entire scene translation unit or test GPU output.
- Existing SRSG native integration test: PASS.
- Byte comparison: `platform/i_sdl_video.c` and `linuxdoom-1.10/p_tick.c` unchanged. No remaining source include of `assets/weaponwheel/red_alt.h` within supplied platform sources.

Run locally (Bash, GCC/Clang):

```sh
bash duct-tape-doom-main/tests/run_hellforge_weapon_wheel_test.sh
```

Windows focused optimized test (Developer Command Prompt, repository root):

```bat
cl /std:c++17 /EHsc /O2 duct-tape-doom-main\tests\hellforge_weapon_wheel_test.cpp /Fe:hellforge_weapon_wheel_test.exe
hellforge_weapon_wheel_test.exe
```

The Windows command is supplied for local use, not executed here. Existing native CMake test registration cannot be changed safely because the complete build definitions were not supplied.

## Local acceptance (pending)

1. Apply over Bolo Twin Impact 1.2; run `Build-Hellforge-V2.bat`. No shader changes or shader recompilation required by this patch.
2. In Doom 1 and Doom II, hold Q, move over every slot, release to equip, and verify same-slot/unowned selections do not switch weapons.
3. Check 4:3, 16:9, and ultrawide presentation; check the round shape, sprite readability, clipping, and center text against bright and dark scenes. Check full-screen and windowed modes.
4. Check SRSG/Bolo, Shotgun/Slug, SSG/Hellfire, M16 and Dual Berettas; verify existing key-based variant cycling and correct wheel icon on reopening. Confirm unavailable SSG in Doom 1 and shareware energy restrictions.
5. Verify the same single-player slowdown and smooth interpolation while holding Q; verify normal speed after release and after Escape/F4/Pause, death, level transition, focus loss and photo mode. Run existing `I_TestWheelInterpolation` through the local test target if available. Verify LAN behavior if used.
6. Test replacement WAD sprites, Speedrun HUD only, modern and classic HUD presentation, and absence of stale art after opening the wheel on a new map.

**Blockers:** the supplied source snapshot does not contain the complete parent build system, full launcher, external dependencies (including SDL3 headers), original wheel asset or commercial IWADs. Full MSVC compilation, actual GPU output, real IWAD appearance, interpolation test in the real renderer, and gameplay acceptance are not verified here. No measured FPS improvement is claimed.

## Modified/new files

- `duct-tape-doom-main/platform/hellforge_weapon_wheel.h`
- `duct-tape-doom-main/platform/scene3d/weapon_wheel.h`
- `duct-tape-doom-main/platform/scene3d/scene.cpp`
- `duct-tape-doom-main/platform/scene3d/photo.h`
- `duct-tape-doom-main/tests/hellforge_weapon_wheel_test.cpp`
- `duct-tape-doom-main/tests/run_hellforge_weapon_wheel_test.sh`
- `docs/changes/HELLFORGE-WEAPON-WHEEL-1.0.md`

## Suggested commit

`feat(ui): replace weapon wheel with native Hellforge pixel-art selector`
