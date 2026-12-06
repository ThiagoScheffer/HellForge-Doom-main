# Weapon Categories Expansion 1.0 — PRD and implementation report

**Project:** DOOM: HELLFORGE  
**Implementation timestamp:** 2026-12-06 15:57:48 NZDT (Pacific/Auckland)  
**Status:** Source implementation complete; focused tests passed; Windows build and runtime acceptance pending.  
**Baseline:** User-uploaded `duct-tape-doom-main(1).zip` and `platform(20261205-200052).zip`; `README(20261205-200654).md` is the supplied main README (documented build 2026.11.15.6, source update 2 December 2026).  
**Assets:** User-uploaded `M16(1).wad` and `SRSG(1).pk3`.

## Objective and scope

Implement the approved weapon-category expansion without replacing the existing native weapon controller or introducing another general weapon inventory. Preserve existing weapon IDs, native ammunition behavior for unrelated weapons, and compatibility guards. The README documents the original Fluid Weapons and Fluid Ammunition foundations; the uploaded code, rather than the README alone, establishes WCF, Hellfire and the current bleeding implementation.

## Implemented behavior

| Feature | Implementation |
|---|---|
| Dual Berettas | Remove module ID 5 from the semi-auto predicate; keep ID 6 (UAC Sniper) semi-auto. Existing shot parity, bullets, presentation and sound remain. |
| M16 | Replace artwork only, mapping idle and the two firing PNGs onto the existing five presentation frames, with idle reused for recovery. Preserve original sound, native host, identity and pickup mechanism. Use source PNG offsets and updated flash rectangles. |
| SRSG | Register independent WCF module ID 9, using the existing `wp_supershotgun` host and shotgun category. Stock shotgun, SSG and SRSG remain distinct selections when owned. Use existing deterministic weapon pickup conversion; no new native weapon enum. |
| Birdshot | Default SRSG profile: ten hitscan pellets, 5–10 base damage per pellet, two ordinary shells, faster module-specific state timing. Stock native hit tracing and spread remain. |
| Bolo | Independent reserve; 12 default capacity, 24 with backpack; one Bolo round per discharge, 45 base direct damage, slower module-specific firing cycle. Right-button selection uses existing alternate-ammunition mechanism. No new travelling projectile. |
| Bolo acquisition | Deterministic map shell-box bonus (default 5%, four rounds); backpack grants six; existing limits respected. No standalone map ammo actor introduced. |
| Presentation | SRSG artwork, fire/reload audio and dedicated module presentation; burgundy Bolo icon, labels and reserve in supported HUD modes. Original ricochet code, model and physics are not imported. |
| Settings | `bolo_enabled`, `bolo_capacity`, `bolo_chance`, `bolo_artwork`, `bolo_bleeding`, using existing Fluid Ammunition and Weapon Categories prerequisites. |
| Persistence | Add optional FA03 version 1 extension for Bolo reserve and mode; FA01/FA02 retained. Older saves initialize Bolo to zero/default Birdshot. WCF ownership uses existing persistence. |

### Biological effect

A confirmed Bolo hit that reduces a surviving eligible monster's health uses the existing progressive bleeding status and native attacker attribution. Lower-tier humans (Zombieman, Shotgun Guy, Chaingunner, Wolfenstein SS), Imp and Pinky receive Tier 3. Cacodemon, Pain Elemental, Hell Knight, Baron, Mancubus and Arch-vile receive Tier 2, escalating to Tier 3 on a further qualifying hit. Existing severe bleeding can be refreshed without introducing another damage stream or resetting the active damage tick. Existing bloodless, non-biological, unsupported/custom and mechanical exclusions are respected. Disabling either progressive bleeding or Bolo enhanced bleeding disables this special effect. Ordinary native direct damage remains. The existing bleeding defaults and other weapon profiles are unchanged.

### Isolation and technical choices

- Resolve Hellfire and Bolo eligibility by active WCF module and native host, not host alone; preserve distinct reserves and selected modes. Cancel switching if the relevant weapon changes.
- Retain stock hitscan spread rather than emulate ZScript-specific horizontal and vertical spread; this is an implementation choice. Bolo is hitscan with slower cadence, not a slower physical projectile. The SRSG uses its firing sound for both profiles.
- Use module-local state timing rather than editing shared Super Shotgun state tables. Bolo uses a slower timing profile; precise sustained rate remains a runtime acceptance item.
- Keep stock SSG-only frenzy/face-quota mechanics out of SRSG's separate firing profile; ordinary native combat handling remains. No new weapon slot, shaders, global damage-over-time tuning or general ZScript interpreter.
- Preserve supplied artwork attribution and checksums. Contributor credits do not by themselves prove redistribution rights; verify before publication.

## Verification

Run from `duct-tape-doom-main/` on a GCC/G++ environment with Python 3:

```sh
bash tests/run_srsg_native_test.sh
SANITIZE=1 bash tests/run_srsg_native_test.sh
python tests/srsg_assets_test.py
```

The focused native test passed in optimized and UndefinedBehaviorSanitizer configurations. It exercises actual native WCF, ammunition and bleeding implementations using fixtures: selection/ownership, independent reserves and mode isolation, switching cancellation, deterministic bonuses, capacity, compatibility guards, FA03 and old/invalid/truncated records, dual alternation and sniper semi-auto, species and confirmed-hit bleeding escalation. It is not a full firing-loop or runtime engine test. The asset test passed archive integrity, SHA-256, PNG chunks/offsets, OGG signatures and sound-definition parsing through the real parser. It does not establish GPU appearance or actual OGG playback.

