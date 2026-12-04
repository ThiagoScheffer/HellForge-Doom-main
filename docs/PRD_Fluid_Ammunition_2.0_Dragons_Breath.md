# HELLFORGE — Fluid Ammunition 2.0: Dragon's Breath

## Scope and baseline
This patch extends the fictional DOOM gameplay alternative-ammunition subsystem. Extract over the root of the latest supplied source tree. No earlier production patches were applied. Input archive SHA-256:

- linuxdoom-1.10.zip: `98122adecf1f777e8201bdf60dd75184a514e207ba827f6897eebc7a1f84c666`
- platform.zip: `348ce71e1f29dbf35f0da3cd52446dd9f8d21829ff706c0a5504952897d2f9d1`

## Requirements and implementation
- Keep existing Buckshot=0, Slug=1; add Hellfire=2. Weapon-specific selection and reserves remain outside native player and actor structures. Ordinary Shotgun retains Slug; Super Shotgun owns Hellfire. Other weapons unaffected. Switch using existing alternate input, commit at tic 26 of a 60-tic SSG transition; require fire release and cancel on weapon change/death. Reuse SSG break-action, open/load/close audio, two existing casing layers with optional orange art. Existing Slug selection and supply remain independent.
- Default reserve 12, backpack 24; two Hellfire units per discharge; backpack grants six; deterministic map shell-box bonus of four at 5%. Existing ordinary shells and Slug reserves remain intact. No new native ammo enumeration or actor type. Feature is single-player DOOM II/commercial only, requires Fluid Weapons, Fluid Ammunition, available alternative-ammo artwork and required SSG frames. Fluid Ammunition master remains opt-in.
- Fictional short-range native game trace fan; distinct target cap four per discharge, hit deduplication. Use native collision/protection, attribution and damage/death processing, without normal pellet anatomical processing. Status records bounded to 128. Independent thermal damage, two-second temporary blindness for susceptible actors, five-second burn, three-second smoldering. Repeat hits refresh timers without independent stacking; cooldown cadence remains continuous. Preserve melee reactions and native movement checks; no new ranged attacks or acquisition while blinded; already committed attacks may complete. Resurrection/removal clears status; source removal clears attribution reference. Status persistence includes burned corpses. No changes to shared state tables, player_t, mobj_t or NUMAMMO.
- Abstract game balance tiers (direct damage / additional per-second burn): resistant 25/0, reduced 40/5, moderate 75/12, high 100/22, very high 110/25. Resistant: bloodless and supernatural Abyssal IDs DarkLostSoul, BloodyLostSoul, Ghoul, HellRevenant; DemonMarine uses biological base. Reduced: Arachnotron, Spider Mastermind, Arch-vile, Cyberdemon (no blindness on Cyberdemon); moderate: Baron, Hell Knight, Pain Elemental; high: Imp, Demon, Spectre, Cacodemon, Mancubus; very high: ordinary humanoid zombies and DemonMarine. Subject to native gameplay balance/protection. Reduced blindness lasts half nominal.
- Cosmetic pixel flames, muzzle particles, steam outdoors in rain, residual smoke, orange local lights and existing heat haze. Use existing charred sprite conversion for late burning and corpse appearance. Thermal HUD and scanner status, orange ammo count and optional tagged reward artwork. No added GPU pass, texture dependency or uniform layout. No new shader compilation required.
- Optional Common DROPITEMS conversion default off: only selected shell rewards become tagged Hellfire pickups; four units, no extra item or RNG draw and no weighting change. If Hellfire disabled, native ordinary shell pickup fallback. No new item actors.

## Configuration (F4 > Fluid Weapons > Fluid Ammunition)
| Key | Default | Range / purpose |
|---|---|---|
| hellfire_enabled | 1 | under existing opt-in master |
| hellfire_capacity | 12 | 4–24; backpack doubles |
| hellfire_chance | 5 | 0–25 percent map shell-box bonus |
| hellfire_burn | 5 | 1–8 seconds |
| hellfire_blind | 1 | enable temporary blindness |
| hellfire_blind_duration | 2 | 0.5–4 seconds |
| hellfire_char | 1 | charred sprite appearance |
| hellfire_visuals | 1 | bounded thermal particles and lights |
| hellfire_steam | 1 | rain steam |
| hellfire_drop | 0 | Common shell reward conversion |

## Persistence
FA01 (15 bytes with four players) remains the prefix; optional FA02 suffix (4116 bytes) contains independent reserve/mode and 128 status records, native saved-actor indices, validated timer bounds and framed footer. No in-progress weapon switch serialized (existing behavior). Old FA01 saves restore Slug reserve and mode. DR02 retains DR01's 1608-byte layout and adds an allowed tagged shell reward ordinal; emits DR01 when no new tag needed. Existing DR01 and AB01–AB04 formats remain supported. New-format saves are not promised readable by previous executable versions. Settings remain in existing configuration rather than new native player records.

## Validation
Run `python tests/validate_hellfire.py` or `python tests/validate_hellfire.py --ubsan` with GCC/Clang compatible compilers. Six executable fixtures pass under UBSan: native ammunition/status, animation, all five creature paths and native reward lifecycle, weighted reward selection, night/weather and reward visual profiles. Eleven translation-unit syntax checks pass (nine C, two C++). See accompanying validation log. These are isolated fixtures with engine services stubbed where necessary, not a full gameplay simulation.

## Native acceptance checklist
1. Clean native rebuild using complete local repository and SDK; enable Fluid Weapons and its existing PK3, Fluid Ammunition, Hellfire. Use a commercial DOOM WAD. No shader regeneration needed for this patch.
2. Acquire backpack or map shell boxes (temporarily set bonus chance to 25% for testing). Verify independent orange HUD reserve, 12/24 defaults, two units consumed; ordinary shells untouched. Test empty reserve, switching during fire hold, cancel by changing weapon, reload/ejection and switching back to Buckshot. Verify regular Shotgun Slug remains independent.
3. Test short-range fictional effects on susceptible and resistant creatures, obstruction, multi-target cap, duration, repeat hits, blindness recovery, existing attack recovery, corpse appearance and resurrection. Verify ordinary enemies and all five Abyssal variants retain normal policy outside the status.
4. Verify flame particles, local lighting, existing heat haze, rain steam, scanner and software HUD (where supported). Test feature disabled and settings individually.
5. Enable optional Common DROPITEMS conversion, test tagged shell reward, no extra ordinary ammo, save/reload before collection, disable Hellfire and confirm normal fallback. Confirm ordinary map item statistics remain unchanged.
6. Save/reload with both reserves and active status; load legacy FA01/DR01/AB saves. Test actual SOLID collision, WAD artwork and performance.

## Decisions / limitations
- Implemented stable IDs and per-weapon control, not a fully data-driven arbitrary-ammo registry. Additional ammunition types require code changes.
- Charring uses existing sprite art stages (not continuous melting geometry, new cracks or dissolving silhouette). No dedicated visor thermal-refraction effect; existing scene heat haze only. No environmental fire propagation or weather-based damage changes. Uses existing sound and artwork, not a new weapon/audio asset pack.
- Optional loot conversion is a tagged existing shell pickup, not an additional independent loot weight. Supply uses existing pickups rather than new map thing types.
- Full renderer compilation attempt fails at missing SDL3 SDK; classic HUD syntax attempt fails at missing external helmet artwork header. Root build configuration, IWAD, full PK3 assets and generated native shaders unavailable. Full native gameplay, actual collision/placement, end-to-end save migration, final appearance and performance remain unverified. No new shader code is changed.
