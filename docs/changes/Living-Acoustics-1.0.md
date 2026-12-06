# HELLFORGE Living Acoustics 1.0 — Material-Driven Environmental Audio

Implementation and acceptance report — 06 December 2026, 22:15:50 NZDT (Auckland)

## 1. Objective and source baseline

Original HELLFORGE environmental sound profiles, integrated with native material discovery, positional audio, obstruction, reverb, ducking and the existing ambience mixer. User approved procedural audio, efficient source management, and easy expansion with OGG files. No Universal Ambience scripts, actors, recordings or other assets are imported. Existing engine and decoder components retain their licenses and attribution; this is not a replacement of the complete audio engine.

Working inputs: `linuxdoom-1.10(20261206-090311).zip` and `platform(20261206-090340).zip`. No earlier patch was reapplied. All changes are in platform and new focused tests; the native gameplay tree is unchanged. Documented project context is the supplied main README snapshot, not an independently verified Git checkout. No release identifier is changed.

## 2. Player-facing behavior

| Profile | Native classification | Audio character | Reach (map units) |
|---|---|---|---:|
| Cavern | Enclosed ROCK / ASHWALL / RROCK / GRNROCK material families, if not already classified | Sparse resonant drips, quiet underground air | 768 |
| Organic | SKIN, FLESH, SFLR6/SFLR7 families without a legacy sound | Wet pulses and low organic movement | 640 |
| Infernal | MARBLE, GSTONE, DEM1_, DEM2_, FLOOR7_2 families without a legacy sound | Slow, low tonal atmosphere | 768 |
| Radioactive | Existing nukage profile, NUKAGE or SLIME01–08 floors | Additional sparse Geiger-like ticking | 640 |
| Electrical | Existing computer/CRT material sources | Quiet hum and intermittent resonance | 448 |

Classification is based on loaded texture names and existing Doom material policy, not episode number. Outdoor rock does not trigger cavern sound. SLIME13 and other ambiguous non-liquid floors do not gain radioactive detail; their pre-existing classification is unchanged. Existing lava, fire, water, lamps, wind, rain and room tone are preserved. Existing classified materials are not overridden; radioactive and electrical are intentional supplementary layers. Doom family only; unsupported game profiles get no new sources. Electrical detail is silenced with destroyed fixtures using the existing destruction hook. New sound sources are built at level load and do not track arbitrary runtime texture substitutions or moving surface positions.

## 3. Settings

F4 → Audio → Ambience (existing settings persistence and apply path).

| Key | Default | Purpose |
|---|---|---|
| living_acoustics | 1 | Enable new profiles |
| living_acoustics_volume | 0.65 | Relative gain, 0–1.5, step .05 |
| living_cavern | 1 | Cavern |
| living_organic | 1 | Organic |
| living_infernal | 1 | Infernal |
| living_radioactive | 1 | Radioactive detail |
| living_electrical | 1 | Electrical detail |

Master Ambience and existing effects volume remain authoritative. Turning Living Acoustics off leaves legacy target voices unchanged and fades new voices using the existing mixer. These keys are registered in native F4 and settings layout. Parent launcher schema generation is not in the supplied archives; regenerate/check launcher parity separately if needed.

## 4. OGG extension workflow

No new audio files are required. All 15 default loop variations are synthesized at startup from original code. Optional files replace individual variations, with procedural fallback for every absent, invalid, silent, oversized or unsupported file.

Create `LivingAcoustics` inside the engine's active preferences directory, alongside `graphics.cfg`. The supplied `sdl_main.c` selects `DOOM Hellforge` for `-solidmaps`, `DOOM Hellforge Prototype` otherwise (under Local Games on Windows). Alternatively supply an **absolute** folder using `-living-acoustics-dir "C:\MySounds\LivingAcoustics"`. The engine changes its working directory to the preferences folder before audio initialization, so absolute paths are recommended for an explicit override.

