# Modular Equipment 2.1 — Lower Visor Scanner & Backpack Recharge

## Scope and baseline
Patch against the uploaded Linux Doom and platform archives plus delivered Modular Equipment 2.0. All 536 unique final baseline entries verified byte-for-byte. Subsequent local changes are not available.

## Scanner layout
- Existing position value 0 now means Lower center (previously Combat stack); value 1 Above ammo is retained for compatibility. Select Lower center in F4 > Equipment if using value 1.
- The lower-center scanner uses the actual visor layout's middle sill top and the current render dimensions, translated into the shared 320×200 HUD atlas. It anchors the bottom of the readout four logical pixels above the sill, with 11 logical pixels between rows. The same viewport geometry rules as prepareFrame are used; the HUD is still generated before prepareFrame.
- One row for ordinary health; two rows for status/ability details or reward provenance. If two rows cannot fit safely below the aim, use a single row. Hide when even one row cannot fit. When visor is disabled, reserve the lower HUD instrument area. Combat notices remain in their existing top stack, independent of scanner position.
- Existing health, target acquisition, rarity and reward labels, spectral rendering, and activation remain unchanged. No new shader or texture changes. Actual visual alignment and interactions with unusual custom HUD layouts require in-game checking.

## Backpack behavior
- Existing amplifier owners (MK-I or MK-II): any collected backpack refills to 240 seconds (8,400 tics), independent of discovery roll. No duplicate equipment grant. Active state and selected mode preserved unless upgraded. Depleted devices remain off until explicitly activated.
- Original map backpacks still have the deterministic 15% MK-II discovery/upgrade roll. Newly discovered equipment receives the existing 120-second initial charge; an upgrade from owned MK-I receives full charge. Dropped or dynamically spawned backpacks can refill an owned device but cannot discover or upgrade.
- Fully charged owners see ordinary pickup feedback unless an upgrade occurs. Refill displays BACKPACK: SPECTRAL AMPLIFIER FULLY RECHARGED; discovery/upgrade retains acquisition text. Normal ammo and capacity effects remain untouched. Feature disabled and existing multiplayer/demo restrictions remain authoritative.
- EQ01 layout unchanged. No RNG draws, gameplay-state struct changes, shader regeneration, or GPU passes required.

## Validation
Run `python tests/validate_equipment_rework.py --ubsan --mesa` (existing 2.0 suite with updated inventory and layout fixtures). Three native C units syntax-check, three executable fixtures pass with UBSan, 8,538 inventory assertions, 200,000 discovery trials (29,935 successes), 1,512 viewport/visor combinations, 20 adapted GLSL variants and executed previous vision/aura shader tests. Renderer syntax attempt stopped at missing SDL3/SDL.h; no full native executable or live HUD view validated.

## Acceptance
1. Apply patch over 2.0 and clean rebuild. F4 > Equipment > Scanner position: Lower center.
2. Aim at ordinary enemy, then an Abyssal creature with additional details, with and without visor. Verify lower-center alignment above the mask/keys and no overlap with crosshair or notices.
3. Collect backpack with partially charged, active, depleted and fully charged MK-I/MK-II. Verify 04:00 charge when owned, no automatic activation of an exhausted device, and no ordinary ammo regression.
4. Verify a backpack can still acquire MK-II with no existing device and upgrade MK-I. Save/reload after recharge.
