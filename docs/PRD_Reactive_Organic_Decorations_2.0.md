# HELLFORGE — Reactive Decorations 2.0
## Organic Destruction & Demonic Feeding

**Revision:** 2.0 implementation candidate  
**Patch timestamp:** 2026-12-04T00:58:51+13:00 (Pacific/Auckland, NZDT)  
**Basis:** supplied `platform.zip` and `linuxdoom-1.10.zip`. The official root GitHub README is the documentation reference; the supplied code is authoritative for implementation. No remote code was merged.  
**Release status:** focused regression test and partial translation-unit validation passed; Windows build and game/runtime acceptance outstanding. Not a release-certified build.

## 1. Purpose and scope

Expand the existing reactive decoration system, not replace it. Verified stock organic props react to attacks, accumulate damage, emit blood and fragments, and leave finite organic remains. Existing lamp behavior and stock collision flags are retained. Feeding is optional and reuses the existing survival AI.

### Source-verified initial limitations

- Existing `reactiveFamily` recognized GOR1, GOR4 and POL1; radius callbacks were limited to lamp actors.
- Existing decoration artwork validation already identified GOR1–5, HDB1–6, POL1 and POL6 stock frames.
- Feeding excluded decorative actors. The native save path serializes actor health.
- These observations are from the supplied source, not assumed from upstream DOOM.

## 2. Actor coverage and integrity

| Sprite family | Native types | Initial integrity |
|---|---|---:|
| GOR1 A/B/C | MT_MISC51, MT_MISC60 | 35 |
| GOR2 A | MT_MISC52, MT_MISC56 | 30 |
| GOR3 A | MT_MISC53, MT_MISC58 | 30 |
| GOR4 A | MT_MISC54, MT_MISC57 | 25 |
| GOR5 A | MT_MISC55, MT_MISC59 | 30 |
| HDB1–6 A | MT_MISC78–83 | 45 |
| POL1 A | MT_MISC74 | 45 |
| POL6 A/B | MT_MISC75 | 45 |
| Placed ground corpses | MT_MISC61–64, 66–69 | 25 |
| Placed POL5 flesh | MT_MISC71 | 12 |

The 15 requested PNG names are covered by their underlying native sprite families, not by file-name substitutions. GOR1 and POL6 animation frames share damage. Admission requires matching stock actor and sprite, stock health/flags, approved artwork and no available voxel replacement. Hanging/impaled art uses the existing fingerprint validator; floor props use the native terminal state and base IWAD origin rather than new per-patch fingerprints. Exact appearance still requires validation with the actual IWAD. No new artwork files are required.

## 3. Damage and visual behavior

- Intact: native artwork. Damaged: positive remaining integrity above half; critical: at or below half; destroyed: zero. Shared palette variants retain pixel art.
- Native hitscan and melee callbacks admit organic props up to the native trace stop, with opaque sprite hit testing. Other hitscan callers use organic-only dispatch; original lamp admission is maintained.
- Native radius damage admits organic props with existing XY reach and sight plus vertical attenuation. Non-rocket missile contact and short traversed missile segments use nominal projectile damage (four times native base damage), without extra combat RNG or changing missile collision flags. Rockets rely on radius damage rather than duplicate contact damage.
- BFG projectile contact/travel is included through the missile path; the separate native BFG spray rays are not extended in this revision.
- Hanging reactions are damped, visual-only sprite rotations (up to 12 degrees), shared with hit testing. Only existing verified art supports this transform. No rigid-body simulation or real moving collision volume.
- Blood uses existing spray and droplet infrastructure; short-duration drips follow the reactive transform. Existing blood/gore settings and effect limits apply. Sounds use stock wet impact and rare player-pain samples on twitching/impaled living-family survivors, with per-actor cooldown; no new audio assets.
- Destruction emits bounded existing physical giblets where Advanced Gore permits. A generated native stock POL5 flesh pile falls under native gravity and settles; no bespoke falling full-body sprite, separate pole asset, or animated melting sequence. Native solid props keep their collision silhouette, with a dark damaged visual. Nonblocking hanging sprites retain a simplified suspension remnant. Placed floor bodies are removed after producing remains; destroying placed soft flesh produces no replacement food.
- Generated settled remains are removed on hazardous floors when existing hazard dissolution is enabled. This is a cleanup rule, not an animated acid/lava dissolution or new decomposition stage. The existing corpse decomposition subsystem is unchanged. Generated remains otherwise persist until eaten, hazard cleanup or level removal.