```
LivingAcoustics/
  cavern-1.ogg        cavern-2.ogg        cavern-3.ogg
  organic-1.ogg       organic-2.ogg       organic-3.ogg
  infernal-1.ogg      infernal-2.ogg      infernal-3.ogg
  radioactive-1.ogg  radioactive-2.ogg  radioactive-3.ogg
  electrical-1.ogg   electrical-2.ogg   electrical-3.ogg
```

Files may be added individually; no manifest, source edits or rebuild are needed. Restart game process to reload. Use Ogg **Vorbis**, not Opus, 1.25–30 s, mono/stereo, 4–192 kHz, max 8 MiB compressed per file and the existing decoder's 16-million-sample limit. Prefer mono or phase-compatible stereo, quiet recordings without music/dialogue, 8–25 s. Existing decoder validates the stream; conversion averages stereo to mono, downsamples using interval averaging (linear interpolation when upsampling), overlaps 0.25 s of the seam, removes DC, and normalizes to the 8-bit ambience bus with RMS target .095, peak cap .8, gain cap 4×. This is the existing 11,025 Hz mono 8-bit ambience bus, not a high-resolution stereo streaming system. Loudness is intentionally bounded. File errors log fallback; successful overrides log path. Decode/convert happens before opening the audio stream, never in callback. Use only audio with appropriate rights. Future profiles can be appended to the enum, material policy, reach and gain table, and F4 mask; new takes of these five profiles require only a file.

## 5. Engineering and resource budgets

- Original header-only material and synth policy, new profile IDs appended after legacy room tone. Existing C translation units handle discovery/mixing; original C++ PCM conversion in separate header, with a small loader bridge in existing `mod_audio.cpp`. No new build-system entries or library dependencies needed for these files.
- New spot construction merges only same profile, 128-unit cell and sector, with a fixed 16,384-slot open-addressing table per profile and hard 8,192 spots/profile. Sector identity prevents cross-wall merging. Legacy discovery remains on its established path. At map build new sources are sorted by x, then deterministic tie keys; listener query uses binary lower bounds to narrow range.
- New candidates are scored by source size and squared distance, with fixed min-heap selecting at most 48 per profile for costly propagation or ray calculations. Sorting selected indices preserves stable summation. This is an approximate acoustic priority policy, not exact selection after obstruction; very dense maps may omit some quieter sources, or an occluded source may outrank a louder propagated one. Legacy selection is unaffected.
- Existing per-kind 3 voices, 15 new voices maximum; combined RMS target-gain cap at .85 × Living volume × legacy ambience level. Existing bus glides, lowpass, panning, reverb and ducking stay authoritative. Disabled profile skips its candidate/propagation work, though bank and map sources are still prepared at startup/map load.
- Procedural loops: 5 × 3 × 16 × 11,025 bytes = 2,646,000 bytes (~2.52 MiB) retained sample payload. Max 15 × (30 × 11,025 − 2,756) bytes ≈ 4.69 MiB retained for maximum-duration OGG overrides. Build hash: 320 KiB for 32-bit int. New spot capacity at most 40,960 records total, plus existing spots; exact record allocation depends on ABI. Decoder uses transient allocations bounded by file/sample limits; not part of retained audio bank. No new actors, gameplay RNG, save fields, GPU assets, shaders, or parallel mixer.
- Source cap and query cap bound only the new profiles. Existing legacy audio complexity and other engine costs are unchanged; no FPS or timing improvement has been measured.

## 6. Verified tests and scope

Run from a GCC/Clang-compatible Bash environment (e.g. WSL) in the complete local checkout:

```
bash duct-tape-doom-main/tests/run_living_acoustics_tests.sh
```

All three suites passed with GCC/G++ optimized and undefined-behavior sanitizer (UBSan) builds. Actual production source units are linked: Doom material rules, ambience map discovery, voice-target computation, procedural renderer, loop bank, native audio bus, resampler and PCM converter. Engine globals and acoustic graph boundary are fixture-controlled; these are not end-to-end gameplay tests.

