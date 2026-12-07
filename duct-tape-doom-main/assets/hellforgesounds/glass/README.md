# HELLFORGE glass audio palette 1.1

This directory is the source of the embedded OGG Vorbis glass recordings. The included `GlassImpact-01.ogg` is the original file supplied by the project developer; its compressed bytes are unchanged. Only the impact event is overridden by this file. No new third-party recordings are included.

Use names `GlassImpact`, `GlassCrack`, `GlassShatter`, `GlassFracture`, `GlassFractureBig`, `GlassExplosion`, `GlassMelt`, and `GlassDebris`, followed by `-01.ogg` through `-06.ogg`. Gaps are allowed. `GlassShatter` maps to the shatter, ordinary break and big break events; fracture mode uses its separate fracture profiles. Every event with at least one successfully registered recording plays only those recordings. Events without a valid recording use the existing procedural synthesis. One recorded take repeats, two alternate, and three or more avoid the two most recently played takes.

From the repository root, regenerate before building:

```bat
python duct-tape-doom-main/tools/pack_glass_sounds.py
```

The generated `duct-tape-doom-main/platform/glass_sounds_data.inc` is embedded into `mod_audio.cpp` and ships inside the compiled game. There are no loose-file requirements for the launcher. Runtime loading is at audio startup, not on demand. Limits: 8 MiB compressed per file, OGG Vorbis, mono/stereo, 4–192 kHz, at most 10 seconds, valid non-silent decoded PCM. Output is 22,050 Hz unsigned 8-bit mono. A missing source directory is an error (existing include is preserved); malformed files are reported and skipped, and invalid decoded samples are rejected at startup.

## Build automation

The parent build configuration was not supplied. To enable automatic regeneration in the actual CMake project, include the new helper after the game/audio consumer target is declared (adjust relative path if needed), passing the **real** target name:

```cmake
include(duct-tape-doom-main/platform/cmake/HellforgeGlassSounds.cmake)
hellforge_embed_glass_sounds(YOUR_GAME_TARGET)
```

The helper runs the generator before the target compiles. Python 3 is required. A changed bank triggers compilation; unchanged bank content is not rewritten. If the parent build is not CMake, call the generator before native compilation in the existing build script instead. The actual launcher and build entry points still need this integration. The delivered generated include already contains the supplied recording and requires no generator run if it is the only desired recording. If additional files exist locally, regenerate to include them all.

## Acceptance

1. Build the native game (no shaders changed).
2. Check the startup log for `Glass palette: GlassImpact-01.ogg` and `Glass palette [impact]: 1 recorded variation(s), recorded only`.
3. Hit an intact window with a pistol or rifle. The first impact is the new recording; later cracks and shatters use their own profiles. A shotgun shatter is not a GlassImpact event.
4. To run the focused fixture, use `bash tests/run_glass_palette_test.sh` from this subproject with GCC/G++, FFmpeg and the supplied single-recording generated bank. For generator/build-hook tests use `python tests/test_pack_glass_sounds.py` (CMake/Ninja for build-hook fixture). The native fixture uses independently decoded PCM rather than the missing engine Vorbis dependency.
