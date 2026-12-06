# HELLFORGE Glass Simulation 1.0 — Foundation & Skeletal Resistance

Timestamp: 2026-12-07 12:16:29 NZDT (Pacific/Auckland). Baseline: `HellForge-Doom(1).zip`. Patch contains 39 changed/new files, rooted at `duct-tape-doom-main/`. No untouched files included. No binary, compiled shaders or audio recordings included.

## Scope and traceability

| Requested feature | Delivery status | Relevant files |
|---|---|---|
| Skeletal rifle resistance | Implemented: M16/Bolt 65%, AK47 60%, Sniper 70%; ordinary Revenant and named Abyssal skeletal identities; UCAS only; stock Revenant no guaranteed sniper execution | p_ucas_rules.h, p_weakpoints.cpp |
| Reusable material core | Implemented header-only, independent from game and renderer, with window/screen/fixture/reinforced/visor/decoration strength profiles; only windows integrated | platform/glass/simulation.h |
| Progressive damage | 4 or 5 hits selected by pane seed; same-discharge dedup; slug two damage credits; Bolo paired marks; shotgun/hellfire shatter | windows.cpp, p_map.c |
| Projectile classification | Movement and launch callbacks, standard/charged plasma; Arcwire clipped node/midpoint sweeps; direct Nullpoint; native monster missiles retain legacy shattering | p_mobj.c, p_wcf_energy.inc, r_state.h, windows.cpp |
| Directional fracture and explosion | Existing Voronoi and pixel raster retained; directional impulse, adaptive quality limits; rocket/BFG and existing barrel blast hooks | glass_fracture.h, windows.cpp, fluid_effects.inc |
| Thermal glass | Up to four thermal marks, radius/type/age, 105-tic cooling, growing openings and emissive rim in existing shader; no heat diffusion | simulation.h, glass.frag |
| Weather | Missing glass pixels discard before rain; existing rain penetration/opening behavior retained, not fractional local weather simulation | glass.frag |
| Acoustics | Fractional opening proxy for intact pane damage, acoustic cache invalidation, attenuation/filter interpolation; not measured physical transmission | acoustic_graph.c, windows.cpp, i_sdl_sound.c |
| GL01 saves | Persistent pane state, line and seed validation, bounded footer reader including when renderer is unavailable; transient airborne shards not serialized | persistence.h, save_tail.h, g_game.c, windows.cpp |
| OGG sounds | Eight profiles, generator and embedded include, startup conversion, per-variant synthesized fallback; no recordings yet | tools/pack_glass_sounds.py, native_sounds.cpp, glass/audio_pcm.h, glass_sounds_data.inc, assets/hellforgesounds/glass/README.md |
| F4 controls | Progressive damage, fragment quality, thermal, persistence and acoustic toggles; reuse window master and reflection controls | settings_panel.cpp, settings_layout.h, scene3d.h |
| Other glass objects | Pending: screen, light fixture, decoration, visor adapters; existing behaviors preserved | existing screen/fixture/visor systems unchanged |
| Launcher automation | Pending: parent build/launcher scripts absent; manual asset generation required | asset README |

## Implementation decisions

- Cosmetic pane traversal remains unchanged; no new blocking geometry or gameplay RNG consumption for damage selection.
- Four/five-hit structural threshold varies deterministically by pane seed. Damage is per pane; complete break retains existing grouped window-frame fracture behavior.
- Fragment presets low 128 global/24 pane, medium 256/48, high 400/72 (default), ultra 600/96. Limits control appearance, not hit threshold. Pane indexing uses 128-unit cells; pathological long spans have a conservative fallback. Fracture generation stays event-driven, not every frame.
- Existing GPU blocker storage buffer gains a tail containing up to eight packed marks per visible pane; no new vertex format or render pass. This requires shader recompilation. The thermal effect is shader-local emissive color, not a separate world light or heat-distortion pass.
- Old monster missiles retain previous immediate shattering behavior. A disabled thermal option reverts thermal impacts to shattering. Direct Nullpoint is covered; a separate Nullpoint radial glass event is not added.
- New four synthesized sounds: impact, crack, melt, explosion. Existing glass shatter/fracture/debris sound variants remain usable and replaceable. OGG generator supports variants 01–06; existing bank admits only its supported variants. Embedded OGG input 8 MiB max/file; decoded one-shot 10 seconds max, 22,050 Hz 8-bit mono. Missing/rejected assets retain synthesis. No per-hit decoding.
- Outstanding visual refinements: separate flying chips on each non-shattering puncture, connected Bolo fracture graphic, heated Hellfire rim, progressive weather penetration and exact per-hole acoustic area. Current implementation does not claim those refinements. Existing procedural shard simulation, reflection and weather are retained.

## Verification (executed)

