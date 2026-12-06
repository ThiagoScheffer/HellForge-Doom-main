# PRD — ArcWire Flight Disruption and Thermal Corpse Exclusion

**Status:** approved design; implemented in uploaded source snapshot; targeted native checks passed; complete engine acceptance pending.
**Implementation timestamp (Pacific/Auckland):** 2026-12-06T23:39:27+13:00
**Baseline:** user-uploaded `linuxdoom-1.10.zip` and `platform.zip`, updated 6 December 2026. Source changes use these uploads only; no remote source was substituted. The platform archive's paths are mapped under `platform/` in this patch.

## 1. Objectives and scope

1. Give ArcWire an opt-in environmental combat interaction with surviving conventional Cacodemons (`MT_HEAD`) and Pain Elementals (`MT_PAIN`) above genuinely damaging acid/lava.
2. Prevent thermally killed or combusted organic monster corpses from acquiring decomposition textures or corpse scavenger emitters, independently of cosmetic status cache lifetime.
3. Preserve native damage amounts, attacks, spawn/resurrection behavior, WAD hazard classification, acid dissolution, existing particle/emitter budgets and unrelated weapon modules.

Out of scope: ArcWire blockmap search optimization, new art, special damage multipliers, fall-impact damage, recovery timers, changes to normal flier immunity, global performance claims and new decomposition settings.

## 2. Flight disruption

**F4:** Mods / Weapon Categories, `ArcWire Flight Disruption`, config key `wcf_arcwire_flight_disruption`, default Off. Requires accelerated mode, WCF, module 7 (ArcWire) and Monster Environmental Damage. New grounding is gated at confirmed ArcWire health loss on a surviving monster, WCF module availability, supported session, stock flight flags and damaging native floor classification. Excludes Abyssal/summoned/held actors, player actors, no-clip/skull-flying actors and Proton capture. No map-wide terrain scan.

At injury, set `MF_ARCGROUNDED`, clear `MF_FLOAT`, `MF_NOGRAVITY`, `MF_INFLOAT` and cancel upward velocity only. Keep negative velocity, horizontal navigation, attack states, health and collision. `P_Move` no longer snaps a descending injured actor down to the floor; native Z movement handles falling. The Cacodemon's Advanced Tactics vertical movement is explicitly guarded. Support is checked against the damaging sector floor (including fresh SOLID support when active, within 1/64 map unit); reject uncertain support and raised floors. On contact reuse the original 32-tic floor-damage scheduling, acid dispatch and lava damage. Existing avoidance and hazard corpse queries recognize the injured actor; uninjured fliers remain immune. Leaving hazardous terrain stops its floor damage but does not restore flight. Turning the option Off prevents new injuries, not existing ones. Native resurrection resets actor flags to the original type flags.

## 3. Thermal corpse exclusion

Capture attribution at the actual fatal damage boundary before `P_KillMobj` clears runtime status. Recognize explicit lava, oil/incendiary, Hellfire, supernatural periodic burn and scoped ArcWire damage; thermal elemental kinds; active burn status; native Imp/Mancubus fire missiles; Arch-vile attack scope independently of optional elemental effects. Acid has its separate policy; ion, ordinary projectiles and nonfatal historical scars are not new thermal death causes. The explicit fatal-fire flag has priority over the acid flag because lava uses the same internal damage entry path. Clear obsolete Hellfire and incendiary exposure on ordinary death so recovered burn does not cause false corpse classification.

`MF_THERMALCORPSE` is a persistent actor condition. `P_MarkThermalDeath` accepts qualifying non-player dead monsters; `P_CorpseThermallyDestroyed` requires a corpse. Existing renderer decay and insect paths use a shared eligibility predicate, including the legacy charred-body checks. Actual environmental corpse lava reaction also marks the corpse and invalidates ambience. Acid dissolution and other environmental reactions retain their existing behavior. No new scavenger species or presentation system is introduced. The mark does not itself select a burnt sprite; existing visual pathways remain authoritative. Legacy visual charred statuses still exclude corpses by design.

## 4. Persistence, compatibility and performance

