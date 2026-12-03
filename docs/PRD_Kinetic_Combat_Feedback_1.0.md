# PRD — Kinetic Combat Feedback 1.0: Weight & Impact

**Implementation timestamp:** 2026-12-03 20:56:07 NZDT (Pacific/Auckland)  
**Baseline:** latest uploaded linuxdoom-1.10.zip and platform.zip, extracted without applying any earlier patches.  
**Commit title:** Kinetic Combat Feedback 1.0 — Weight & Impact  
**Suggested commit:** `Add cosmetic weapon kickback and confirmed impact audio`  
**Status:** source patch and focused validation complete; native build/gameplay acceptance pending.

## Objective and scope

Improve the sense of weight and contact in HELLFORGE while leaving damage, projectile behavior, aiming, player momentum, monster collision, AI, gameplay RNG, save format, network protocol, and native weapon/pain/death sounds unchanged. The feature is enabled by default in accelerated DOOM rendering and restricted to local-player presentation. No new gore assets, injury mechanics, shaders, render targets, or gameplay recoil are introduced.

## 1. Camera feedback

The existing `R_MuzzleFlash` -> `fluidWeaponShot()` hook dispatches the cosmetic impulse for the four approved weapons; `flash == -1` distinguishes firing actions from the extra projectile-light hook. It is not conditional on Fluid Weapons. Native `A_FireBFG` fires the pulse on discharge, not the charging sound. Enemy/remote actor events do not start local impulses.

| Weapon | Peak pitch | Envelope duration |
|---|---:|---:|
| Shotgun | 0.65 degrees | 160 ms |
| Super Shotgun | 1.20 degrees | 240 ms |
| Rocket Launcher | 0.90 degrees | 220 ms |
| BFG9000 | 1.50 degrees | 320 ms |

`doom_kinetic::Kick` holds up to four impulses; a sine attack over the first 12% of duration and a squared-cosine recovery are evaluated from interpolated simulation time, not accumulated per rendered frame. The combined pitch is capped at 3 degrees. The renderer rotates the existing forward/up basis after normal aim, peek, director and photo processing; it leaves the gameplay `tourpitch`, player angle, projection scale and fourth packed uniform components intact. The crosshair is projected back onto the pre-kick viewing direction via `-tan(kick)*projectionY` (not a guarantee of the actual vanilla autoaim target). The rendered flashlight beam uses the inverse rotation to preserve its pre-kick direction, and simulation awareness remains untouched. Existing weapon sprite animations and HUD are preserved.

The camera state resets on level changes, renderer shutdown, settings application, ineligible views, pause/menu/photo/director/weapon-wheel states, death, and local actor changes. Demo playback/recording and non-DOOM game profiles are excluded. The classic software renderer receives no new kickback.

## 2. Confirmed contact and body response

`R_ConfirmedImpact` is a new optional renderer callback invoked once after the native health subtraction and before death-state processing, only for player-owned anatomical damage events with positive actual health loss. Overkill is clamped to the victim's remaining health. Acid, oil fire, bleeding and periodic damage are excluded; non-contact ordinary calls such as telefrags have no anatomical event and are excluded. It does not replace or duplicate the existing two `R_DamageHit` calls, and does not alter `wp_damage_event_t`, projectile ownership, simulation RNG or hit calculation.

The punch action scopes a presentation-only source marker around its existing line attack so delayed projectile contacts are not classified using the player's current weapon. It preserves vanilla/Fluid punch playback, turning and melee logic.

`confirmedKineticImpact()` is restricted to the local player and eligible monster records. For living count-kill monsters it accumulates confirmed loss in the existing per-tic `Hit` record. The body watcher uses the existing `addImpulse()` path, taking the maximum of the existing Horror Gore response and the new bounded health-loss response (rather than stacking both). It adds controlled lean, secondary movement, compression and quicker rebound, without changing collision or spawning additional gore. Existing Hit flinches is a prerequisite; fatal transitions retain existing death/ragdoll behavior. Already-active flinches settle naturally when settings change. Unsupported/voxel presentations retain their existing rendering limits.

## 3. Supplied impact audio

Source WAVs are preserved unmodified under `assets/kinetic_feedback/`. The generator `tools/generate_kinetic_impact_pcm.py` downmixes stereo to mono for positional playback, removes measured quiet lead-in while retaining 8 ms of pre-roll, removes DC, applies conservative RMS normalization with a 0.85 peak cap, and fades the first 2 ms and last 10 ms. Tail duration is retained. All sources are 44,100 Hz stereo PCM16, 33,408 source frames. The source files already reach full-scale peaks; preprocessing cannot undo any original clipping.

