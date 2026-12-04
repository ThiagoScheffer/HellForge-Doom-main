# HELLFORGE — WCF 1.1: Weapon Identity & Independent Pickups

## Purpose and baseline
Incremental patch against the supplied linuxdoom-1.10.zip and platform.zip plus WCF 1.0. The user reported WCF 1.0 tests passed. Keep a static module registry, the original native slots and shared ammo; no new native weapon or actor IDs, command format, scripting, inventory arrays or rendering passes. High-complexity weapons (UAC Plasmatic Rifle and Plasma Pipebomb) remain excluded.

## Requirements implemented
- Configurable deterministic conversion of original eligible map-placed host pickups, default 25%, 0–100%. Existing map placement and actor type determine the alternative. Original monster drops are not converted. Both renderer and native pickup use the same classifier. Settings apply live to uncollected pickups.
- Independent alternative and stock ownership. The stock ownership array remains the host routing carrier, with a separate module-only mask; stock cycling is suppressed until separately obtained. Disabling/missing assets restores the native host safely and retains alternative ownership. Normal ammo grant once; no additional ammo bonus. Stock pickup after only an alternative is accepted even at full reserve.
- Stable selection and existing native lower/raise transition. Remembered variant appears on wheel with original artwork and digit glyphs; no new wheel sector. Modern HUD and visor use existing module integration.
- World pickup sprite replaces the host artwork in the accelerated renderer and bypasses voxel substitution. Original sprite offsets preserved. Native actor and collision unchanged.
- M16 E recovery frame, sprite-local masked flash emission for B/C/D, and existing Fluid firing smoke. No new shader source or passes. Existing native firing cadence, damage, recoil presentation, ammo, sound policy and dynamic light remain unchanged; original DECORATE sequence is explicitly deferred to maintain scope. No dedicated persistent barrel heat controller.
- WV01 v2 (75 bytes, 4 players) with v1 67-byte migration. Native player structure and save actor types unchanged. Unknown module IDs preserve safe fallback. Earlier executables are not guaranteed to read v2.
- Centralized module definitions and development instructions updated.

## Testing and risks
Focused validation exercises actual native controller, 200,000 deterministic placements, migration, independent ownership, full-reserve stock grant flag, disabled module, held key, missing assets, shader-mask data (not shader execution), CPU wheel header with mock stock art, GPU-cache adapter with mocked resource backend, existing sound definition parser, byte comparisons against original PNG/OGG. Native syntax checks run on five C files. Full renderer build cannot run because root asset headers and SDL3 SDK are unavailable. World billboard rendering, clipping, real texture upload, final flash/smoke presentation and audio need local tests. Existing stock culling dimensions/notice metadata may remain host-based. Cheats or external systems granting native ownership directly bypass the new pickup classifier. Save classification requires same map and settings; changing distribution or availability can change remaining pickups. No separate persisted world identity or per-map custom actors. Original assets retained under prior credits and no public redistribution permission verified.

## Local acceptance
1. Enable WCF and M16; set pickup chance 100%, start/restart a map with a map Chaingun; verify M16 art and pickup message, M16-only cycling, shared bullets.
2. Set 0%, acquire an original Chaingun (or a native monster drop); verify both cycle on 4 and no extra ammunition. Test full bullet reserve.
3. Verify wheel remembers the selected variant, name/icon in visor, save/load both ownership combinations, WCF disable/re-enable. Verify previous WCF 1.0 saves load.
4. Inspect recovery, flash bloom, smoke, native/MK-II hand lighting and original weapons. Restore 25% distribution.

Commit: `Separate WCF pickups and refine M16 presentation and save migration`