Two previously unused native 32-bit actor flag bits (30, 31) carry flight and corpse state. Actor size and serialized flag field layout are unchanged; native save archive copies actor flags. Injury is preserved on death to allow the existing hazard save trailer to recognize grounded monsters. New flags are cleared by normal spawn/resurrection type flags. DEHACKED actor flag parsing masks these newly reserved runtime bits and warns. Unusual custom numeric DEH flag masks using those formerly unused bits will therefore be sanitized; legacy saves containing them cannot be guaranteed unambiguous. Old saves without thermal provenance cannot reconstruct historic cause of death, although existing charred-body checks still apply. Actual save/load/resurrection remains an integration acceptance item. Existing visual reaction progress is transient and is not made persistent by this patch.

The hot path adds constant-time flags/predicates, bounded existing status queries and one fresh SOLID support query per eligible uninjured target contact. No additional global thinker scan, per-actor timer, unbounded record list, rendering loop, or larger particle budgets. No FPS benchmark was performed.

## 5. Source change inventory

| File | Change |
|---|---|
| `linuxdoom-1.10/p_mobj.h` | Reserve persistent runtime bits and actor/corpse helpers |
| `linuxdoom-1.10/d_deh.c` | Prevent external DEH flag assignment of internal runtime bits |
| `linuxdoom-1.10/p_hazard.h` | Injury-aware hazard predicate and flight API |
| `linuxdoom-1.10/p_spec.c` | Grounding eligibility, SOLID support and native hazard integration |
| `linuxdoom-1.10/p_enemy.c` | Descent-safe horizontal movement and hazard avoidance |
| `linuxdoom-1.10/p_tactics.inc` | Guard Cacodemon vertical tactic |
| `linuxdoom-1.10/p_arcwire_thermal.inc` | Confirmed ArcWire contact activation and fatal attribution |
| `linuxdoom-1.10/p_wcf_energy.inc` | Hazard integration dependency |
| `linuxdoom-1.10/p_wcf_energy.h` | Scoped thermal-contact API |
| `linuxdoom-1.10/p_inter.c` | Fatal thermal attribution before cleanup; injury-aware hazard record |
| `linuxdoom-1.10/p_elemental.inc` | Shared thermal classification and unconditional Vile attribution scope |
| `linuxdoom-1.10/p_weakpoints.cpp` | Burn-source dependencies and injury-aware hazard corpse/load eligibility |
| `linuxdoom-1.10/p_weakpoints.h` | Thermal classification API |
| `linuxdoom-1.10/p_incendiary.cpp` | Active exposure query and cleanup |
| `linuxdoom-1.10/p_incendiary.h` | Exposure lifecycle API |
| `platform/scene3d.h` | Default-off setting |
| `platform/settings_panel.cpp` | F4 control and gating; existing generic config persistence |
| `platform/scene3d/scene.cpp` | Setting application and shutdown reset |
| `platform/scene3d/body_motion.cpp` | Persistent corpse combustion and ambience invalidation |
| `platform/scene3d/decoration_ambience.cpp` | Shared decay/scavenger exclusion |

New test files: `tests/arcwire_thermal/test_native.c`, `run_tests.py`, `README.md`; this PRD is also new.

## 6. Verification record

Executed on the modified uploaded source in Linux:

- PASS: native regression runner (real `p_spec.c`, `p_weakpoints.cpp`; fixture dependencies). Grounding gates, flags, session restrictions, SOLID support fixture, 32-tic scheduling and floor damage dispatch; fatal-source discrimination, active/recovered burn fixtures, acid priority and corpse flag checks. Actor copy/reset is a layout-level check only.
- PASS: GCC GNU11 syntax checks on `p_spec.c`, `d_deh.c`, `p_saveg.c`.
- PASS: G++ C++17 syntax checks on `p_weakpoints.cpp`, `p_incendiary.cpp`.
- BLOCKED: complete engine compilation and game runtime. Uploaded archives omit root `weapons/weapon_definition.h`, SDL headers and complete root build/SOLID dependencies. No external implementations or fabricated compatibility headers were introduced.
- NOT RUN: actual ArcWire swept-hit path in-game, actual SOLID collision/vertical trajectory, complete Windows build, actual save/load and resurrection, fire-source integration, renderer visual checks, WAD and multiplayer regression, or FPS profiling. See `tests/arcwire_thermal/README.md` for acceptance matrix. Do not treat native fixture tests as proof of complete runtime stability.

## 7. Integration

Extract the patch ZIP at the root of the matching local committed HELLFORGE tree. Review the diff before building; these are complete replacement files based on the supplied snapshot, not a patch against a later divergent revision. Use the normal local build pipeline and execute the acceptance matrix. Suggested commit: `Add ArcWire flight disruption and thermal corpse exclusion`.
