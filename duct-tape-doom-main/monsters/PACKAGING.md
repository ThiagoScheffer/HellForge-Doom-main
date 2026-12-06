# Optional HELLFORGE monster modules — Living Darkness foundation

This directory is the native module asset root, parallel to `weapons/`. All nine local-development archives were prepared from the user-supplied packs. Source-code originality does not confer redistribution rights to third-party art or sound. Do not publicly ship the archives until rights and required notices have been cleared. The game does not execute their original scripts.

## Current module status

| Module | Stable ID | Runtime controller |
|---|---:|---|
| Abaddon | 6 | Existing |
| Azazel | 7 | Existing foundation |
| Blood Ghost | 8 | Corpse manifestation |
| Blot | 9 | Disabled; resources/catalogue prepared |
| Carrionnette | 10 | Revenant death |
| FleshWizard | 11 | Disabled; resources/catalogue prepared |
| ImpTrite | 12 | Confirmed Imp extreme death |
| SlimeWorm | 13 | Disabled; resources/catalogue prepared |
| SmallRat | 14 | Disabled; resources/catalogue prepared |

The `implemented` field in `registry.h` is a safety gate, not an end-user switch. Do not change it to 1 for staged modules until the corresponding native controller and tests are implemented. The resource loader skips staged modules even if their packages exist.

## Local development deployment

Copy the module directories into the resource root containing `weapons/`. The runtime searches `-monsters-root <parent>` first, then the existing `-wcf-root <parent>`, then its working directory. The parent must contain the `monsters` folder. Example:

```
-monsters-root "C:\Hellforge\resources"
```

Keep each PK3 in its own subdirectory. Missing/invalid required sprites prevent encounters; missing optional audio uses stock sound. Restart after replacing resources. No `-file` or `-modsounds` argument is needed. Do not add these sprites to the shared WAD namespace.

## Future launcher packaging

The launcher/build tree was not included in the working source. Once rights are cleared, add optional recursive copies into the existing resource root beside `weapons/`, preserving paths and credits. Omission must not prevent startup. Do not add mandatory load-order entries. Regenerate the launcher settings catalogue for the new native F4 keys using the existing repository workflow.

## Adding and maintaining modules

`definition.h` supplies a stable native catalogue row; `registry.h` supplies resource and spawn metadata; `presentation.h` maps logical animation frames and eight rotations. The new instance pool and AB06 save extension support explicit module IDs. New controllers still require native spawn, attack, presentation and lifecycle integration. Existing Abaddon/Azazel retain their AB05 controller for compatibility.

Each archive contains `sprites/` (PNG with grAb or Doom patch `.lmp`), optional namespaced sounds, a small SNDINFO, manifest and credits. `ASSET_SHA256.txt` records the local archive. `tools/prepare_living_darkness_assets.py` prepares the seven new archives from the original inputs. Run `sh tests/run_abyssal_modules_test.sh` after changes. Preserve exact sprite offsets and mirrored directional mappings. Six authored transparent one-pixel Blot frames received neutral grAb offsets; their pixel data is unchanged. No original gameplay scripts are imported.
