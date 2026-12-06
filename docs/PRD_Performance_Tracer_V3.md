# HELLFORGE — Performance Tracer V3

**Timestamp:** 2026-12-06 20:12:31 NZDT (UTC+1300) — Pacific/Auckland  
**Base:** Uploaded engine 2026.11.15.6; engine version unchanged. Report schema 3.  
**Status:** Implemented; focused host-side tests passed. Full Windows integration and runtime acceptance pending.  
**Commit:** `feat: add full-engine performance attribution v3`

## 1. Objective and evidence

The supplied MAP14 capture reports a 538.546 ms peak, including 530.435 ms outside the renderer. Multi-tic advancement correlates with the worst stalls; it does not establish causation. The uploaded source shows the existing frame sample occurs before evidence collection and the final audio update. V3 measures the complete interval between consecutive sampled presentations, rather than attributing the unmeasured interval to simulation by assumption. It preserves the V2 incident detector, renderer/visibility/light-mask diagnostics, spatial hotspots, capture windows and export system. This is a diagnostic implementation, not a stutter fix.

Authority: the two uploaded source archives are the exclusive implementation basis. The supplied settings, game log and schema-2 report establish the reproduction context. No remote implementation source was used. Actual MAP14 subsystem costs and root cause remain unverified until a new capture.

## 2. Architecture

- The Doom core owns a nullable C ABI hook table (`hf_perf_hooks`); the existing tracer registers it only when enabled. No SDL or GPU link dependency is added to the core. Renderer benchmark mode suspends hooks. Optional existing monster profiling remains independent.
- `EngineRecorder` uses the same monotonic SDL nanosecond clock as the presentation tracer, via callbacks. Fixed 64-entry stack; elapsed slices charged only to the innermost active scope. C wrappers preserve original early returns; C++ scopes use RAII.
- Open display and renderer scopes split at the existing presentation mark. Previous evidence collection, synchronous trace/incident bookkeeping and the main loop's subsequent sound update are assigned to the next interval. No double counting.
- For valid rows: sum of `engine_*_exclusive_ms` plus `unattributed_ms` equals `frame_ms` (allow float/CSV rounding). Inclusive total/max tic times and legacy renderer stage timings overlap exclusive times: never sum these into the V3 total.
- First frames, transition/context frames, incomplete tic intervals and malformed clock/scope states have `engine_valid=0`; timings and counts are blank. A tic crossing a presentation mark invalidates both partial intervals. Reset safely discards old tokens. Existing V2 incident eligibility remains intact.
- No new per-frame heap allocation, synchronous disk write, GPU synchronization, worker thread or audio-callback instrumentation. Main-thread elapsed wall time includes OS descheduling and blocking. GPU execution remains unavailable. Profiling overhead itself still requires real A/B testing.

## 3. Schema and semantics

V3 appends fields to existing `frames.csv`; retains all legacy columns and filenames. `session.json` declares `schema_version: 3`, `engine_timing_basis: main_thread_exclusive_wall_time`, GPU timing unsupported and retained/export estimate. Name-based legacy readers can continue reading old columns; fixed-width or schema-2-only readers need updating.

| Field | Meaning |
|---|---|
| `engine_valid`, `engine_detailed` | Valid attribution and detailed-mode status. |
| `real_tics`, `available_tics`, `requested_tics` | Last scheduler decision in the interval; standard scheduler values normalized by ticdup. Blank when unavailable. LAN host real is pre-cap elapsed tics; client real/available unknown. Single-tic mode requests one. |
| `executed_tics` | Actual completed game tic increments, standard/single/LAN. Not inferred from serials. A game tic can occur without advancing P_Ticker under pause/menu/slow-motion policy. |
| `total_tic_ms`, `max_tic_ms` | Inclusive total and largest completed tic wall time. LAN M_Ticker outside G_Ticker remains scheduler work. |
| `engine_input/scheduler/network_exclusive_ms` | Input/event handling, scheduler and NetUpdate; scheduler/network may include waiting. |
| `engine_tic/world/players/thinkers_exclusive_ms` | Tic, P_Ticker, player and thinker dispatch remainder, excluding measured children. |
| `engine_mobj/ai/sight/collision_exclusive_ms` | Detailed actor thinker, A_Look/A_Chase, P_CheckSight, position/move work. Actors and sight queries are not all monster AI. |
| `engine_solid_tick/support/sight/trace/edit_exclusive_ms` | Solid updates, support/sight/rays and sector/impact edits. Nested reconstruction charged to enclosing operation; root MapWorld implementation not supplied. |
| `engine_environment_exclusive_ms`, `engine_env_*_exclusive_ms` | Before-tic environment and detailed actor traversal/snapshot, fluids, bodies, weather, glass/wear, blood. Existing watchBodies calls preserved. |
| `engine_positional_audio/audio/ambience/acoustics/audio_lock_exclusive_ms` | Positional sound, audio updates/output, ambience, room/beyond measurement and SDL main-thread stream lock acquisition. Does not independently measure callback CPU, lock hold or unlock. |
| `engine_display/renderer/gpu_wait/trace_exclusive_ms` | Display, renderer remainder, CPU elapsed time in GPU command acquire/swapchain wait/submit, previous trace bookkeeping. GPU wait is not GPU execution or proof of GPU saturation. |
| `unattributed_ms` | Time outside instrumented scopes. |

