# HELLFORGE — Checkpoint, HUD & Abyssal Polish 1.0

Prepared: 07 December 2026, 11:18:43 NZDT (Pacific/Auckland)
Baseline: user-supplied `HellForge-Doom.zip` (SHA-256 `c443d4ac5d55c8d861effb246f98a619d6b325e997377a7459e64c351195255e`). The archive contains the engine, platform, weapons and monsters directories, not the entire parent build/dependency tree. This patch does not assign a new official engine release number.

## Requirements and implementation trace

| Requirement | Implementation | Status |
|---|---|---|
| Map-entry auto-save | Shared native serializer; dedicated alternating checkpoint files; same-map death recovery | Native policy tested; runtime acceptance pending |
| Unified HUD without visor | Shared visor instrument layout and consistent HUD atlas boundaries | Source changed; visual acceptance pending |
| Visor death blood and broken glass | Dead-player view retained; procedural fracture and persistent downward blood runoff | Source and shader changed; GPU acceptance pending |
| FleshWizard gray emissive aura | Gray sprite emission, silhouette aura, local gray light | Mask tested; GPU acceptance pending |
| Blot strong red eyes | Red eye mask on living frame 22 and red local light | Mask tested; GPU acceptance pending |
| Blood Ghost dark red aura | Subtle red sprite mask, dark red silhouette aura and local light | Mask tested; GPU acceptance pending |
| Abaddon luminous eyes and attacks | Eye/attack masks, both projectile profiles and impact frames, local lights | Mask and native light visitor tested; GPU acceptance pending |
| Carrionnette corpse removal at emergence | Remove original dead Revenant only after successful spawn; AB06 migration | Native fixtures passed |
| Azazel red wings | Red wing-region emission and local red light | Mask tested; GPU acceptance pending |

## Map checkpoints

F4 > Gameplay > Save recovery > **Auto-save on map entry** (`map_autosave`, default Off). Apply before starting a new game or entering another map. A checkpoint is queued after native map setup (including initial Abyssal encounters) and written before the first simulation tick. No new save format: all existing save extensions and native player/world state are included by `G_WriteNativeSave`. It is not a screenshot or a partial inventory copy. No manual save slot is overwritten. `SAVEGAMENAME-auto1.dsg` and `SAVEGAMENAME-auto2.dsg` alternate, preserving the other completed file when a new write is attempted. The new session path is published only on successful `M_WriteFile`. This is not a transactional/fsync guarantee against storage failure.

Press Use after dying: with auto-save enabled, the latest successfully written/loaded save for the current episode/map wins, including a later manual save. If that file is absent or has an invalid native header, the active map checkpoint is tried. New map entry invalidates old map recovery references; explicit loading establishes a new recovery baseline. If no valid session checkpoint is available, normal map restart remains the fallback. Native version and minimum-length checks are retained/extended; arbitrary corrupted payloads are not fully validated and the native loader retains its existing behavior. A failed new checkpoint write does not silently restore an older map. No new Load Game menu entries, cross-process checkpoint discovery or automatic death countdown. Checkpoint recovery is session-local. With auto-save disabled, the existing optional death-load-last-save policy remains available, including its legacy Proton handling. With auto-save enabled, Proton items follow the saved inventory rather than carrying post-checkpoint gains through death. Network/LAN/deathmatch, demo recording/playback, Arcade and director sessions excluded. Enabling mid-map does not retroactively create a map-entry snapshot.

## HUD and visor

Unified now draws both modes from the same instrument implementation: shared 3x5 font, live face, health/armor, power/key slots, weapon icon, name, reserve/ammo mode and charge indicators. The right instrument uses the existing visor positions (weapon art x272..316, y178..187; name y188; ammo y194). Separate clear-screen translucent backdrops remain. Atlas split 105/215 matches the same layout on CPU and present shader; wide-screen docking retains current viewport rules. Classic HUD and speedrun-only policies remain separate. The change unifies all instrument panels, not just the right panel; there is no new font or font scaling system.

F4 visor **Death visor damage** (`visor_death_fx`, default On) preserves the physical visor for the local dead player, draws original procedural retro-grid fracture branches and red peripheral blood runoff, then retains the damage until a living view returns. The separate death toggle governs both effects even when the ordinary blood/glass option is disabled. No death damage on Unified-only HUD. Existing menu/automap/demo/detached-camera restrictions retained. No damage, camera physics or gameplay changes. The initial fracture is immediate; the blood intensifies over two seconds of active simulation. Existing uniform layout reused (two previously unused components of visorWetState); no new bindings or pass.

## Monster emission and corpse lifecycle

The cached per-frame masks derive from isolated module artwork and active PLAYPAL, with transparent pixels excluded. No sprite files or external packages changed. The masks use RGB/region heuristics; precise visual placement in every rotation must be verified with the active IWAD palette. Blot's full living frame is used, Abaddon's eye and attack regions are distinct, and Azazel's wing masks favor upper outer portions of its artwork. Blood Ghost and FleshWizard receive depth-tested silhouette halos in the main view in addition to pixel emission. All are gated by existing Emissive and Abyssal Visuals options. Existing optical and world rendering passes are reused. Up to eight nearest module lights within 640 map units join the existing shared dynamic-light budget, with distance fade; not every projectile is guaranteed an independent world light in crowded scenes. All supported Abaddon projectile/impact frames are eligible for pixel emission even when local light budget is exhausted. No new gameplay actors, glow damage, buff or ability changes. No measured FPS claim.