## 4. Feeding

F4 feeding option independently defaults off. Eligible injured Cacodemons and Pinkies use their existing target search, approach, consume and recovery pathways, including existing health limits. Settled nonblocking verified ground decorations and generated POL5 remains can be food. Suspended, solid, moving, hazardous, fully destroyed and cosmetic particles are excluded. Decorative food is not prey, does not count toward kills and does not become resurrectable; it cannot cure blindness or feed Arch-viles via the added route. Existing actor removal invalidates other consumers' references. Each generated pile is a finite one-time meal; cosmetic particles do not independently heal monsters.

## 5. Controls

F4 → World detail → Decorations:
- Reactive Decorations: existing master, unchanged default (off).
- Destructible organic decorations: existing category, unchanged default (on).
- Organic impact movement: on.
- Organic blood and gore: on, subject to global gore options.
- Organic reaction sounds: on.
- Organic destruction intensity: Reduced (50), Natural (100, default), Intense (150); cosmetic count only.

F4 → Monsters → Survival:
- Feed on organic decorations: off; requires Monster Feeding, Reactive Decorations and organic category.

The existing options serializer handles the new registered keys. Organic integrity persists when the feature is disabled; disabling it stops new damage and optional effects, not already committed destruction. Accelerated renderer, supported DOOM WAD and single-player non-demo sessions only.

## 6. Architecture and limits

Positive stock health encoding stores remaining integrity and the one-time remains-emission marker within native save records, without extending mobj layout, changing shootability or marking decorative actors dead. Cosmetic impulses, sound and drip timers are transient. On load, eligible organic state is lazily reconstructed from the persisted health. The completed marker is written before spawning remains. The existing per-tic sector pass completes queued destruction outside collision iterators. Generated POL5 food uses native health zero without setting corpse flags.

Limits: 512 tracked reaction states, 128 generated image variants, eight decoration hits per trace, 24 impact effects/tic, eight destruction effect bursts/tic, up to 128 generated native remains. The existing physical giblet and drop budgets remain authoritative; advanced physical fragments retain the existing large-map restriction. These are conservative bounds, not measured performance claims. At caps, cosmetic emission or new reactions can be suppressed. Native actors and existing art are reused. No new external runtime dependency.

## 7. Changed files

| Path | Purpose |
|---|---|
| linuxdoom-1.10/p_local.h | Native admission and callback declarations |
| linuxdoom-1.10/p_map.c | Hitscan, radius and projectile-contact routing |
| linuxdoom-1.10/p_mobj.c | Nonblocking projectile traversal |
| linuxdoom-1.10/p_feeding.inc | Decoration food integration |
| linuxdoom-1.10/p_weakpoints.h | Food callback declaration |
| linuxdoom-1.10/p_weakpoints.cpp | Food callback storage and standard header |
| platform/reactive_decoration_rules.h | Profiles, stages, persistent encoding and limits |
| platform/scene3d/reactive_decorations.cpp | Actor admission, damage, art, remains and lifecycle |
| platform/scene3d/internal.h | Renderer integration declarations |
| platform/scene3d/geometry.cpp | Frame and sway integration, reactive artwork/shadow |
| platform/scene3d/scene.cpp | Callback lifecycle and simulation update |
| platform/scene3d/spray.cpp | Blood and giblet integration |
| platform/scene3d.h | Option defaults |
| platform/settings_layout.h | F4 classification |
| platform/settings_panel.cpp | F4 options and serialization registration |
| tests/reactive_organic_decorations_test.cpp | Focused actor admission and integrity regression |
| docs/PRD_Reactive_Organic_Decorations_2.0.md | Design traceability and validation |

