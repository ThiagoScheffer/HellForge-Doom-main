# Optional HELLFORGE monster modules

This directory is the native module asset root, parallel to `weapons/`. These two local-development asset archives were prepared from the user-supplied packs. Source-code originality does not confer redistribution rights to third-party art or sound. Do not publish, distribute or ship these exact asset archives until their rights and required notices have been cleared. The game does not execute their original scripts.

## Local development deployment

Copy `monsters/abaddon/assets.pk3` and/or `monsters/azazel/assets.pk3` into the same resource root that contains `weapons/`. The runtime searches `-monsters-root <parent>` first, then the existing `-wcf-root <parent>`, then its working directory. If using a separate directory, the parent must contain the `monsters` folder, not the monster folder itself. For example:

```
-monsters-root "C:\Hellforge\resources"
```

Keep each PK3 in its own subdirectory. A missing/invalid required sprite prevents that creature from being admitted to a new map. Missing or undecodable optional audio uses stock sound. The resource decision is cached for a process; restart after replacing assets. No `-file` or `-modsounds` argument is needed for these archives. Their sprites must not be added to the shared WAD namespace.

## Future launcher packaging

The launcher/build tree was not included in the working source upload. Once rights are cleared, add optional recursive copies of the two module directories into the existing resource root next to `weapons/`. Preserve the same paths and credit files. A package omission must not prevent startup. For nondefault extraction roots, use the existing `-wcf-root` parent or pass `-monsters-root` explicitly. Do not add the files as mandatory load-order entries. Regenerate the launcher settings catalog for the four new native F4 keys using the repository's existing workflow.

## Future modules

`definition.h` provides the native registry row; `behavior.inc` provides the attack profile. `registry.h` describes resource paths, while `presentation.h` maps logical animation frames and 8 rotations to archive sprites. Add a new stable ID (never renumber existing IDs), its native behavior and save/spawn records, then update presentation mapping and validation. The current controller explicitly supports two external modules; adding a new folder alone is not enough.

Each `assets.pk3` contains `sprites/` (PNG with grAb or Doom patch `.lmp`), optional namespaced `sounds/`, a small `sndinfo.txt`, `manifest.json` (documentation/test mapping, not runtime code), and credits. Preserve exact offsets, names and directional mappings for replacements. `ASSET_SHA256.txt` records the specific local archive. Run `python3 tests/abyssal_assets_test.py` after changes; regenerate the checksum deliberately after reviewing any new artwork.