Carrionnette removes the actual linked dead Revenant after successful emergence and detaches its anchor first; blocked spawns or revived bodies retain the Revenant. Death no longer removes an unrelated body. Older AB06 active records retaining a valid dead anchor are migrated by deferred cleanup after the save restore. New saves retain AB06 and accept the cleared anchor. Prior ImpTrite and Blood Ghost death behavior is preserved. Existing corpse removal lifecycle and bookkeeping are reused.

## Verification performed

- `sh tests/run_checkpoint_hud_glow_test.sh` passed (GCC/G++ optimized and UBSan builds, no sanitizer findings).
- Map checkpoint helper: all 256 admission combinations, 100 alternating slots, episode/map matching. This is a policy test, not an actual game save round-trip.
- Mask helper: red eyes, attack masks, back-face exclusion, wing region, gray/dark red profiles, transparent pixels, mask bounds, local light profiles.
- Native Abyssal regression fixture: 2.0 encounters, projectile limits, AB06, environmental encounters, buffs, feeding, acid, steering, missing assets, Carrionnette removal at spawn, blocked placement, resurrection before emergence, old AB06 migration and active-record round-trip. Light visitor checks live Abaddon body and shots, excludes dead body while retaining shots. The fixture uses adapters for engine geometry and other surrounding subsystems (including current Smart AI range and fire-launch policy); it does not test their full implementations.
- GCC native syntax checks passed for `g_game.c`, `p_inter.c`, `p_mobj.c`.
- Renderer compile attempted; blocked by missing `SDL3/SDL.h` in supplied source/dependency tree. No Vulkan/Windows build or GLSL compiler is available in this environment. No claim of compiled shaders, screenshot parity, actual save rollback or real-game lighting correctness.

## Local build and acceptance

Apply over the supplied source baseline. ZIP paths begin `duct-tape-doom-main/` to match the existing patch convention; if the source folder itself is the extraction root, merge the contents of that prefix into it. Existing assets and build scripts are not replaced. Run the repository's shader recompilation script (`Recompile-Shaders.bat` where present) and `Build-Hellforge-V2.bat` (or the actual current native build script). Both are required because GLSL sources changed; neither script was included in this upload.

1. Enable map auto-save before new game. Confirm message and separate files. Complete a map with weapons, health, ammo, armor, inventory and rewards; verify the next map checkpoint. Collect items and alter the world, die, press Use, compare state with entry snapshot (including Proton count). Make a later manual save and repeat; verify its state wins. Check manual slots unchanged. Check option Off, missing checkpoint, different map and excluded modes. Test custom maps with large state and AB06 instances.
2. Toggle visor off/on with Unified selected at 4:3 and widescreen; compare right-side font, positions, weapon art and ammo indicators including SRSG Bolo/Birdshot, Plasma Ion/Thermal and Nullpoint. Check keys, powerups and health. Test HUD background opacity, classic HUD and speedrun-only layout.
3. Die with visor enabled; check blood and broken glass remain until Use, then disappear on recovery. Disable death effect and verify previous behavior. Check scope, menus, automap and visor off.
4. Force each applicable encounter using existing test switches. Check red Blot eyes, gray FleshWizard body aura, dark red Blood Ghost aura, Abaddon's eye and both barrage/impact profiles, Azazel's red wings from all rotations. Toggle Emissive and Abyssal Visuals; check bloom off/on, dark and bright rooms, crowded projectile budgets. No persistent body glow after death.
5. Force Carrionnette on an eligible Revenant death; confirm the body disappears only upon actual emergence. Block placement, resurrect before emergence and load older AB06 saves; confirm no accidental corpse removal and no duplicate rewards.

## Files changed (23)

- `linuxdoom-1.10/g_game.c`
- `linuxdoom-1.10/g_map_checkpoint.h` (new)
- `linuxdoom-1.10/p_abyssal.h`
- `linuxdoom-1.10/p_abyssal_living.inc`
- `platform/abyssal_module_emission.h` (new)
- `platform/gpu3d/frame.cpp`
- `platform/scene3d/geometry.cpp`
- `platform/scene3d/lights.cpp`
- `platform/scene3d/modern_hud.h`
- `platform/scene3d/monster_modules.inc`
- `platform/scene3d/scene.cpp`
- `platform/scene3d.h`
- `platform/settings_panel.cpp`
- `platform/shaders/emission.frag`
- `platform/shaders/indexed.glsl`
- `platform/shaders/present.frag`
- `platform/shaders/vertex_modes.h`
- `platform/shaders/visor.glsl`
- `platform/shaders/world.frag`
- `tests/abyssal_module_emission_test.cpp` (new)
- `tests/abyssal_modules_test.c` (new)
- `tests/map_checkpoint_test.c` (new)
- `tests/run_checkpoint_hud_glow_test.sh` (new)

## Suggested Git commit

`feat(game): add map checkpoints, unify HUD and polish Abyssal visuals`
