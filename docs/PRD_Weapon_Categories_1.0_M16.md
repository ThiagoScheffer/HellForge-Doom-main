# HELLFORGE — Weapon Categories Framework 1.0

## Goal

Validate category cycling with the simplest viable registered module. Preserve the native weapon IDs, ammunition, player structure, selection command format, gameplay state table and existing renderer. Allow future low/medium complexity modules without expanding the original inventory. Exclude high-complexity weapons.

## Scope delivered

- Static registry and permanent module IDs; one M16 module registered under the native Chaingun host.
- Native per-player unlock mask, selected module per host, edge-triggered key cycling and transition commit at native A_Lower. Stock-only categories are unchanged. Categories group Shotgun/SSG and Fist/Chainsaw; no new variants for those categories in this release.
- Original map weapon pickups unlock the first eligible unowned module for that host alongside the native pickup. No extra ammunition, new map objects, drop mechanics or separate inventory.
- Master F4 switch (off by default), registry-generated per-module toggles (on by default). Settings apply live; stock fallback and ownership retention. Accelerated single-player Doom only. Missing asset pack/frame disables the module; restart to retry.
- Native host firing controller with imported first-person sprite selection and optional namespaced audio. Native game balance, damage and ammunition remain unchanged. Existing world feedback, weapon movement and MK-II hand-lighting path reused. Modern/visor HUD uses the module name and pickup icon. No new shader or rendering pass.
- WV01 version 1 fixed-length explicit little-endian footer, appended last/read first. Old saves without WV01 reset to native. Unknown IDs preserve ownership but fall back to native host. New game/rebirth resets extension; ordinary map transitions retain unlocks and selected variants. Older binaries are not guaranteed to read new saves.
- Codex instructions and normalized local asset pack. No new translation units or root build manifest required for native/renderer integration.

## Intentional simplifications and limitations

The first M16 is a presentation-first native-host module, not a faithful port of the original DECORATE's three-round firing sequence, branching damage, custom puff or initial 30-bullet grant. It cannot be acquired independently of its host. Weapon wheel and world pickup remain stock. M16 has no independent Fluid Weapons layered barrel smoke, glove recoloring or emissive mask. Existing Chaingun enhancement settings affect both. Additional specialized behavior requires its own complexity review. Bolt Rifle and Cranium Shaker are not included. Plasmatic Rifle and Plasma Pipebomb are excluded.

The latest supplied source archives are the baseline; do not reapply earlier patches on top. Actual root launcher/build files, SDL3 SDK, third-party archive/image dependencies and IWAD assets were unavailable. Full native game/render build, actual palette/PNG render, sound playback, live pickup behavior, weapon transition timing and backward save loading require local validation. Isolated fixtures test production controller and adapter with stubs, not a complete engine session. No previous game regression suite is claimed to have been run unless listed in the validation log.

## Acceptance checklist

- F4 master off: stock behavior, no extra unlocks or rendering.
- F4 master on + M16 on: collect map Chaingun, verify unlock and no extra ammo.
- Press/release key 4 twice after raise completes; both variants accessible. Hold key 4 and confirm no repeated switching.
- Switch away and return; selected module persists. Test during a native attack and pending switch.
- Inspect idle/firing/raise/lower artwork, native bob, visibility under MK-II, shared combat feedback, modern HUD icon/name. Verify missing audio falls back without blocking gameplay.
- Disable/re-enable master or module, then save/load, transition map and rebirth. Load pre-WCF saves. Test absent asset pack using restart.
- Confirm original SSG, Fluid Ammunition, Hellfire and other weapon selection remain unchanged.
- Verify original gameplay when disabled in Arcade, demos and LAN; WCF is not supported there.

## Future development

Admission rule: Low/Medium only; no new engine subsystems for an individual weapon. Keep module-specific code and asset definitions centralized. Reuse native host profiles. Review Bolt Rifle and Cranium Shaker separately. Add independent gameplay only if isolated and backward compatible; never modify native states or legacy player structure merely to accommodate a candidate.
