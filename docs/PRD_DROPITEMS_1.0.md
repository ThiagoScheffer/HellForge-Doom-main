# HELLFORGE — DROPITEMS 1.0
## Abyssal Rewards

Status: implemented against the latest supplied source archives; focused tests passed. Full native executable, gameplay and accelerated-renderer validation remain local acceptance tasks.

### 1. Scope and source baseline

The subsystem automatically maps stable Abyssal creature identity to rarity. No new monsters, item actors, gameplay state numbering, actor structure fields, shaders, external artwork, or build translation units are introduced. Existing native pickup semantics and normal monster death drops are retained outside the registered reward policy. Only source files changed against the latest supplied archives and self-contained test files/documentation are packaged.

Source archives SHA-256:

- `linuxdoom-1.10.zip`: `61b17435389decc1a12ba3e07296e6d9fe7ad812f904f40708bddb7b1befcfe5`
- `platform.zip`: `3c1e8d302e4cd2e5898a34831d591639232229c8e5e4171836928ea66b6dcfcb`

The native Abyssal registry already includes DarkLostSoul, Ghoul, BloodyLostSoul, HellRevenant and DemonMarine. All five existing IDs and AB01–AB04 formats are unchanged.

### 2. Reward policies

| Rarity | Default chance | Native reward |
|---|---:|---|
| Common | 80% | One of `MT_CLIP` (25%), `MT_MISC22` shells (30%), `MT_MISC18` rockets (15%), `MT_MISC20` cells (20%), `MT_MISC13` Berserk (10%) conditional on a successful roll |
| Rare | 100% | `MT_MISC12` Soul Sphere |
| Unique | 100% | `MT_MISC12` Soul Sphere and `MT_INS` partial invisibility |
| Legendary | 100% | `MT_MEGA` Megasphere (50%) or `MT_INV` Invulnerability (50%) |

All rates are map-latched. Ammo weights are relative among the non-Berserk share. Unsupported items are filtered and remaining positive weights normalized. If all positive Common weights are unavailable, use equal weights across compatible Common items. If all configured Common weights are zero, no reward. If only one Legendary item is compatible, use it regardless of the Megasphere weighting. Non-commercial game modes exclude Megasphere. A Unique bundle may contain only its compatible component; if no item in a tier is supported, nothing is created. There is no substitution into another rarity. Current Unique tier is policy-tested only because no Unique creature is registered yet.

Eligibility: player-attributed death by default. Optional monster-infighting setting allows an ordinary or registered monster source, but not unowned environmental damage. Only registered Abyssal actors qualify; summoned Barons are excluded. The first death notification owns the reward decision; repeated notifications of corpses or pending sources cannot enqueue another item. Native Abyssal actors already cannot be resurrected/respawned. When enabled, DROPITEMS owns DemonMarine's reward decision, including unsuccessful rolls; its old energy-cell drop is retained only when disabled. Normal monster drops are untouched. Native pickup effects, amounts, caps, duration and DeHackEd-adjusted balance remain authoritative; notably a dropped native clip is a half clip according to the original pickup path.

### 3. Lifecycle and safe placement

