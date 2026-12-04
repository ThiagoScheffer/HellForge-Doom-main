# WCF 1.4 — Cranium Shaker removal

## Scope
User rejected Cranium Shaker on visual quality grounds. Remove it permanently from the active registry, F4 settings, pickup classification and category cycling. Retain the M16 and Bolt Rifle modules and all shared animation infrastructure unchanged. Restore native Shotgun/SSG selection. Keep the original complexity admission rule.

## Compatibility
Reserve former module ID 3 permanently. WV01 v1/v2 loader explicitly retires ID 3, clears its selected/pending module references and converts its Shotgun routing carrier to ordinary stock ownership. Native ammo and ownership bits are untouched, as are other module records. Unknown non-retired IDs retain the prior recovery policy. Footer remains v2, 75 bytes. No shader, asset, native firing or player structure changes. Previously uncollected Shotgun pickups classify as stock.

## Installation
Extract this delta over WCF 1.3 in the repository root. Delete ONLY `weapons/cranium_shaker/` (the five obsolete module files); archive extraction cannot perform deletion. The directory is already unregistered, so the deletion is cleanup, not a runtime prerequisite. Do not remove any other weapon directories. Clean rebuild; no shader regeneration. The obsolete saved F4 setting can be ignored. The old 1.3 PRD remains a historical record.

## Acceptance
- No Cranium Shaker entry in F4 or pickup conversion, even with 100% conversion.
- Native Shotgun/SSG selection preserved. Old WCF saves with Cranium Shaker resolve to the native Shotgun and preserve ammunition.
- Category 4 and both remaining asset packs unchanged.
- `python tests/validate_weapon_categories.py --ubsan` passes (optional original archive flags for byte comparison).

## Limitations
Based on the delivered 1.3 tree, not subsequent local edits. The test fixtures use isolated native callbacks and mocked renderer resources. No complete accelerated build or live gameplay check was performed for this removal. The user must rebuild and verify locally.