Counters (`engine_` prefix): `command_saturation` is actual standard command-buffer full events; `thinker_visits` dispatched callbacks; `actor_visits` P_MobjThinker calls; `ai_idle_checks` P_SwarmIdleSkip calls including ineligible actors; `ai_idle_reuses` successful negative reuse; `sight_calls` P_CheckSight calls; `collision_calls` P_CheckPosition calls (P_TryMove also timed); `solid_support_calls` and `solid_sight_calls` include inactive/bypassed paths; their `_hits`/`_misses` count eligible cache lookups only, including verification hits; `audio_locks` acquisition attempts. Counters reset per interval and saturate, rather than wrap.

Basic records coarse timings and counters; detailed-only actor/sight/collision, solid query and environment subphase timings are blank in Basic, folded into parent scope or residual. Detailed preserves V2 light/material evidence. Audio locks/acoustics remain timed in Basic. No config migration.

### Incident classification

`incidents.json` appends primary/contributing classifications and engine validity. Summary lists peak exclusive timings, exact tics and residual. These describe the retained peak frame, not a proven initiating cause for an entire incident. Primary requires an exclusive group >=40% of frame and not smaller than residual; contributors >=20%. `MONSTER_AI_BOUND` requires timed AI actions >=half of simulation group. `SIMULATION_CATCHUP` is secondary only for >1 completed tic with >=40% inclusive tic time. This is not proof of an initiating scheduler problem. Existing renderer classifications remain as fallback; `UNKNOWN` remains when evidence is insufficient.

New classifications include scheduler/network, simulation, monster AI, solid geometry, environment, audio compute, audio lock, renderer prep/CPU, GPU/present wait, trace overhead, input and display. They are elapsed wall-time attribution labels, not CPU utilization measurements.

### Storage decision

V2 static retained/export estimate was capped at 16 MiB. V3's additional frame fields exceeded it. The new static estimate is capped at 24 MiB, preserving 2,048 history frames, 32 incidents and evidence limits. Host test estimate: 23,175,808 bytes (~22.10 MiB). This follows the existing model, not an absolute bound on RSS or allocator/transient overhead. Windows ABI must also satisfy the assertion. No change to engine build ID; schema 3 is the diagnostic compatibility marker. Use existing local release pipeline for any version bump.

## 4. Files changed

| Path | Change |
|---|---|
| platform/performance_engine.h (new) | Optional C hooks, phases, counters, scope helpers. |
| platform/performance_engine_record.h (new) | Bounded exclusive timing recorder. |
| platform/performance_trace.h | Engine data and capture/suspension interface. |
| platform/performance_trace.cpp | Hooks, boundaries, schema 3 exports, classifications, storage. |
| linuxdoom-1.10/d_main.c | Main-loop and single-tic timing, hook storage. |
| linuxdoom-1.10/d_net.c | Standard scheduler, network/input, saturation, exact tics. |
| linuxdoom-1.10/d_lan_impl.h | LAN scheduler budget and execution. |
| linuxdoom-1.10/p_tick.c | World, player, thinker and environmental timing. |
| linuxdoom-1.10/p_enemy.c | Detailed A_Look/A_Chase instrumentation. |
| linuxdoom-1.10/p_mobj.c | Actor thinker timing and counts. |
| linuxdoom-1.10/p_map.c | Collision/position/move instrumentation. |
| linuxdoom-1.10/p_sight.c | Sight instrumentation. |
| linuxdoom-1.10/p_swarm.c | Idle reuse checks and actual reuse counts. |
| platform/scene3d/scene.cpp | Environmental subphase scopes. |
| platform/solid_runtime.cpp | Solid update/query/edit timing and cache counts. |
| platform/i_sdl_sound.c | Ambience, acoustics and stream-lock acquisition. |
| platform/gpu3d/frame.cpp | Renderer/API timing and presentation mark. |
| platform/gpu3d/device.cpp | Benchmark isolation. |
| platform/settings_panel.cpp | Updated existing Basic/Detailed help. |