- `P_DropItemsDeath()` runs before `P_AbyssalDied()`/corpse flag changes in `P_KillMobj`; it selects compatible reward types and queues them, without nested position/sight/path queries or spawning actors during combat collision callbacks.
- `P_DropItemsTick()` runs after native thinker processing and Abyssal ticking. Fixed registry capacity: 64 combined pending/active pickup records; the current creature encounter caps are far below that. Up to four pending records attempted per tic, nine local candidate positions per record (36 position attempts maximum), round-robin scheduling and one-second retry window. No extra world actor scan during ordinary ticks. Metadata removed by `P_DropItemsForget()` in native actor removal.
- The exact source position or eight nearby offsets (48 units per axis) are considered, staying in the corpse sector. A prospective unlinked actor with no pickup/missile flags passes `P_CheckPosition`, ceiling/floor fit and floor-height-delta checks. Lateral placements also require `P_CheckSight` and a blocking-line traversal check. The floor support is resolved by the existing native positioning path including SOLID. Other tracked rewards are separated by at least 32 units along one horizontal axis; Unique's second reward begins at an offset. These conservative local checks are not a full player pathfinding proof. A blocked placement, missing source corpse, invalid/replaced identity, capacity exhaustion, or missing compatible artwork can result in no pickup. Never force a pickup through a blocked wall or create one floating at a flying creature's death height.
- New pickup actors use the normal allocation/linking/thinker path with an internal reward-only switch bypassing `ED_SpawnRandom()` for the unused pickup `lastlook` value. Selection uses its own map-seeded xorshift32 stream with rejection sampling, separate from original gameplay, Director and Abyssal spawn RNG. The normal spawn entry point preserves its existing behavior. No direct extra native gameplay RNG draw is added by reward selection or allocation.
- Rewards are tagged `MF_DROPPED` and cleared of `MF_COUNTITEM`; the native pickup branch does not increment original map item completion for them. Existing kill totals are unchanged. State animation and sprite-frame/lump checks reject incompatible or unsafe replacement item definitions before spawning. No additional native type or pickup routine.

### 4. Presentation

Original item artwork is unchanged. Optional bounded rarity particles use the existing impact-particle geometry and shared 512-particle cap, maximum six new reward particles per four simulation tics. Emission lasts up to one second, particle lifetime 0.45 seconds. Temporary local lighting selects the nearest two active rewards within 512 world units, fades over two seconds, and respects existing emissive/light budgets. Colors: gray-white, violet, amber, and crimson with gold particle accents. There are no added full-screen passes, render targets, shader layouts or custom textures.

MK-II scanner checks tagged reward actors through the existing bounded visibility ray (including opaque/masked and SOLID blocking); normal pickups are not relabeled. Displays rarity, native item name and source creature in top-center mode, compact item identification in the right-side mode. The live scanner toggle also disables native reward-ray selection. Existing visor/equipment availability requirements remain unchanged. No new overlay or permanent world label. Actual artwork visibility, particle contrast and scanner readability in-game still require testing.

### 5. Configuration

F4 → Abyssal → DROPITEMS. Persistent settings use the existing settings registry. The feature defaults on *when Abyssal Creatures is enabled*, while that master remains off by default. Gameplay controls apply at the next map/restart; saves with DR01 restore the saved gameplay policy. Visual controls are live.

| Key | Default |
|---|---:|
| `dropitems_enabled` | 1 |
| `dropitems_common` | 80 |
| `dropitems_rare` | 100 |
| `dropitems_unique` | 100 |
| `dropitems_legendary` | 100 |
| `dropitems_bullets` | 25 |
| `dropitems_shells` | 30 |
| `dropitems_rockets` | 15 |
| `dropitems_cells` | 20 |
| `dropitems_berserk` | 10 |
| `dropitems_mega` | 50 |
| `dropitems_infighting` | 0 |
| `dropitems_particles` | 1 |
| `dropitems_lights` | 1 |
| `dropitems_scanner` | 1 |

### 6. Save format: DR01

Independent suffix, appended after the existing AB suffix and consumed first on load. Fixed 1,608 bytes, little endian 32-bit words using the existing actor-index and byte helpers. Contains 16 header/policy words (version, enable, RNG, record count, four drop chances, four ammo weights, Berserk weight, Mega weight, infighting, scheduling cursor), 64 six-word records (pending corpse index, live pickup index, origin ID, item type, age, ordinal), then size and `DR01` magic. Actor references are native serialized thinker order, not raw pointers. Old saves lacking this suffix retain the current configured policy and start without reward metadata. No retroactive reward rolls. Save existing disabled policy if the Abyssal registry is active. Valid-length malformed payloads are consumed without restoring unvalidated records; malformed footer lengths are not consumed. Load checks bounded values, origin definition, tier/type, actor kind, item flags, corpse state, duplicate references; pending identity is revalidated before placement after the AB extension restores. Native pickup records are not duplicated by metadata loading. New format is not a backward-load guarantee for older executable versions.