Changed native firing, player/pickup, trace, enemy, video, ammunition and weakpoint compilation units passed focused GCC/G++ syntax/object checks. Classic status-bar compilation is blocked by missing `assets/helmets/faces.h` in the uploads. The complete launcher, Windows build configuration, renderer dependencies, original full test tree and commercial IWAD are not available here. Consequently full native linking, MSVC build, Vulkan rendering, original regression suite, and gameplay testing are **not** claimed. No shader regeneration is required by this patch.

## Local acceptance checklist

1. Apply this delta to the matching committed local source; keep a clean baseline. Rebuild Windows with `Build-Hellforge-V2.bat`, then run the existing local tests. Confirm the launcher packages the new `weapons/srsg/assets.pk3`; if the local launcher has a fixed asset manifest, update it locally. The unavailable launcher is not modified here.
2. With Weapon Categories and Fluid Weapons enabled, acquire both SSG and SRSG variants and the regular shotgun. Cycle slot 3 and the wheel; verify all three selections, pickup behavior, switching and save/reload. Verify disabled-feature and unsupported-mode fallbacks.
3. Hold attack with Dual Berettas: alternating shots, one bullet each, no stuck firing or fire with empty reserve. Release attack and confirm normal stopping. Check the UAC Sniper stays semi-auto.
4. M16: idle, firing and recovery alignment across resolutions; inspect flash emission, pickup sprite, audio and existing gameplay. Adjust offsets only if visual acceptance shows a need.
5. SRSG: hold fire, switch weapons during animation, test zero/one/two shells, empty Bolo, firing/reload sound and timing; compare both modes with stock shotgun/SSG. Confirm no Hellfire bleed-through or unexpected SSG-only effect. Verify actual cadence in the running engine.
6. Enable Fluid Ammunition and Progressive Bleeding. Verify Bolo box and backpack grants, capacity, right-button switching, independent mode/reserve persistence, Classic/Modern/Speedrun HUD and artwork. Verify Bolo on eligible living monsters, larger-tier escalation, bloodless/mechanical exclusions, damage attribution, existing bleeding tick persistence and no bleed when disabled. Test saving with active bleeding and with older save files.
7. Check original Slug, Hellfire and Plasma behavior; run compatibility and existing regression suite. Record gameplay results before calling the release stable.

## Proposed commit

`feat(weapons): expand shotgun category with SRSG birdshot and bolo`

## Delta manifest

The delivery contains only modified/new files relative to the uploaded source. Paths below are repository-relative. All outer archive timestamps are Pacific/Auckland local time.

- `docs/changes/WEAPON-CATEGORIES-EXPANSION-1.0.md`
- `duct-tape-doom-main/linuxdoom-1.10/p_ammunition.cpp`
- `duct-tape-doom-main/linuxdoom-1.10/p_ammunition.h`
- `duct-tape-doom-main/linuxdoom-1.10/p_bolo_rules.h`
- `duct-tape-doom-main/linuxdoom-1.10/p_enemy.c`
- `duct-tape-doom-main/linuxdoom-1.10/p_inter.c`
- `duct-tape-doom-main/linuxdoom-1.10/p_map.c`
- `duct-tape-doom-main/linuxdoom-1.10/p_pspr.c`
- `duct-tape-doom-main/linuxdoom-1.10/p_weakpoints.cpp`
- `duct-tape-doom-main/linuxdoom-1.10/p_weakpoints.h`
- `duct-tape-doom-main/linuxdoom-1.10/p_weapon_categories.h`
- `duct-tape-doom-main/linuxdoom-1.10/p_weapon_categories.inc`
- `duct-tape-doom-main/linuxdoom-1.10/st_stuff.c`
- `duct-tape-doom-main/linuxdoom-1.10/v_video.c`
- `duct-tape-doom-main/linuxdoom-1.10/v_video.h`
- `duct-tape-doom-main/platform/scene3d.h`
- `duct-tape-doom-main/platform/scene3d/modern_hud.h`
- `duct-tape-doom-main/platform/scene3d/scene.cpp`
- `duct-tape-doom-main/platform/scene3d/weapon.cpp`
- `duct-tape-doom-main/platform/settings_panel.cpp`
- `duct-tape-doom-main/tests/run_srsg_native_test.sh`
- `duct-tape-doom-main/tests/srsg_assets_test.py`
- `duct-tape-doom-main/tests/srsg_native_test.cpp`
- `duct-tape-doom-main/weapons/dual_berettas/definition.h`
- `duct-tape-doom-main/weapons/m16/ASSET_SHA256.txt`
- `duct-tape-doom-main/weapons/m16/CREDITS.md`
- `duct-tape-doom-main/weapons/m16/assets.pk3`
- `duct-tape-doom-main/weapons/m16/definition.h`
- `duct-tape-doom-main/weapons/registry.h`
- `duct-tape-doom-main/weapons/srsg/ASSET_SHA256.txt`
- `duct-tape-doom-main/weapons/srsg/CREDITS.md`
- `duct-tape-doom-main/weapons/srsg/assets.pk3`
- `duct-tape-doom-main/weapons/srsg/definition.h`
