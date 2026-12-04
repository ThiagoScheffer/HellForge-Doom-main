# HELLFORGE — WCF 1.2 + 1.3: Bolt Rifle & Cranium Shaker

## Objective and admission

Build on the locally accepted WCF 1.1 source baseline. Admit only Low-to-Medium complexity candidates. Bolt Rifle: Low–Medium, original bounded firing/recovery presentation and existing native single-shot action. Cranium Shaker: Medium only with stock Shotgun action and pump presentation; reject its scripted loading counter and dry-fire state. UAC Plasmatic Rifle and Plasma Pipebomb remain excluded. No changes to native ownership/weapon IDs, `player_t`, ammo enum, actors, command encoding, save serialization or GPU pipeline.

## Registry and acquisition

Permanent IDs: 1 M16 (unchanged native Chaingun controller), 2 Bolt Rifle (Chaingun host), 3 Cranium Shaker (Shotgun host). The same central registry drives F4, the existing asset bank, world pickup artwork, modern HUD, wheel, category ring and sound pack discovery. Key 4 cycles owned Chaingun/M16/Bolt Rifle; key 3 cycles owned Shotgun/Cranium Shaker/SSG (commercial Doom). No phantom stock ownership while an available alternative alone owns its host. Existing safety fallback remains when disabled or assets unavailable. Master defaults off; all individual modules default on.

The WCF 1.1 deterministic classification is shared by all enabled alternatives on a native pickup type: at 25% total, expected map Chaingun distribution 75% stock, 12.5% M16, 12.5% Bolt if both modules are available; Shotgun 75% stock / 25% Cranium. No additional RNG consumption or ammo grant from conversion. Monster drops stay stock. Configure 100% and disable the other alternatives to force a specific eligible map pickup for testing; set 0% to acquire stock separately. Changes affect uncollected placements as in 1.1.

## Native adaptation and presentation

- Bolt Rifle uses the native pistol action (with native Chaingun ownership and clip reserve) and the source's fixed fictional 75 base game damage, subject to existing native hit processing. Stock aim/collision path; no new game damage subsystem. Reuse S_PISTOL2/3/4 with per-instance overrides, never change global state definitions. 13 view frames plus pickup, 43-tic firing/recovery timeline to refire, bolt sound cue, stock host raising/lowering. The original custom RifleBullets, ammo artwork/pickups, quake and custom puff are excluded. The underlying native state chain returns to host ready after a recovery, even if the module was disabled during it. Custom DEH patches changing that borrowed state graph are not verified.
- Cranium Shaker uses existing native Shotgun fire/animation timing and current host Slug support. Source idle, firing and pump art plus original pickup and fire/cock cues. No custom reload state machine, independent magazine, six-shot reload counter or dry-fire behavior. Source reload and dry-fire assets are preserved but unused. The source artwork contains embedded text; original PNG bytes/offsets are retained, so final framing and text visibility require local review.
- Optional state/tic pose tables, up to 58 pose entries plus the six original frame slots, per-instance timing overrides, optional audio cue and short wheel label. All specific definitions stay in module directories. Cache keys now reserve 64 entries per module, unique within the existing runtime image cache. Missing required frame disables only its own module. Null unused legacy firing slots are accepted. Original M16 animation/behavior unchanged.
- All modules share existing emissive muzzle-mask, weapon smoke, bob, interpolated native pose, pickup/HUD/wheel, equipment-vision and named audio infrastructure. No shader regeneration. No independent advanced Fluid Weapons controller. The wheel has native host sectors with remembered alternatives, not a new sector per weapon. Some native notices still use host identity. Optional module audio requires existing named sound availability and Fluid Sounds enabled; stock fallback for firing sounds.

## Persistence and compatibility

WV01 v2 stays 75 bytes; v1 migration stays supported. New permanent IDs fit existing 32-bit mask. Save during animation uses existing native psprite state and remaining tic serialization. Unknown IDs are recoverable; missing modules fall back. No new actors or native structure changes. Single-player accelerated Doom only. New archives contain assets and normalized SNDINFO, no executable scripts. Original source credit retained; redistribution permissions not established.

## Acceptance

1. Extract combined patch over WCF 1.1. Build cleanly; shaders unchanged. Launch with existing `-wcf-root` repository path.
2. In F4 → Mods → Weapon Categories, enable master and desired module. Use 100% pickup chance with only one Chaingun alternative enabled at a time to test deterministic acquisition. Restore 25% after testing.
3. Verify original and alternative world art, pickup messages, visor and wheel, category cycling, no uncollected stock selection, shared ammo, missing assets and disabled-module fallback.
4. Inspect Bolt cycle, single-shot native action, bolt cue, pause/menu behavior, state transitions and save/reload mid-recovery. Verify Cranium native shot/pump/cue, stock and Slug behavior if enabled, SSG/Hellfire unchanged. Check all original weapons with WCF disabled.
5. Run `python tests/validate_weapon_categories.py --ubsan` on supported GCC/G++ environments. New multi-module fixture links production psprite stepping and uses isolated mocked action callbacks; actual live hits, GPU, audio and complete executable require local testing.

## Validation and limitations

See `WCF_1.2_1.3_validation.txt` for actual test output. Five native syntax checks, prior 200,588 native assertions, new 200,134 multi-module assertions, six executable fixtures total, parser resolution and original asset comparisons passed under the focused suite. Mocked action callbacks are not end-to-end damage tests. The source archive lacks root `assets/keyhands/images.h`, SDL3 and complete third-party headers; full accelerated renderer compilation could not be completed. Local gameplay and hardware visual alignment remain outstanding. No source changes made to rejected modules.
