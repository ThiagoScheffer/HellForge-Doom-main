# Instructions for Codex / weapon module changes

## Mandatory admission gate

Assess complexity before implementing. Only Low or Medium complexity candidates are eligible. Reject High and Very High. If a candidate requires new engine infrastructure, first propose a bounded simplification; otherwise exclude it. The UAC Plasmatic Rifle and Plasma Pipebomb are explicitly excluded. Do not revive them without a new user decision.

A module must use an existing selection category, native host identity, existing ammunition type and reviewed native gameplay path. No new player_t fields, weapon enums, command/demo encoding, custom inventory, dynamic code loader, DECORATE/ZScript interpreter, additional rendering passes or arbitrary slot mapping. Keep original gameplay untouched when the framework is disabled. Never let cosmetics or audio determine ammo use or combat outcomes. WCF 1.1 is single-player only.

## Add / change / remove

1. Inspect actual archive contents, credits, offsets, audio and scripted states. Record the admission decision and any behavior that will not be ported. Verify asset redistribution rights before publication.
2. Keep module-specific definitions, artwork, sounds and documentation under `weapons/<module>/`. Normalize resources into a PK3 with unique logical sound paths and no executable scripts. Do not load it through the native WAD loader. Preserve the original PNG grAb offsets.
3. Add a permanent ID in range 1..31 in the module definition and register it once in `registry.h`; never reuse a removed ID. Use stable unique graphics.cfg option keys beginning `wcf_`. F4 options are registry-generated. Use the existing host states, not new native states. If the six-frame adapter is insufficient, assess the change before extending it; do not silently introduce a new gameplay framework.
4. Reuse the native category ring, deterministic pickup conversion, separate stock ownership and normal lowering/raising, shared ammo, renderer image cache and existing effects. Missing assets disable the affected module. Keep native fallback available. Grant normal host pickup ammo once. Do not add new pickup actors or custom ammo. Use original map placement and actor class to classify pickups; renderer and gameplay must use P_WcfPickupVariant. Preserve WV01 v1 migration and v2 module-only ownership.
5. Remove a module by unregistering it and removing its own directory. Keep its ID reserved forever; unknown saved ownership is preserved but selection falls back to the native host. Do not modify other module records.
6. Run `python tests/validate_weapon_categories.py --ubsan`. Extend native fixtures for any new module, test stock-only categories, disabled/missing modules, save/load, pending switches, shared ammo, map/death lifecycle and renderer cache. Test actual SDL renderer, asset loading, audio and gameplay locally before claiming full integration.

## Current registered IDs

- 0: original native weapon (not a module)
- 1: Vanilla M16 (host Chaingun; Low complexity presentation-first adaptation with independent acquisition)

Future Bolt Rifle and Cranium Shaker remain candidates only, subject to admission review. No other weapon modules are installed.