## 8. Validation actually performed

- Focused executable test: **PASS**. Compiles the actual reactive decoration translation unit with function/data sections, exercises all 27 admitted organic actor variants, rejects mismatched sprite identities and nonorganic candidates, verifies profiles, every integrity value, pending/completed destruction encoding, damage saturation and unchanged lamp integrity. Uses linker section GC to exclude unused renderer functions; no game is started.
- GCC C syntax checks: `p_map.c`, `p_mobj.c` **PASS**.
- GCC C++17 syntax checks: `p_weakpoints.cpp` (including `p_feeding.inc`) **PASS**.
- GCC C++17 syntax checks of `reactive_decorations.cpp`, `spray.cpp`, `settings_panel.cpp`: **PASS** with a temporary declaration-only SDL header shim. The shim is not in this patch, and this is not verification against the real SDL ABI.
- `scene.cpp` and `geometry.cpp`: complete compilation blocked by omitted project-root headers/assets (including scene/map/skin headers and weaponwheel assets). The supplied archives also lack the full Windows build environment and runtime IWAD. Full link, MSVC compatibility, runtime visuals, save/load, collision behavior, AI and frame performance are not verified. An existing z_zone.h literal-suffix warning was observed.

Focused test from repository root, using GCC or Clang with actual project SDL3 headers installed:

```sh
g++ -std=c++17 -O2 -ffunction-sections -fdata-sections \
    -Ilinuxdoom-1.10 -Iplatform $(pkg-config --cflags sdl3) \
    tests/reactive_organic_decorations_test.cpp -Wl,--gc-sections -o reactive_organic_test
./reactive_organic_test
```

The test includes the implementation intentionally and is a separate executable; do not add it to the game target. Compile using the normal local Windows VS Code project after applying the patch.

## 9. Required runtime acceptance before release

| Scenario | Expected outcome |
|---|---|
| Every requested GOR/HDB/POL sprite, including animations and solid/passable variants | Eligible stock flesh reacts; transparent pixels and support-only pixels do not; stages persist through frames |
| Hitscan, melee/saw, rockets, plasma and monster projectiles | Supported damage routes trigger proportionate effects; native enemy and world collision remain intact |
| Wall/vertical separation, direct collision, nonblocking projectile traversal | No through-wall organic damage; no duplicated rocket destruction |
| Repeated weak impacts and strong blast | Stage progression or immediate destruction, one completion only; stock pixel art retained |
| Damage and destruction with blood disabled | Gameplay destruction remains; no requested blood effects |
| Save/load when damaged, pending and completed | Integrity recovered, no duplicated remains; verify real save ordering |
| Injured Pinky/Cacodemon, two feeders competing | One finite meal, existing recovery cap, no double heal; feeding-off setting preserves original AI |
| Arch-vile, kill stats, blind monsters | No decoration resurrection, kill count or new blind cure |
| Hazard floor and ordinary ground | Existing enabled hazard cleanup; edible remains on safe settled ground |
| Lamp destruction and baked lighting | Existing behavior unchanged |
| Custom PWAD, Freedoom, voxel, classic renderer, multiplayer/demo | Existing compatibility guards; no unwanted substitution |
| Large-map stress and repeated reloads | No crashes or unbounded reaction/gore growth; profile with actual build |

## 10. Decisions and deferred work

The implementation selects a low-cost native pile instead of procedural full-body detachment and flattening, preserves solid collision rather than changing map traversal, and uses stock sounds and art to avoid unsupported asset dependencies. BFG spray integration, bespoke collapse/decomposition animations, per-frame fingerprints for floor corpses, exact stock-art hit-mask tuning, generated remains fragmentation and actual Windows/game verification remain follow-up work. These are material deviations or outstanding acceptance items, not completed features. The patch is suitable for local integration and validation, not a claim of production stability.

Suggested Git commit: `Expand reactive organic decorations and feeding`