| Variant order | File | Prepared frames | Duration | Peak | RMS |
|---|---|---:|---:|---:|---:|
| 0 | bloodimpact2-normalimpact.wav | 29800 | 0.676 s | 0.713 | 0.180 |
| 1 | bloodimpact2-wetblood.wav | 30240 | 0.686 s | 0.850 | 0.168 |
| 2 | bloodimpact1-passthrough.wav | 30020 | 0.681 s | 0.850 | 0.108 |

The three organic samples cycle through a presentation-only round-robin. Their filenames do not imply bullet penetration, injury severity or new gameplay mechanics. The passthrough sample retains a lower RMS because the peak cap takes precedence. The PCM16 bank is embedded in `platform/kinetic_impact_pcm.h` and decoded to immutable float playback buffers during `I_InitSound`, before the audio stream opens. No external sound-pack installation, runtime WAV path, native asset enum change, audio-thread allocation or new mixer backend is needed. The generator uses only the Python standard library; the already-generated header is part of this patch.

The callback snapshots target position and actual loss into a fixed 48-contact array. One cue is accumulated per target per simulation tick, with the strongest verified material contact retained and the most relevant near/loud contacts selected. The next before-tic callback flushes up to three sounds (up to one tick of aggregation delay in ordinary play). This intentionally groups multiple pellets and same-tick direct/splash/tracer contacts; it is not exact per-discharge or cross-tick deduplication. Delayed contacts are accepted using the native source owner, not the currently selected weapon. Actor addresses are used only as same-tic opaque keys and are never dereferenced during playback. No per-frame monster scan is introduced.

Organic samples are eligible only under the existing biological-effects policy. Verified mechanical chassis/legs use the existing spark-fizz bank; unknown mixed-material contacts and bloodless species (including Revenants, Lost Souls and Spectres under the existing policy) retain native cues. No new synthetic rigid/supernatural sound bank is added. Mixed Cyberdemon contacts conservatively require verified material/organic regions. There are no additional material-region queries.

`I_KineticImpactSound()` reuses native listener distance, stereo pan, occlusion cutoff, reverb/beyond coupling, SFX gain, resampling and stream lock. The new impact group has a four-active-voice cap; it never steals occupied native channels. Metal cues respect the existing made-impacts setting; organic cues are independent. At default impact volume, supplemental level is bounded below 0.526 of full SFX level before attenuation and mixer gain; punch supplements are quieter and retain the native punch. Horror Gore's nonfatal contact slap is suppressed when the replacement contact has been queued, but fatal/death/landing sounds remain untouched. Under heavy load, a queued replacement may be dropped by the per-tic or mixer budget instead of playing a duplicate native slap. Already-playing cues finish their short tails on setting changes.

## 4. F4 settings and persistence

Location: **Combat -> Feedback**. Registered through the existing options table and `graphics.cfg` serialization, with no config schema migration. Existing configs without these keys receive the defaults below.

| Key | Default | Dependency / range |
|---|---:|---|
| kinetic_feedback | 1 | accelerated renderer |
| kinetic_camera | 1 | master |
| kinetic_camera_strength | 1.0 | camera, 0-2 |
| kinetic_shotgun | 1 | camera |
| kinetic_super_shotgun | 1 | camera |
| kinetic_rocket | 1 | camera |
| kinetic_bfg | 1 | camera |
| kinetic_body | 1 | master + Hit flinches |
| kinetic_body_strength | 1.0 | enhanced body response, 0-2 |
| kinetic_audio | 1 | master |
| kinetic_volume | 0.75 | audio, 0-1 |
| kinetic_punch | 1 | audio |

Master Off prevents new impulses and custom contact playback and restores existing feedback policy. Existing gore settings, native sound volume and flinch/death settings remain authoritative. Settings persistence registration has been inspected but the F4 screen and round-trip config were not executed in a native build.

## 5. Files and dependencies

Modified files:
- `linuxdoom-1.10/p_inter.c`, `p_pspr.c`, `r_main.c`, `r_state.h`: confirmed presentation hook and scoped punch marker.
- `platform/scene3d.h`, `settings_panel.cpp`, `settings_layout.h`: controls and persistence routing.
- `platform/scene3d/scene.cpp`, `weapon.cpp`, `internal.h`, `lights.cpp`: cosmetic camera impulse, lifecycle, aiming crosshair, flashlight isolation.
- `platform/scene3d/body_motion.cpp`, `wounds.cpp`: confirmed body response, contact aggregation and legacy slap coordination.
- `platform/i_sdl_sound.c`: embedded sample loading, positional playback and protected mixer group.