- `bash tests/run_glass_simulation_test.sh` — optimized GCC/G++ and UBSan both passed. Tests exercise production headers and actual fracture and synthesis routines: deterministic threshold, shotgun/hellfire/blast, Bolo dedup, thermal heat and GPU packing, malformed GL01 footer, serialization roundtrip, quality limits and fracture area, skeletal rule math, PCM conversion at five sample rates and mono/stereo, four finite/nonzero generated sounds.
- GCC native syntax checks passed: p_map.c, p_mobj.c, p_user.c (including p_wcf_energy.inc), g_game.c, acoustic_graph.c, impact_synth.c, made_bank.c, fracture_synth.c. r_main.c passed with i_system.h preincluded for its pre-existing I_GetTime declaration dependency. G++ p_weakpoints.cpp syntax passed.
- G++ isolated windows.cpp syntax passed with temporary SDL timing and MapWorld stubs; native_sounds.cpp syntax passed with temporary dummy existing embedded-sound symbols. Stubs are NOT in patch and do not verify real dependencies.
- OGG generator tested with actual short FFmpeg-produced Vorbis input in a temporary directory, deterministic identical output on repeated runs and rejection of invalid input. The engine Vorbis decoder itself was not executed. No test audio included.
- ZIP CRC integrity passed.

## Blockers and limitations

Full MSVC/SDL3/Vulkan build, GLSL compilation, shader output, live save roundtrip, mixed-weapon gameplay, actual OGG decoder, and launcher bundling remain unverified. The archive lacks the parent build scripts, map_world.h, SDL3 dependency tree, bundled sound-generation inputs and Vorbis source. No GPU performance or subjective audio/visual quality measurement was performed. The tested rule calculations are not a full combat integration fixture. This is a partial delivery of the approved full architecture, not a completed release.

## Install / acceptance

Extract patch at repository root (contains duct-tape-doom-main/). Generate the OGG include after adding recordings: `python duct-tape-doom-main/tools/pack_glass_sounds.py`. The included empty generated palette supports all-synthetic fallback. Recompile shaders and native game using the current repository scripts (previously Recompile-Shaders.bat and Build-Hellforge-V2.bat). Locate glass options under F4 Textures > Glass. Test every weapon on individual panes, shotgun pellets/dedup, Bolo, thermal cooling, Arcwire, blast after fracture, sound through windows, large maps at each quality, manual save/checkpoint reload, settings toggles, software renderer save loading, and UCAS enabled/disabled versus stock and Abyssal skeletal enemies. Verify launcher build calls generator before native compilation. Do not mark pending adapters complete until implemented and tested.

## Git commit

Title: HELLFORGE Glass Simulation 1.0 — Reactive Material Foundation

`feat(glass): add weapon-aware damage, persistent panes and skeletal resistance`

## Changed files

- `duct-tape-doom-main/assets/hellforgesounds/glass/README.md`
- `duct-tape-doom-main/linuxdoom-1.10/g_game.c`
- `duct-tape-doom-main/linuxdoom-1.10/p_map.c`
- `duct-tape-doom-main/linuxdoom-1.10/p_mobj.c`
- `duct-tape-doom-main/linuxdoom-1.10/p_ucas_rules.h`
- `duct-tape-doom-main/linuxdoom-1.10/p_wcf_energy.inc`
- `duct-tape-doom-main/linuxdoom-1.10/p_weakpoints.cpp`
- `duct-tape-doom-main/linuxdoom-1.10/r_main.c`
- `duct-tape-doom-main/linuxdoom-1.10/r_state.h`
- `duct-tape-doom-main/platform/audio/acoustic_graph.c`
- `duct-tape-doom-main/platform/audio/acoustic_graph.h`
- `duct-tape-doom-main/platform/audio/fracture_synth.c`
- `duct-tape-doom-main/platform/audio/impact_synth.c`
- `duct-tape-doom-main/platform/audio/impact_synth.h`
- `duct-tape-doom-main/platform/audio/made_bank.c`
- `duct-tape-doom-main/platform/audio/made_bank.h`
- `duct-tape-doom-main/platform/audio/sound_options.h`
- `duct-tape-doom-main/platform/glass/audio_pcm.h`
- `duct-tape-doom-main/platform/glass/persistence.h`
- `duct-tape-doom-main/platform/glass/save_tail.h`
- `duct-tape-doom-main/platform/glass/simulation.h`
- `duct-tape-doom-main/platform/glass_fracture.h`
- `duct-tape-doom-main/platform/glass_sounds_data.inc`
- `duct-tape-doom-main/platform/gpu3d/frame.cpp`
- `duct-tape-doom-main/platform/i_sdl_sound.c`
- `duct-tape-doom-main/platform/native_sounds.cpp`
- `duct-tape-doom-main/platform/scene3d/fluid_effects.inc`
- `duct-tape-doom-main/platform/scene3d/internal.h`
- `duct-tape-doom-main/platform/scene3d/lights.cpp`
- `duct-tape-doom-main/platform/scene3d/scene.cpp`
- `duct-tape-doom-main/platform/scene3d/windows.cpp`
- `duct-tape-doom-main/platform/scene3d.h`
- `duct-tape-doom-main/platform/settings_layout.h`
- `duct-tape-doom-main/platform/settings_panel.cpp`
- `duct-tape-doom-main/platform/shaders/glass.frag`
- `duct-tape-doom-main/tests/glass_simulation_test.cpp`
- `duct-tape-doom-main/tests/glass_synthesis_test.c`
- `duct-tape-doom-main/tests/run_glass_simulation_test.sh`
- `duct-tape-doom-main/tools/pack_glass_sounds.py`
