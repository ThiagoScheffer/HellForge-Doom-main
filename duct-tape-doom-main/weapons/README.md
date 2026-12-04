# Weapon Categories Framework (WCF) 1.1

Static native-host modules, not a general-purpose inventory or script interpreter. See AGENTS.md for the mandatory Low/Medium complexity admission gate.

## Player setup

Keep `weapons/` beside `linuxdoom-1.10/` and `platform/`. Existing M16 assets from WCF 1.0 are unchanged. Launch from the root, or set `-wcf-root "<repository root>"`. Do not pass the module PK3 to the native loader.

Enable F4 → Mods → Weapon Categories and Vanilla M16. The master defaults off. `Alternative map pickups (%)` defaults to 25. An eligible original map-placed Chaingun is now either an M16 or the normal Chaingun, never an automatic grant of both. Conversion is deterministic for the same episode, map, original placement and settings; no gameplay RNG is used. Changing the option immediately reclassifies uncollected pickups. Stock monster drops remain native. Set 100 to test alternatives and 0 to test stock pickups. The normal host pickup ammo is granted once, not an additional reward.

Key 4 cycles only between acquired variants when both are owned. A player owning only M16 uses the native Chaingun ownership bit as a routing carrier, but cannot select a separate stock Chaingun until acquiring one. Disable or missing assets permit the native host as a deliberate safety fallback. Re-enable restores retained variants. The wheel keeps its existing nine sectors and displays each host's remembered variant, rather than adding new sectors. Modern HUD and visor already use module artwork and name.

## Scope

M16 uses all five view frames, including the recovery frame, and its original pickup sprite. Firing frames use a bounded, sprite-local flash mask in the existing weapon-emission path. It also reuses Fluid Weapons firing smoke when enabled. The original host animation timing, native firing and ammunition behavior, existing dynamic lighting, bob, lowering/raising, optional named sound and equipment vision are retained. The original DECORATE branches and custom puff are not ported. The second supplied OGG is not referenced by the original SNDINFO and remains unused. Native first-acquisition combat notices can still identify the host; the normal pickup message identifies M16. No new shaders or GPU passes.

## Persistence

WV01 v2 is 75 bytes for four players, eight bytes larger than v1. It retains ownership, selected variants and pending transition records; a two-byte per-player mask distinguishes hosts acquired solely via alternatives. v1 records (67 bytes) migrate with stock ownership, and saves with no WV01 use native defaults. Unknown module IDs remain recoverable. No player_t, native actor or command changes. Older executables are not guaranteed to load v2. World pickup type is recomputed from the saved native spawnpoint, so matching settings preserve classification; configuration changes may change uncollected pickup visuals/identity. No arbitrary actor mapping or new save actor format. Single-player accelerated Doom only.

## Developer test

`python tests/validate_weapon_categories.py --ubsan` optionally accepts `--original /path/VanillaM16.zip`. Tests exercise the production native included controller and isolated asset/wheel adapters; complete SDL rendering and audio require the full project locally. Future modules must be registered once in registry.h, use a native host and existing ammo, and include pickup class/placement type and any bounded sprite-specific presentation profile in their own definition. High-complexity weapons remain excluded.