No deletions, new production translation unit, graphics setting, shader, asset, frame cap, scheduler policy, AI decision, collision rule, quality or audio-mix changes. Existing optional MP wrappers remain intact. No build-system changes anticipated; root build files not supplied, so local include paths and linkage must be confirmed.

## 5. Tests and limitations

From repository root with Python 3 and GCC/Clang-compatible C/C++17 (e.g. MSYS2/MinGW or Linux):

```sh
python tests/performance_tracer_v3/run.py
```

**PASS** — C bridge (C11 strict warnings), production performance_trace.cpp compiled/linked (C++17 strict warnings), nested time conservation, cross-frame splitting, audio and trace timing, exact counts/total/max tic, invalidation/reset/stale tokens/overflow/mis-nesting/backwards clock, Basic/Detailed, disable/suspend/resume, actual asynchronous exporter and CSV/JSON parsing. Synthetic 80 ms audio lock and 90 ms environmental multi-tic peaks correctly classified. The test SDL declarations and fake clock are restricted to tests; never use them in a production build.

**PASS syntax-only with actual uploaded headers:** d_net.c, p_sight.c, p_swarm.c, each with and without DOOM_MONSTER_PROFILING. **Conditional syntax checks passed** for d_main.c, p_tick.c, p_map.c, p_mobj.c, p_enemy.c with and without monster profiling using a temporary opaque declaration for missing `weapons/weapon_definition.h` (not packaged). This is not validation of the real dependency or linkage.

**Unverified:** full Windows/MSVC build, actual SDL3/Vulkan ABI, graphics/solid/audio translation units with missing root dependencies (including scene.h, map_source.h, map_world.h, weapons/assets), WAD gameplay, demo/LAN/headless regression, actual hardware overhead. The supplied archives omit required root build files and dependencies. No full engine build/run was performed. This is a tested diagnostic core and integration candidate, not a certified stable release. Root cause of the original stalls remains unknown.

## 6. Local acceptance and reproduction

1. Apply ZIP over the matching local committed source root; review Git diff/status. Build with existing Windows x64 VS Code task. Confirm the launcher uses the newly built binary, not the cached old one. Run relevant existing headless/monster profiling/demo/LAN/smoke tests where available.
2. Run the focused test. Confirm disabled tracer, Basic/Detailed, pause/menu, transitions, save/load, alt-tab, screenshots and benchmark mode work normally. No changes in simulation or audiovisual results acceptable.
3. Keep the supplied graphics settings. In F4 > Gameplay > Performance tracer: enable, target 60, Both, Detailed, minimum slowdown 250 ms, auto export off (same supplied configuration apart from enable). Apply on panel close. Load same MAP14 save and weather; repeat same route/actions for 60–120 s, manually export after reproducing stalls. Repeat captures where practical.
4. Confirm schema 3 in session.json; valid intervals in frames.csv; match peak serials and deduplicate overlapping history/incident rows. Sum exclusive values and residual excluding legacy/inclusive fields. Investigate a large residual instead of interpreting it as zero.
5. Compare tracer off/Basic/Detailed on repeatable hardware runs with external frame-time capture for tracer-off data. The <1% added profiling overhead goal is unverified. Do not use suspended V3 benchmark mode as evidence of enabled overhead. Compare median/P95/P99/max and count >100 ms; use Basic if Detailed materially perturbs the workload.
6. Send complete new report ZIP and last-game.log. If audio lock dominates, investigate mixer contention; solid query/edit, instrument specific reconstruction/cache eligibility; environment, isolate specific effect group; AI/collision/sight, use actor and idle counts; scheduler/GPU wait, investigate queue/presentation; trace overhead, reduce synchronous report-copy costs. No fidelity reductions until the responsible subsystem is measured.

## 7. Rollback

Revert the local patch commit or restore modified files from the exact uploaded baseline and remove only new headers/tests/PRD. Existing config keys and prior V2 report files require no rollback migration.