| Suite | Evidence |
|---|---|
| Map/voice/synthesis | Five profiles, material restrictions, old voice parity when toggled, single profile mask, level reset, non-Doom guard, destruction, seeded deterministic and varied synthesis, finite samples, RMS budget |
| Dense fixture | 9,000 artificial sectors in one cell; 8,192 retained cavern sources, exactly 48 graph/ray calls for enabled profile, zero when disabled |
| Bank/mixer | All 15 generated loops, length and RMS checks, distinct variations, invalid override rejection, accepted sample ownership, stereo panning, clean resampling, fade to silence |
| PCM conversion | Five input sample rates (8, 11.025, 44.1, 48, 192 kHz), mono/stereo, output length, DC/RMS/peak limits, seam step, invalid/short/silent/non-finite input rejection |
| C syntax | Modified ambience and bank C units passed GCC syntax and warning checks |

## 7. Remaining local acceptance / blockers

- Full MSVC/SDL3 build and CTest are not run; archives lack the parent build tree, SDL3 headers, `third_party/stb/stb_vorbis.c`, full test targets and launcher. The new loader's actual Vorbis decode, SDL startup integration, and settings/scene translation units cannot be verified here. PCM tests do not establish actual OGG decode. The existing decoder is used unchanged for decoding.
- In-game listening, real door/glass acoustic transitions, large-map timings, audio clipping in busy combat, and relative audio quality are not yet verified. Check for fatigue, repetition, excessive bass or overlap with existing machinery. New sounds are intentionally 16 s generated takes, not music beds. No recorded samples from the reference mod are included.
- Native tests with external scene/audio fixture stubs may require the newly exported `I_LivingAcoustics` setter to be linked or stubbed in their test harness. Those parent targets were not supplied.
- Use `Build-Hellforge-V2.bat` from repository root; no shader recompilation. Check the game log for loaded/fallback OGG messages and `Ambience:` profile counts. Test Doom E1/E2/E3, Doom II techbase and Hell maps, custom WAD, large map, map restart/save reload, F4 toggles, destruction and OGG valid/missing/corrupt overrides. Verify old ambience is unchanged with feature Off. Confirm launcher catalogue if required. Actual Windows acceptance remains pending.

## 8. Patch manifest

ZIP includes only the following modified/new files (repository relative):

- `duct-tape-doom-main/platform/audio/living_acoustics.h`
- `duct-tape-doom-main/platform/audio/ambient_synth.h`
- `duct-tape-doom-main/platform/audio/ambient_synth.c`
- `duct-tape-doom-main/platform/audio/ambience_map.c`
- `duct-tape-doom-main/platform/audio/ambience.c`
- `duct-tape-doom-main/platform/audio/ambience.h`
- `duct-tape-doom-main/platform/audio/made_bank.c`
- `duct-tape-doom-main/platform/audio/made_bank.h`
- `duct-tape-doom-main/platform/scene3d.h`
- `duct-tape-doom-main/platform/settings_panel.cpp`
- `duct-tape-doom-main/platform/settings_layout.h`
- `duct-tape-doom-main/platform/audio/sound_options.h`
- `duct-tape-doom-main/platform/scene3d/scene.cpp`
- `duct-tape-doom-main/platform/mod_audio.cpp`
- `duct-tape-doom-main/platform/i_sdl_sound.c`
- `duct-tape-doom-main/platform/audio/living_acoustics_pcm.h`
- `duct-tape-doom-main/platform/audio/living_acoustics_ogg.h`
- `duct-tape-doom-main/tests/living_acoustics_mixer_test.c`
- `duct-tape-doom-main/tests/living_acoustics_pcm_test.cpp`
- `duct-tape-doom-main/tests/living_acoustics_test.c`
- `duct-tape-doom-main/tests/run_living_acoustics_tests.sh`
- `docs/changes/Living-Acoustics-1.0.md`

## 9. Commit

Title: HELLFORGE Living Acoustics 1.0 — Material-Driven Environmental Audio

`feat(audio): add native living acoustics and OGG palettes`