New files: `platform/kinetic_feedback.h`, `platform/kinetic_impact_pcm.h`, three source WAVs in `assets/kinetic_feedback/`, generator, three test files, this PRD. No build-list changes or shader regeneration are required by this patch; the new headers are included by existing translation units. Rebuild the executable using the local committed VS Code build configuration.

## 6. Validation completed

Run from repository root (GCC/Clang-compatible compiler environment):

```sh
python tests/validate_kinetic_feedback.py
```

The runner reproduces the generated PCM, builds the standalone C++ policy and C PCM tests, compiles a fixture from the actual production confirmed-damage dispatch block using native engine record definitions, syntax-checks modified native C files and the public Settings headers, and checks twelve F4 key registrations. The C++ policy suite passed **18,889 checks**. All PCM cases passed (three distinct samples, correct lengths/decoded values, finite peak-limited samples, fade endpoints and decaying tails). The policy and PCM executables also passed with GCC undefined-behavior sanitizer. The confirmed-impact fixture passed for normal/fatal loss, no loss, dead targets, acid/fire/bleed/DOT, missing source/event, scoped punch, projectile and disabled callback. Native C syntax passed with the existing `i_system.h` force-included (the baseline `r_main.c` otherwise lacks an I_GetTime declaration). CRLF-aware diff whitespace validation passed.

These tests are focused, not native integration certification. The supplied archives lack the complete root build system, SDL3 SDK, `platform/audio/` dependency directory, other external asset headers, and IWAD. Full compilation/linking of the modified SDL3 audio/renderer translation units, actual F4 behavior, demo/network state parity, performance, subjective sound balance and visual feel are unverified. The mixer integration uses APIs visible in the supplied source; missing dependency implementations were not invented or claimed to have been tested.

## 7. Native runtime acceptance checklist

- Clean local rebuild, no new compiler/linker errors; launch and check twelve settings save/reload.
- Fire each approved weapon, including rapid repeat, BFG charge/release, no ammo, reload and enemy shots. Confirm only eligible local discharges kick; compare with master/camera disabled.
- Compare 30/60/144+ FPS, FOV extremes, free aim/autoaim, corner peek and flashlight awareness; confirm no change to gameplay pitch or actual shot result. Check pause/death/load/renderer switch and detached views.
- Test single organic hit, shotgun multiple pellets on one monster, multiple targets, direct/splash and delayed projectiles after changing weapon, BFG spray, punch hits/misses, biological and non-biological species, verified mechanical regions and fatal hits. Check for duplicate slaps, audible positioning/occlusion, punch balance, low and zero effects volume, heavy combat with channel cap.
- Test with Horror Gore off/on, Hit flinches off/on, Fluid Weapons off/on, and vanilla software fallback. Confirm existing death sounds, injuries, damage and RNG outcomes are unaffected. Compare deterministic demo/net simulation if supported by the local build.
- Profile audio CPU, body-motion CPU and FPS on a large SOLID map; tune gain or impulse strength only after gameplay comparison.

## 8. Provenance

Input SHA-256 fingerprints:
- `linuxdoom-1.10.zip`: `0f76441b4bc03e827678409dc200ac3935532ef7e309d2fad563d8ede106d842`
- `platform.zip`: `eeef8ee04e92df80e563a14be6e94f572dbf0b580bf266331d2bf075d9f2280f`
- `bloodimpact2-normalimpact.wav`: `ba63909dafcfb906fca694ab733ab41ac2d465d69e264ddde117482a4e5546b1`
- `bloodimpact2-wetblood.wav`: `f723c9cbc7087fe2be881c7020401da14d7a68d0b3b7c4f24b643d4852db89ab`
- `bloodimpact1-passthrough.wav`: `8007f69aca7c1308cf67ec2bc6a500d590ab67076aa24bae68e25912535e3533`

All packaged entries are modified or newly created relative to the uploaded source baseline; original WAV bytes are preserved. ZIP entry timestamps are Pacific/Auckland wall time (ZIP DOS timestamps do not carry a timezone). No generated executable, intermediate object, cache, repository metadata or unrelated source files are included.
