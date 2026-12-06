# Weapon Categories Expansion 1.2 — Bolo Twin Impact & Cut Marks

Updated: 06 December 2026, 16:57:38 NZDT (Auckland, New Zealand)

## Baseline and installation

Apply over Weapon Categories Expansion 1.0 and SRSG Doom 1 Hotfix 1.1, in the local repository. The affected existing files were matched byte-for-byte to the original supplied source archives plus the sequential delivered patches. The ZIP contains only 11 changed/new source/test files and this report, preserving repository-relative paths. Run `Build-Hellforge-V2.bat`. No shader source, generated mask files, external PK3, WCF host, F4 configuration schema or save schema changes.

## Requirements and decisions

- One trigger and one Bolo reserve debit now dispatch two closely separated fictional native game traces. One sound, attack state, muzzle flash, Arcade_Shot call and weakpoint discharge context remain authoritative. Total potential unmodified base damage stays 45 (22 + 23). A missed trace contributes no damage. Weakpoint modifiers and per-trace native damage/impact/surface behavior may differ from the old single 45-damage hit; two impacts do not mean two ammunition debits. Firing cadence remains unchanged.
- Bolo bleeding continues to use the existing species tiers and settings. Both contacts share the same discharge ID, so a surviving monster cannot escalate twice from one trigger. Separate eligible monsters can each receive their own status. Subsequent separate discharges can still escalate.
- Cut marks are a presentation effect, not a new wire projectile, connecting collision segment, extra attack, physical incision or geometry-removal system. Each validated contact can receive its own elongated cut-shaped mark; marks can overlap. No cut is drawn across empty space between separated contacts. This is a deliberately restrained interpretation of the requested paired ammunition mechanic.
- Walls: the native damaging Bolo trace selects a procedural 17 x 9 alpha cut mask in the existing Fluid Weapons decal manager (Gun Impacts enabled). The mask is shaded dark and tapered, using the existing palette/texture pipeline; the original imported/generated masks remain untouched. Bolo contacts use the actual linedef contact location instead of the offset puff. The decal is clipped to its contacted wall section and does not wrap around an unhit corner. Existing moving-wall anchors, edited-support rejection, 512-record shared budget, 56-second fade start and 60-second lifetime remain. Floor/ceiling and mesh-only SOLID contacts retain existing impact fallback; a persistent cut on arbitrary mesh surfaces is not implemented. No additional geometry deformation is requested by the effect. The ordinary native impact callbacks still run.
- Monsters: `Wound::Kind::Bolo` uses the existing sprite attachment, remapping, palette and opaque mask pipeline when Wound Holes is enabled. A dark recessed center, ragged edges and a broken lip/stain replace ordinary round wounds for these contacts. The original head/eye guards, biological policy and per-actor 10-wound budget remain. Verified stock Cacodemon/Pain Elemental body pixels can receive Bolo cuts outside protected eyes; ordinary wound behavior is unchanged. Bloodless/unsupported artwork, protected regions, voxel paths, exhausted wound budget or unsuccessful sprite attachment can omit the cut. The existing death/removal/load lifecycle clears living wounds; corpse-cut persistence is not added. Bolo cut selection is independent of the enhanced-bleeding switch.
- No changes to Birdshot, other ammo reserves or SRSG Doom 1 ownership/rotation; no new persistent records or save extensions. No extra gameplay RNG is introduced by choosing the paired trace offsets or generating the cut mask (the underlying native hits and existing impact handlers may consume their normal RNG).

## Verification performed in this environment

| Check | Result |
|---|---|
| `bash tests/run_srsg_native_test.sh` | Passed |
| `SANITIZE=1 bash tests/run_srsg_native_test.sh` | Passed (UBSan) |
| GCC C syntax check for `p_pspr.c` and `p_map.c` | Passed |
| `python tests/srsg_assets_test.py` | Passed (M16 and SRSG existing archives, offsets, checksums, sound mappings) |
| Direct C++ syntax check of `platform/scene3d/wounds.cpp` | Blocked by missing `SDL3/SDL.h` |
| Full Windows/MSVC build and GPU/in-game acceptance | Not performed |

The native fixture links actual WCF, ammo and weakpoint implementations; it checks shared damage constants, generated mask coverage, shooter-specific Bolo detection with bleeding on/off, reset on end of discharge, same-target deduplication and separate-target bleeding. End-of-discharge uses an empty-world fixture with fail-fast stubs for unneeded world/actor services. The test does **not** run actual hitscan traversal, renderer attachment, Vulkan or the full A_FireShotgun path. Existing Doom 1/II selection and save tests remain in the same test. The implementation was reviewed against the full relevant source sections. Full renderer compilation is not claimed.

## Local acceptance checklist

1. Build the local source and launch Doom 1 with Weapon Categories, Fluid Weapons, Fluid Ammunition, Gun Impacts, Wound Holes (prefer Deep Wounds for comparison), and Progressive Bleeding enabled. Obtain SRSG and select Bolo.
2. Fire once at a broad wall: one Bolo round should disappear; inspect two nearby contact marks, each elongated rather than circular, without a connecting mark across an opening. Wall marks should respect edges, moving surfaces, destruction and fade. Test ordinary linedefs in both standard and SOLID map mode. Mesh-only SOLID contacts may retain normal impact FX.
3. Hit a durable biological monster: inspect attached recessed cut artwork while it moves and turns. When both traces hit the same eligible survivor, verify a single bleeding tier application per discharge. Next trigger can escalate a heavy-bleed target. Check two different eligible targets when contacts separate. Check that bloodless species do not acquire ordinary biological cut effects.
4. Disable enhanced bleeding and verify that cut presentation still works; disable Wound Holes/Gun Impacts and verify their respective new cut effects are suppressed. Test Birdshot, Slug, Hellfire and non-SRSG weapons for original behavior. Check save/load and level changes for stale marks.
5. Repeat on Doom II; verify SRSG still occupies the regular shotgun host, and SSG availability and ammo modes remain independent. Verify both contacts use expected native damage and one firing audio/animation cycle.

## Changed/new files

- `duct-tape-doom-main/linuxdoom-1.10/p_bolo_rules.h`
- `duct-tape-doom-main/linuxdoom-1.10/p_pspr.c`
- `duct-tape-doom-main/linuxdoom-1.10/p_weakpoints.h`
- `duct-tape-doom-main/linuxdoom-1.10/p_weakpoints.cpp`
- `duct-tape-doom-main/linuxdoom-1.10/p_local.h`
- `duct-tape-doom-main/linuxdoom-1.10/p_map.c`
- `duct-tape-doom-main/platform/bolo_cut_art.h`
- `duct-tape-doom-main/platform/scene3d/wounds.cpp`
- `duct-tape-doom-main/platform/scene3d/fluid_effects.inc`
- `duct-tape-doom-main/tests/srsg_native_test.cpp`
- `duct-tape-doom-main/platform/scene3d/impacts.cpp`
- `docs/changes/WEAPON-CATEGORIES-EXPANSION-1.2-BOLO-CUTS.md`

## Commit

`feat(weapons): add paired Bolo impacts and cut decals`