### 7. Validation

Command: `python tests/validate_dropitems.py --ubsan --mesa`

- 8 native C and 2 native C++ syntax checks passed (six changed C units plus prior integration units); existing `z_zone.h` C++ string-literal warning remains.
- 200,000 Common trials: 159,995 rewards, 79.998% measured. Conditional item rates bullets 24.861%, shells 30.274%, rockets 15.195%, cells 19.741%, Berserk 9.929%.
- 100,000 Legendary trials: Megasphere 49.993%. 1,000 Rare and 1,000 Unique trials verify the exact bundles; endpoint, missing item, invalid tier, zero-weight, disabled selection and compatibility checks pass. These are deterministic policy trials, not measured gameplay odds.
- Actual native reward and Abyssal registry code exercised in isolated engine-service fixture with UBSan. Tests cover all five existing creature identities, pending and live DR01 records, old AB suffix compatibility, malformed data, duplicate rejection, player and optional monster source, blocked placement timeout and removal, invisible blocking-line check, sprite compatibility, dropped flags, DemonMarine ownership, metadata expiration and disabled policy. Existing creature regressions pass. Actual native item allocation, map collision and pickup routines are not exercised by the isolated fixture.
- Four rarity presentation colors and Legendary accent helper passed C++ assertions.
- Previous 172,811 night-policy assertions, 14,120 weather reconstruction cases and eight water-rain policy checks passed.
- All 16 adapted Mesa world/emission/present shader variants and previous shader execution checks passed. No shaders were modified. These are not native Vulkan/Metal validation.
- Full renderer compile attempt (`g++ -std=c++17 -fsyntax-only -Ilinuxdoom-1.10 -Iplatform platform/scene3d/scene.cpp`) stopped at missing `SDL3/SDL.h`. Root build configuration and IWAD not provided. Full native linking, GPU execution, actual SOLID item placement, item percentages in gameplay, save files across real maps, scanner appearance and performance unverified.

The tests include copies of the prior native fixture, night policy and shader regression under DROPITEMS-specific names so that existing project test files are not overwritten.

### 8. Local acceptance checklist

1. Extract at repository root and clean native rebuild. No shader regeneration required for this patch (no shader or GPU layout changes).
2. Enable Abyssal and DROPITEMS in F4; restart a map. Use existing `-forcebloodysoul -abyssalnight`, `-forceghoul`, `-forcehellrevenant -abyssalnight`, or `-forcedemonmarine -abyssalrain` as appropriate; they do not bypass original encounter conditions. DarkLostSoul can use its existing adjustable emergence chance.
3. Set Common chance 100%, Berserk weight 100%, kill BloodyLostSoul: one Berserk; restore weighting and check ammo drops. Kill DarkLostSoul and DemonMarine: one Soul Sphere each, no extra cells. Kill Ghoul and HellRevenant: one Legendary reward; test weights 100% and 0%. Restore defaults.
4. Kill a flying creature over a supported floor; check grounded placement. Test blocked walls, low ceilings, moving platforms and SOLID volumes; no inaccessible forced spawn. Verify the original monster and item statistics, ordinary monster drops and pickup effects. Verify infighting setting and DROPITEMS disabled fallback.
5. Save before and after collecting a reward, restore a save with existing reward, and check no duplication or reroll and correct MK-II label. Load AB01–AB04 saves where available.
6. Test all three presentation toggles, scanner occlusion, lighting budgets and readability. Check no native rendering regressions on the user's target build.

### 9. Future scope and decisions

The registry automatically applies rarity policy to future creature IDs. A future creature-specific loot override or equipment reward needs a new explicit policy hook; no such override or custom item is implemented here. Current Unique tier has no live creature. Conservative placement may forfeit a reward rather than violate collision constraints. The requested visual idea is implemented with reusable particles and lights, not an additional vertical loot beam. Native effects remain unchanged. These are deliberate bounded design decisions; in-game appearance and performance are not verified.

Commit suggestion: `Add rarity-based Abyssal DROPITEMS rewards and DR01 persistence`
