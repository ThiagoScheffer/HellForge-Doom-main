# Instructions for Codex / weapon module changes

## Mandatory admission gate

Assess complexity before implementing. Only Low or Medium complexity candidates are eligible by default. The user explicitly approved the bounded WCF 1.5 native scope, alternating fire, paired-energy and charged-lance controllers for IDs 4–8. This is not a general admission waiver. Reject other High and Very High candidates unless separately approved. If a candidate requires new engine infrastructure, first propose a bounded simplification; otherwise exclude it. The UAC Plasmatic Rifle and Plasma Pipebomb are explicitly excluded. Cranium Shaker was removed after visual review; do not reintroduce it without approval. Do not revive them without a new user decision.

A module must use an existing selection category, native host identity, existing ammunition type and reviewed native gameplay path. No new player_t fields, weapon enums, command/demo encoding, custom inventory, dynamic code loader, DECORATE/ZScript interpreter, additional rendering passes or arbitrary slot mapping. Keep original gameplay untouched when the framework is disabled. Never let cosmetics or audio determine ammo use or combat outcomes. WCF 1.5 is single-player only.

## Add / change / remove

1. Inspect actual archive contents, credits, offsets, audio and scripted states. Record the admission decision and any behavior that will not be ported. Verify asset redistribution rights before publication.
2. Keep module-specific definitions, artwork, sounds and documentation under `weapons/<module>/`. Normalize resources into a PK3 with unique logical sound paths and no executable scripts. Do not load it through the native WAD loader. Preserve the original PNG grAb offsets.
3. Add a permanent ID in range 1..31 in the module definition and register it once in `registry.h`; never reuse a removed ID. Use stable unique graphics.cfg option keys beginning `wcf_`. F4 options are registry-generated. Use existing native states, not new native state IDs. Optional bounded pose tables (maximum 58 entries plus the six legacy frame slots) and per-instance timing overrides are available. Keep all timing and pose data in the module definition; never mutate the global states table. Borrow a native state chain only after checking its ammo, action callbacks and return-to-host behavior. Do not introduce a new general-purpose gameplay framework. The approved WCF 1.5 energy controllers are bounded native code.
4. Reuse the native category ring, deterministic pickup conversion, separate stock ownership and normal lowering/raising, shared ammo, renderer image cache and existing effects. Missing assets disable the affected module. Keep native fallback available. Grant normal host pickup ammo once. Do not add new pickup actors or custom ammo. Use original map placement and actor class to classify pickups; renderer and gameplay must use P_WcfPickupVariant. Preserve WV01 v1/v2 migration, v3 alternating parity and WE01 paid energy state.
5. Remove a module by unregistering it and removing its own directory. Keep its ID reserved forever; unknown saved ownership is preserved but selection falls back to the native host. Do not modify other module records.
6. Run `python tests/validate_weapon_categories.py --ubsan`. Extend native fixtures for any new module, test stock-only categories, disabled/missing modules, save/load, pending switches, shared ammo, map/death lifecycle and renderer cache. Test actual SDL renderer, asset loading, audio and gameplay locally before claiming full integration.

## Current registered IDs

- 0: original native weapon (not a module)
- 1: Vanilla M16 (host Chaingun; Low complexity presentation-first adaptation with independent acquisition)

- 2: Bolt Rifle (host Chaingun, Low–Medium complexity adapted single-shot native pistol action with bolt timeline and original fictional base damage; shared native bullets; no RifleBullets inventory)
- 3: RETIRED — Cranium Shaker. ID reserved; WV01 loading converts its old ownership to the native Shotgun and clears the retired selection.

IDs 1, 2, 4, 5, 6, 7 and 8 are registered. 4=AK47, 5=Dual Berettas, 6=UAC Sniper, 7=ArcWire, 8=NullPoint. ID 5 uses the separately approved deterministic backpack acquisition hook. A shared conversion probability applies per native pickup type; multiple enabled alternatives divide that chance. Do not introduce independent per-module pickup rolls or reuse these stable IDs.
