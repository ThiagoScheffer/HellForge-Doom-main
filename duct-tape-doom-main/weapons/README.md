# Weapon Categories Framework (WCF) 1.0

A small, statically registered extension to existing Doom weapon categories. It is not a DECORATE/ZScript runtime or a general-purpose weapon inventory.

## Player setup

1. Keep `weapons/` beside `linuxdoom-1.10/` and `platform/` in the HELLFORGE repository. Do not pass the normalized weapon pack to the native WAD/PK3 loader.
2. Launch from the repository root, or add `-wcf-root "<absolute path to HELLFORGE root>"` to the existing engine arguments if the launcher runs from another working directory. The argument points to the root, not the PK3 or `weapons/` folder.
3. In F4 → Mods → Weapon Categories, enable the master switch and Vanilla M16. Master default is off; installed module options default on.
4. In a single-player Doom game with accelerated rendering, collect an original map-placed Chaingun. This gives the usual native pickup and unlocks M16 (no additional bullets). Existing owners may need to collect another eligible map pickup. Monster drops do not grant modules.
5. Select key 4; release and press key 4 again to cycle between owned Chaingun/M16. Wait for the normal lower/raise transition. Holding the key does not repeatedly cycle. Returning from another category restores the remembered variant for its host.
6. Disable the individual option or master switch to use original art/controller. Unlocks are retained; re-enable restores availability. Missing artwork disables that module and is reported in the log. Restart after installing or repairing assets. Sound failures use the native sound.

## Current scope

M16 has its own artwork and optional original firing audio, but shares the native Chaingun controller and bullet reserve. It does not reproduce the imported DECORATE's firing sequence, damage branches, custom puff, ammo grant, alternate muzzle branches or independent world pickup. Native Chaingun settings apply to both. The normal world pickup sprite and weapon wheel still identify the native host. Visor/modern HUD shows M16 name/icon and the shared bullets. Vanilla/Fluid hand lighting and native bob/lowering/raising are reused; Fluid-specific layered barrel animation/smoke is not ported to M16. No new shaders are needed.

## Module files and engine boundary

- `weapon_definition.h`: small C-compatible descriptor ABI.
- `registry.h`: registered stable IDs and category enumeration, original weapon IDs unchanged.
- `m16/`: original resource payloads, normalized PK3, static definition, credits and asset hashes.
- `linuxdoom-1.10/p_weapon_categories.{h,inc}`: native ownership, cycling, safe transition commit, sound callback and WV01 save footer.
- `platform/scene3d/weapon_categories.inc`: separate texture bank per module; GPU image cache reuses existing machinery.
- The F4 module list and enable flags are generated from the same registry. Add a module descriptor and one registry entry instead of adding a dedicated menu or new core IDs.

The WV01 footer is 67 bytes (for four native players), written last and read first. It stores a stable 31-bit module ownership mask, one selected module per native host and pending selection information. Old saves default to native weapons; missing IDs remain recorded and resolve to original host. New saves are not guaranteed readable by an older binary that does not know WV01. Network/LAN, demo playback/recording, deathmatch and Arcade bypass WCF. Native ownership remains authoritative for each host; there is no independent weapon inventory.

Run `python tests/validate_weapon_categories.py --ubsan` (GCC/G++). `--original /path/VanillaM16.zip` additionally byte-compares the original eight PNG/OGG payloads.
