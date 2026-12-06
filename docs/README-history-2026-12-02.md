> **Historical snapshot:** Previous main README, preserved for technical detail and historical evidence. Menu names, feature status and defaults may have changed. See the [current documentation index](README.md). Relative links have been adjusted for this location.

# DOOM: HELLFORGE by Thiago Scheffer

**Classic DOOM. A more physical world. Your rules.**

**Windows x64 · C / C++ / C# · SDL3 · Vulkan · GPLv3**

[Play and configure](#download-and-play) · [Latest features](#whats-new-in-hellforge) · [Combat immersion](#kinetic-horror-and-physical-bodies) · [Lighting and atmosphere](#global-sun-33--celestial-lighting) · [Performance](#solid-performance-10--large-map-frame-stability) · [Feature catalog](#feature-catalog) · [Build from source](#building) · [Developer resources](#developer-resources) · [Credits](#source-and-credits) · [Visual showcase](#visual-showcase)

![HELLFORGE launcher artwork](../launcher/hero.png)

DOOM: HELLFORGE is a personal Windows fork of the classic DOOM source, built on
Tuin-Doom-Enhanced and the DERP / Duct-Tape DOOM renderer. It preserves the
recognizable pixel-art identity of DOOM while expanding its combat presentation,
lighting, destructible environments, monster behavior and the atmosphere of
rooms left behind after a firefight.

Play close to the original game or tune an immersive horror experience through
**F4**. Cosmetic enhancements are separate from optional gameplay-changing rules,
so players can choose the experience they want. The source, native tests and
feature reports are available for developers interested in how the engine works.

> Why? Because we love DOOM. I wanted to build something personal, shaped by
> my own taste. — Thiago Scheffer

**Source update — 2 December 2026 (Auckland).** HELLFORGE now includes the
Global Sun 3.3 lighting foundation, smooth eye adaptation and selective bloom,
dynamic day/night and local-time skies, living weather, a procedural night sky
with stars and a Milky Way-like band, optional Mars and nighttime Moonlight,
and more varied wind ambience. Enhanced invisibility and species-specific
blood effects extend combat immersion. Rain descent, pickup grounding, glass
reflections, settings organization and audio linkage have received targeted fixes.
SOLID Performance 1.0 enables guarded optimizations automatically, expands the
exact sight cache and reduces redundant visibility and reflection work. Earlier
Fluid Ammunition, Fluid Plasma, HUD, Rain 2.2 and corpse-reaction improvements
remain documented. See [what's new](#whats-new-in-hellforge) and
[performance](#solid-performance-10--large-map-frame-stability).
These are source updates; the documented build identifier is unchanged.

**Documented source baseline: `2026.11.15.6`** · [Build instructions](../BUILDING.md) ·
[Documentation](../docs/README.md) · [Change history](../docs/changes) · [Bug and debugging log](../Log-Status.md)

## Download and play

1. Build or obtain `DOOM-Hellforge.exe`.
2. Launch it and select a compatible Doom, Doom II, Final Doom, or Freedoom IWAD.
3. Add WAD/PK3 add-ons in **ADD-ON LOADOUT** and choose the active level WAD in **MAP WADS**. The selected map launches first, followed by the add-ons in load order. Use **PLAY GAME** to start.
4. Use **GAME SETTINGS / TABS** before launching, or **F4** in-game, for graphics, lighting, combat and other preferences. Apply your changes to save them. Use F4 Find to locate an option by name or key.

Launcher quick tools open the last log and graphics config. **CLEAR ALL / FRESH
START** backs up and resets preferences/add-ons while keeping saves and IWADs.

Commercial IWADs are not included. Windows x64, a Vulkan-capable graphics
driver, and .NET Framework 4.5+ are required for the supplied launcher.

The launcher stores extracted resources, backups, crash logs, and its lighting
cache under `%LOCALAPPDATA%\DOOM-HellforgeLauncher`. Game settings and saves
use `%APPDATA%\Local Games\DOOM Hellforge`; screenshots are saved beside the
launcher in `Screenshots`.

## What's new in HELLFORGE

Recent updates focus on coherent celestial lighting, living skies, combat
immersion and large-map frame stability, alongside weapon presentation, HUD
readability and environmental liquid flow. Source patches, focused regression
checks, developer-reported playtests and packaged releases are distinguished.

| Highlight | What changes in the game |
| :--- | :--- |
| **[Global Sun 2.0–3.3](#global-sun-33--celestial-lighting)** | Aligned celestial direction, weather-responsive direct and indirect illumination, stained glass, diffuse sky access, moving-door relighting and scalable persistent cache. |
| **[Optical Lighting & Exposure 1.0](#optical-lighting-and-exposure-10)** | Frame-smoothed adaptation, selective material bloom and warm dusk glare; legacy modes remain available. |
| **[Dynamic Atmosphere & Living Weather 1.0–1.3.1](#dynamic-atmosphere-and-living-weather)** | Optional day/night or local-time clock, independently changing clouds and rain fronts, stars, galactic band, Mars, nighttime moon and dynamic wind. |
| **[Dystopian Ambient 2.0](#dystopian-ambient-20)** | Optional HD pixel-art architecture beyond the playable level, with five environments, depth-separated haze and independently powered windows, signs and beacons. |
| **[Enhanced Stealth & Species Effects 1.0–1.1](#enhanced-stealth-and-species-effects)** | Invisible players evade new idle acquisition until witnessed attacks or expiry; Lost Souls and Spectres no longer produce ordinary biological blood effects in supported play. |
| **[Rain & Pickup Contact 1.0](#rain-and-pickup-contact-10)** | Falling rain curtains move downward smoothly; grounded pickups receive small floor-clipped contact shadows. |
| **[SOLID Performance 1.0](#solid-performance-10--large-map-frame-stability)** | Default-on guarded visibility optimization, 65,536 exact negative sight entries, 256 MiB ray budget, demand-driven glass probes and deterministic baked light grouping. |
| **[Fluid Ammunition 1.0](#fluid-ammunition-and-plasma)** | Separate buckshot and slug reserves, alternative ammunition pickups and right-button switching; corrected Modern HUD alignment. Find it under F4 → Mods → Weapons. |
| **[Fluid Plasma 1.0–1.4.1](#fluid-ammunition-and-plasma)** | Charged Ion and Thermal profiles, integrated muzzle energy, dynamic charging audio, animated pixel fire, burning monster pain sounds and non-overlapping charge HUD. |
| **[Settings and HUD consistency](#settings-and-hud-consistency)** | Both weapon features move to Mods → Weapons; a launcher schema patch restores the profile binding and organizes persistent F4 controls. Modern HUD ammo rows use measured text bounds. |
| **[Rain 2.2 — Natural Surface Flow & Roof Drainage](#rain-and-blood-effects)** | Fine wall-aligned streams, wet trails, smaller drips, roof-edge drainage and independent crimson runoff in Blood Hell, extending Dynamic Rain 2.0. |
| **[Reactive Decorations 1.0](#reactive-decorations-10)** | Direct gunfire can break selected hanging bodies and floor lamps in the accelerated renderer. |
| **[Demons Immersion 1.0](#demons-immersion-10)** | Nearby Cacodemons leave blue saliva streaks and small floor pools, charging Cacodemons puff blue vapor, and nearby Pain Elementals shed mouth embers. |
| **[Smart Persistent Lighting Cache 2.0](#smart-persistent-lighting-cache-20--m1)** | Compatible lighting stages restore on restart, save load, and map revisit. The loading screen distinguishes cache restoration from baking. |
| **[Universal Atmospheric Fog](#universal-atmospheric-fog--sprite-and-voxel-coverage)** | Outdoor sprites and voxels receive the active haze at their world position. Indoor exposure follows the same sector rules as nearby geometry. |
| **[Storm & Environmental Immersion 3.0](#storm--environmental-immersion-30)** | Lightning threads between mountain layers, lights outdoor surfaces and nearby openings, and can ignite dead trees. Rainy storms cycle between calm and gusty conditions. |
| **[Environmental Corpse Reactions](#environmental-corpse-reactions-10)** | Corpses, supported ragdolls, and gore fragments can dissolve in acid or char and collapse in lava. |
| **[Incendiary Barrels](#incendiary-barrels-10)** | Optional destructible burning barrels leak oil when hit and leave damaging flames when ruptured. |
| **[Kinetic Horror](#kinetic-horror-and-physical-bodies)** | More expressive impacts, physical fragments, temporary wall adhesion, soft material movement, wet deposits and positional impact audio. |
| **[Physical Bodies](#physical-bodies-10--environmental-contacts-and-stable-ragdolls)** | Supported monster sprites become physically posed bodies that react to walls and floors, settle and retain their generated pixel-art appearance. |
| **[Deep Wounds & Visceral Giblets](#deep-wounds-and-visceral-giblets)** | Latest developer-tested cosmetic batch: shaded wound presentation and more recognizable fragment artwork, without new gameplay injury rules. |
| **[Living liquid surfaces](#living-liquid-surfaces--acid-and-lava-bubbles)** | Optional bubbles form and pop on selected animated acid and lava floors, with subtle ripples. |
| **[A living environment](#recent-atmospheric-rendering-and-cosmetic-fx-updates)** | Moving skies, soft sun shafts, animated textures, corpse scavengers and organic decay. |
| **[Survival and encounter AI](#latest-survival-and-encounter-updates)** | Optional feeding, retreat, pursuit, infighting and encounter controls, independent of cosmetic gore. |
| **[Modern HUD and launcher](#recent-gameplay-hud-environment-and-ai-updates)** | Configurable run statistics, reusable add-on loadouts, persistent settings and medical recovery options. |

### Dystopian Ambient 2.0

In **F4 → Atmosphere → Dystopian Ambient**, turn on the accelerated renderer,
Immersive Sky and Deep Sky to use this optional backdrop. **Auto** selects a
profile for supported skies. Manual profiles include **Phobos**, **Deimos**,
**Earth Megacity**, **Earth Industrial** and **Lunar**. The feature defaults to Off.

**Low** uses the original procedural middle ring. **Medium** uses HD architecture
in the far and middle rings. **High** adds the near ring and industrial plumes.
Density changes the distribution of structures, and infrastructure power
changes which grouped windows, service circuits and beacons are lit. Blackout
and Architectural emission Off both leave the structures visible in ambient light.
Global Fog controls the added haze, and Optical bloom controls the halo from
powered architecture. Living infrastructure Off freezes the architecture's
smoke, flicker and beacons.

See the [architectural contact sheet](../docs/assets/dystopian/architecture.png)
and the [implementation report](../docs/changes/Dystopian-Ambient-2.0.md).

### Fluid Ammunition and Plasma

Two optional weapon extensions build on the Fluid Weapons pack. Enable them in
**F4 → Mods → Weapons → Fluid Ammunition / Fluid Plasma** in supported
single-player sessions. The original primary attacks remain available.

- **Fluid Ammunition 1.0:** the shotgun has a separate slug reserve. Backpacks and
  bonus shell boxes supply slugs; the right mouse button changes ammunition mode.
  Blue slug artwork, colored notifications and enhanced ammunition audio are
  individually configurable. [Original implementation](../docs/changes/Fluid-Ammunition-1.0.md).
- **Fluid Plasma 1.0:** hold alternate fire, then release to discharge using
  5–15 cells from the existing reserve. Ion can briefly interrupt eligible
  monsters and arc between contacts; Thermal can apply burning damage over time.
  Select Ion, Thermal or Selectable and configure the profile-switch key.
  [Original implementation](../docs/changes/Fluid-Plasma-1.0.md).

| Increment | Player-facing improvement | Engineering |
| :--- | :--- | :--- |
| **1.1 — Integrated Energy Charging** | Visible energy buildup at the plasma muzzle, with electric arcs and soft glow. | Existing weapon presentation consumes the native charge snapshot; no change to the charge rules. |
| **1.2 — Native Dynamic Charging Audio** | Continuous charging hum changes pitch and volume with stored energy; charged release has a distinct sound. | Build-time embedded WAVs, cached decoding, circular sinc interpolation, a dedicated SDL3 mixer voice and scoped native release callback with original-sound fallback. |
| **1.3 — Pixel Fire & Burning Reactions** | Irregular six-frame flames, hot cores, embers, smoke and positional monster pain audio replace the earlier geometric Thermal particles. | Dedicated five-second visual envelope, bounded particle emission and audio-only cooldowns; no added stun or damage. |
| **1.3.1 — Linker compatibility** | Same visual and audio behavior. | Optional thermal-voice callback avoids linking the full sound/settings system into isolated weakpoint and wound tests. |
| **1.4 — Settings integration** | Both weapon sections appear together on Mods → Weapons. | Existing keys and persistence retained; launcher parity patch supplied separately. |
| **1.4.1 — HUD ammo alignment** | Buckshot, Slug, Ion and Thermal text, reserve/capacity, charge cost and charge bar use separate measured rows. | Actual pixel-font metrics drive layout at 50–100% scale, including all three Modern HUD placements. |

**Dependencies:** Fluid Plasma requires the Fluid Weapons pack and accelerated
rendering. The native charging/discharge and burning pain audio currently
requires FluidWeapons SFX and the Fluid Plasma Sound switch. Thermal pixel flames
require Elemental Combat FX; periodic burn damage independently requires Elemental
Damage Over Time. The enhanced visual/audio work does not change the existing
charge or damage balance.

**Verification:** the developer reported passing tests for the 1.1 charging
presentation and 1.2 audio update, then confirmed all tests passed and committed
the 1.3.1 linker repair. The 1.4 and 1.4.1 patches were supplied with focused
layout tests; complete local runtime acceptance of those patches has not been
reported in this update.

### Settings and HUD consistency

The F4 layout now routes Fluid Ammunition and Fluid Plasma to **Mods → Weapons**
instead of Mods → Smoke. All 13 controls, including the profile key binding,
retain their existing configuration identities.

The launcher settings audit found that the XML schema was generated from the
current panel but flattened many categories and omitted the plasma profile key.
A corrected schema and launcher navigation patch restores the persistent F4
controls to their corresponding categories and pages, with config-only numeric
tuning separated from ordinary settings. The audit counted 413 native persistent
controls and 73 additional config-only tuning keys in the supplied snapshot.
These counts describe that snapshot, not a permanent limit.

Atmospheric Polish 1.3 further reorganizes the native F4 pages without renaming
existing persistent keys. Find remains available for controls moved from older
pages. The revised atmospheric/lighting/audio layout is described in
[Atmosphere and lighting settings](#atmosphere-and-lighting-settings).
The earlier launcher parity patch does not establish parity with these subsequent
native menu changes; regenerate and verify the launcher catalogue before packaging.

The permanent schema generator correction, Monster Weapon Drops choice
verification and a Windows launcher build/navigation check remain open. The
corrected schema must not be overwritten by a stale extraction workflow.

The Modern Compact and Modern Tactical ammo panels now measure each text row
before placing reserve/capacity, alternate ammunition or charge cost, and the
progress bar. Key icons and the background follow the block dimensions. Classic
and Speedrun HUD presentation are unaffected. Focused geometry/raster checks
passed; full in-game widescreen coverage remains to be confirmed.

### Reactive Decorations 1.0

Enable **F4 → World detail → Decorations → Reactive Decorations** in single
player. The feature is Off by default. Supported stock GOR1, GOR4, and POL1
decorations show damage and can shed physical fragments according to your gore
settings. With **Shootable lights** enabled, breaking COLU, TLMP, or TLP2 fixtures
extinguishes their dynamic, fog, and baked light. Solid decorations keep their
original collision.

Turning the feature off stops new damage. Existing damage clears when you load
another level or a savegame. Compilation and runtime validation are pending.
[Artwork coverage and implementation details](../docs/changes/REACTIVE-DECORATIONS-1.md)

## Kinetic Horror and Physical Bodies

HELLFORGE's combat presentation combines palette-aware sprite artwork, cosmetic
physical simulation, lighting and sound. These systems retain the game's own
damage, monster states and gameplay movement. Existing optional combat rules such
as critical parts and monster weak points remain separate.

### Kinetic Horror 2.0 — physical gore and impact feedback

**Advanced Gore** offers Classic, Enhanced and Horror modes. Enhanced remains the
established default; Horror is an opt-in presentation profile.

- More expressive body reactions and coordinated cosmetic impact feedback.
- Physical giblets that scatter, collide with surfaces and settle. Selected soft
  fragments can temporarily cling to solid walls, flatten, sag and detach.
- Thick surface deposits, existing wall runoff and temporary wet highlights that
  respond to scene lighting before drying.
- Material-specific movement and positional impact sound using the existing
  procedural sound bank.

Use **F4 → Combat** (or Find) to select **Advanced Gore → Horror**. Enable Blood,
Flying flesh fragments and the relevant wall-blood options. Heavy impact reactions,
Sticky wall fragments, Soft fragment deformation, Wet gore deposits and Heavy
impact sounds can be controlled independently; Impact strength ranges from
0.5 to 1.5. Existing prerequisites still apply, including Wet blood shine for wet
deposits and hit/death reactions for heavy body motion.

**Under the hood:** a bounded, fixed-step cosmetic fragment system uses the
existing palette-aware atlas, collision queries and decal manager. Wall anchors
are validated against their supporting geometry. The 64-piece total, 24 combined
stationary pieces, eight attached-piece subcap and 12-piece burst limit are
retained. Advanced Gore is restricted to eligible maps with fewer than 200
kill-count monsters. The limits are resource policies, not measured FPS gains.

[Settings registry](../duct-tape-doom-main/platform/settings_panel.cpp) ·
[Fragment simulation interface](../duct-tape-doom-main/platform/gore_giblets.h)

### Physical Bodies 1.0 — environmental contacts and stable ragdolls

**Fatal Headshot Effects** is an opt-in control under **F4 → Combat → Deaths**.
Natural and Horror use the moving head of supported ragdolls to place a short
blood spray on confirmed lethal headshots. With Blood and Blood spray enabled,
droplets can mark nearby surfaces and fresh ceiling marks can drip briefly.
[Fatal Headshot Reactions implementation and playtest](../docs/changes/FATAL-HEADSHOT-REACTIONS.md)

Ragdoll deaths bring the original supported monster sprites into an articulated
relief representation without requiring replacement 3D models. Natural and
Cinematic modes build on that foundation with more coordinated settling after
supported wall contacts and steadier generated pixel-art images.

| F4 → Combat → Deaths | Purpose |
| :--- | :--- |
| **Ragdoll deaths** | Opt in to rigged sprite physics for supported monsters (off by default). |
| **Flying ragdolls** | Allow the existing cinematic blast movement and wall rebounds (off by default). |
| **Physical Bodies: Legacy** | Retain the established ragdoll presentation (default). |
| **Physical Bodies: Natural** | Enable restrained contact assistance and stable sprite reconstruction. |
| **Physical Bodies: Cinematic** | Stronger contact damping; Flying ragdolls remains a separate option. |
| **Environmental body contacts / Stable ragdoll sprites** | Independently control the two new improvements. |

**M1 — Environmental contacts:** horizontal hip motion is damped briefly after a
validated torso contact with a fixed wall. Open-floor falls and blast rebounds
bypass this additional assistance. The original 11-point solver, four substeps
and six constraint passes remain unchanged.

**M2 — Stable reconstruction:** projected pixel alignment is anchored to the
initial spine reference. Expensive sprite reconstruction is budgeted separately
from physics, allowing three ordinary and two reserved urgent builds per game tic.
Deferred bodies reuse a valid cached image with matching placement, or an ordinary
death sprite while waiting for their first card. Settled images are cached after
successful final reconstruction.

**Acceptance:** the developer reported that M1/M2 gameplay testing passed, with
a substantial improvement in immersion, and committed the source. No new frame-time
benchmark is claimed. The visual corpse can settle away from its underlying
actor; feeding and resurrection still use the gameplay actor. Unsupported artwork,
floating monsters and matching voxel models may use their existing presentation.

[Validation guide and test commands](../docs/physical-bodies-validation.md) ·
[Ragdoll implementation](../duct-tape-doom-main/platform/scene3d/ragdoll.cpp)

### Deep Wounds and Visceral Giblets

The latest Kinetic Horror 3.0 development focuses on a simpler visual extension
rather than independent skeletal limbs or multiple ragdolls. Deep Wounds is
intended to give damage artwork an opaque, recessed appearance instead of the
transparent openings of classic Wound Holes. Recognizable original pixel-art
fragments add visual variety to the existing material-based giblet system.

The approved design separates cosmetic appearance from simulation: major fatal
appearance variants are applied only after the game has resolved the death, and
featured artwork substitutes for existing admitted giblets rather than expanding
simulation budgets. The existing animations, gameplay damage and physics rules
remain the authority. No additional skeleton is required.

**Development status:** the developer reported that testing of this latest batch
passed. Exact final option keys, asset inventory, supported species and the scope
of the ragdoll appearance bridge have not yet been confirmed in the public source
snapshot used for this README update. In particular, the optional Lost Soul skull
and smoke effect is not listed as a confirmed feature here. The latest local test
acceptance is not a claim of exhaustive compatibility or performance certification.

### Explosive Dismemberment 1.0

With Horror mode, flying fragments and Recognizable Gibs enabled, supported
explosions that trigger native extreme deaths use recognizable anatomy in up to
four existing giblet slots. Zombiemen and Shotgun Guys can scatter a head, two
human legs and soft tissue. Imps can scatter two demon legs plus heavy and soft
tissue. All pieces share the existing fragment limits and physics solver.
Pinky retains its existing explosive viscera. Full Pinky fragmentation and
ordinary limb removal remain outside this version.

### Recommended immersion setup

Start with accelerated sprite rendering and enable **Blood splats and pools**,
**Blood spray and trails** and **Wet blood shine**. Choose **Advanced Gore → Horror**
and leave its relevant child effects enabled. Under **Combat → Deaths**, turn on
**Ragdoll deaths** and select **Natural** first. Try **Cinematic** and separately
**Flying ragdolls** to compare more expressive presentation. Keep **Stable ragdoll
sprites** enabled. Use the latest wound presentation options when available in your
build. These are suggested preferences, not changed defaults.

For atmosphere, try the existing Immersive Sky Environment, Living Surfaces,
Decoration Immersion and Corpse Decomposition individually. On very large maps, retain the default guarded optimizations and use the
performance report to identify the bottleneck before reducing visual quality.
SOLID visibility dominated the measured DiE.wad startup stalls; renderer
workloads vary by map.

### Living liquid surfaces — acid and lava bubbles

Under the existing **Living Surfaces / Texture Immersion** controls, **Acid bubbles**
and **Lava bubbles** add procedural surface activity to nearby animated nukage and
lava floors. Acid uses small forming and popping bubbles; lava has slower molten
bubble motion and subtle glowing rims. Both add ripples using the existing surface
presentation. The options are subordinate to Living Surfaces and are cosmetic;
existing hazardous-floor rules remain unchanged. These settings are present in the
public settings registry. No separate performance benchmark is available.

**Lighting tip:** if Sky light produces uneven indoor transitions, try enabling
Window light alongside it (with Baked static lights where required). This resolved
the developer's observed configuration issue; it is not a claim that every baked
lighting artifact has been eliminated. The current Sky light tooltip also recommends
this combination.

## Physical Environment Lighting 1.0

Choose **F4 → Lighting → Global illumination → Illumination model**. The selection is saved as
`lighting_model` in `graphics.cfg`.

| Model | Interior lighting |
| :--- | :--- |
| **Enhanced** (default) | Keeps the established sector lighting, minimum brightness and room-darkening controls for maximum WAD compatibility. |
| **Source-driven Hybrid** | Keeps 25% of authored interior ambient light, drops the minimum and reduces how much sector brightness limits recognized fixture output. |
| **Physical Environment** | Keeps 5% of authored interior ambient light, drops the minimum and lets recognized powered fixtures emit independently of sector brightness. |

The two source-driven models require accelerated 3D, baked static lights and
emissive textures. Disabling any prerequisite uses Enhanced and preserves your
selection for when all three are enabled again. F4 enforces these dependencies
and disables the Enhanced room-darkening controls while a source-driven mode is
active. The launcher's generated catalogue lists the choices without enforcing
their runtime dependencies. The classic software renderer keeps its existing
lighting. Switching modes refreshes direct light, bounce and the baked sprite
grid when enabled. Map-lighting stages use the effective mode where it changes their inputs.

Outdoor ambient policy and the [Global Sun](#global-sun-33--celestial-lighting)
sun, sky and window-light algorithms continue to apply. Outdoor lamp classification still reads the saved
room-darkening settings. Door spill, sector light flow and nighttime window spill
still use authored-light approximations. Flicker and lamp destruction update
direct light. Some indirect light can remain until a full bake refreshes it.
Maps that rely on invisible authored lighting can appear darker. Performance
impact has yet to be established.

### Material light coverage

In Hybrid and Physical, clipped wall spans use the brightness and position of
their visible emissive texels. Narrow floor and ceiling strips can cast light
where they overlap a glowing repeat, including when the full repeat's center
falls outside the sector. BSP pieces share one sample per connected repeat.
Indicator-only point groups reach up to 88 map units and display-only groups
up to 128.
Ordinary fixtures, diffusers, fire, glass and custom masks retain their existing
point radii. Bake-only pools still use the area-light path. Clipped coverage
has a work limit, and full-repeat samples remain available after that limit.

Extinguished emitters retain the nominal data needed to light up again.
Off or destroyed fixtures release live slots immediately in the source-driven
presets. Powered sources still fade as they go out of range. Decorative light
and fixture fog copies use their current power. Existing animated texture
frames update their live output, and permanent emissive material replacements
refresh the direct bake and its dependents.

For custom artwork, place a same-size PNG in `Emissive/walls/NAME.png` or
`Emissive/flats/NAME.png` beside `graphics.cfg`, or point `-emissive` at a
different mask directory. PNG brightness and alpha define emission over opaque
artwork. A valid black mask disables emission. A wrong-size or unreadable
mask falls back to the built-in rules. An explicit mask can also enable an
`OFF` variant, with destroyed instances still taking precedence. Reload the
renderer resources after editing masks. Cache identity follows any changes
to the generated light sources and the resolved mask data used for
stained-glass tracing.

### Smart Persistent Lighting Cache 2.0 — M1

**Cache map lighting** under F4 → Lighting is on by default (use Find if
coming from the older Baked at level load page).
The disk cache can restore sunlight coverage, direct light, the static sprite
grid, bounce light, ambient occlusion and sky visibility, and sector light
flow. Each stage checks the map, material, and lighting data it actually uses.
Level preparation still builds the geometry, stages GPU uploads, and applies
live changes such as doors and broken lamps.

The first load after upgrading fills the new cache entries. The Windows
launcher and direct engine use
`%LOCALAPPDATA%\DOOM-HellforgeLauncher\Cache\Maps` by default. The cache keeps
its 1 GiB disk budget; Global Sun 3.3 raises the decoded entry limit from
64 MiB to 128 MiB. Oversized stages calculate normally while other compatible
stages can restore. Format-1 payloads remain compatible when their complete
cache identity matches.

In Release/Vulkan tests, E1M1 restored all six stages on death restart with zero
bake dispatches. In Doom II MAP01, ten warm restarts and ten warm save reloads
each restored all six stages every time. The MAP01 warm preparation medians
rose from 705 to 771 ms for restart and from 698 to 757 ms for save reload.
Sunder MAP02 restored five stages and recalculated direct light, whose output
exceeded the historical 64 MiB entry limit. This result predates the 3.3 limit increase. [Dependency audit, benchmarks, and test results](../docs/changes/RELOAD-LIGHTING-CACHE.md#smart-persistent-lighting-cache-20--m1)

## Global Sun 3.3 — Celestial lighting

Global Sun 2.0–3.3 unifies the visible celestial source with the world lighting
reference. Floors, walls, masked openings, actors, glass, sun shafts and material
highlights use consistent source direction and visibility. Local lamps and
emissive materials remain independent of the celestial master control.

| Milestone | Improvement |
| :--- | :--- |
| **2.0–2.1** | Aligned sky disc, CPU visibility and shader direction; directional surface lighting and bounce, corrected oblique stained-glass projections, actor illumination and material highlights. |
| **2.2–2.3** | Live attenuation for rain, curtains, dust, snow, smoke and mist; optional spatial cloud shadows and height-aware actor exposure with bounded visibility reuse. |
| **2.4–2.5** | Celestial master switch, aperture-shaped direct sunlight and source-side validation of exposed stained glass; blocked or sheltered panes cannot act as unconditionally sunlit sources. |
| **2.6** | One canonical sun, cool Moonlight or crimson Blood Eclipse source, sharing existing bake infrastructure. |
| **2.7–2.8** | Separate celestial glass transmission and indirect illumination from artificial light where auxiliary atlas storage permits. Runtime weather and tint modulate those contributions independently. |
| **2.9** | Diffuse atmospheric skylight uses baked sky access and episode-specific tint. Inward window fill uses sky access rather than synthetic inward lamps; outward authored night lighting retains its own path. |
| **3.0 / 3.0.1** | Original cloudy, Clear breaks and Dusk profiles for recognized Phobos, E4 and brown Doom II skies; Phobos terrain-profile and hidden-sun selection repair. Cloudy has diffuse fill without ordinary directional sunlight. |
| **3.1** | Local moving-sector sky-access/AO updates, targeted narrow-aperture sampling and adaptive pitched-view exposure. |
| **3.2** | Broad diffuse sky reflections on glossy materials, celestial relief highlights, softer cold Deimos ice sheen and episode haze/scattering refinements. |
| **3.3** | Streaming cache codec, 128 MiB decoded entries, contiguous packed-channel access, bounded relight scan regions and inactive celestial shader-work rejection. |

**Controls:** F4 → Lighting → Natural light contains Global celestial illumination,
Sky light, Window light, cloud shadows and sunbeams; sky appearance and the clock
are under Atmosphere → Day & night / sky. The celestial master disables solar,
lunar and eclipse illumination without disabling independent lamps or lightning.
Dynamic cloud shadows remain optional. Manual Moonlight and Blood Eclipse use
artistic source energies and tints rather than physical lux calibration.

**Engineering:** the existing CPU visibility bake, packed floor/wall/ambient
channels, bounded actor-height cache and existing worker pool remain the foundation.
Diffuse sky access is separate from direct sunlight and bounce. Local moving-door
updates reuse coarse sample anchors and update packed visibility/AO, including
when direct sun is zero. The sky-access update has a bounded local radius and
sparse aperture samples; it is not exact global light transport. Celestial bounce
cloud modulation is an approximation at the receiving surface. Auxiliary atlas
allocation failures retain the documented fallback paths; they do not guarantee
fully independent celestial contributions under memory pressure.

Global Sun 3.3 streams RLE cache I/O through a 64 KiB scratch buffer while retaining
full decoded-payload checksum validation and atomic publication. The 1 GiB disk
budget and existing auxiliary-layer allocation limits remain. Relighting scans
marked row/column ranges rather than unnecessary atlas cells. No new GPU bake
system is introduced.

**Validation:** the developer reported all Global Sun 3.3 tests passed and closed
the lighting milestone. Focused numerical tests cover profile rules, packed
channels, codec/layout parity and relight bounds. The DiE.wad warm-cache runs
below are observed loading results, not an isolated Global Sun FPS comparison.

### Optical Lighting and Exposure 1.0

**F4 → Lighting → Optical effects** provides smooth eye adaptation, selective
bloom and dusk gaze glare. The existing 35 Hz light meter is retained, while
presentation adapts per frame in logarithmic exposure space. Brightening and
darkening use different time constants (0.45 s / 1.8 s); pauses, menus, resets
and long frame gaps are handled without accumulating an artificial exposure jump.
Dark celestial scenes keep a restricted compensation ceiling; the clock adjusts
that ceiling as daylight returns.

| Setting | Configuration | Default |
| :--- | :--- | :--- |
| Eye adaptation | `eye_adaptation`: Off / Smooth / Classic stepped (0/1/2) | Smooth |
| Optical bloom | `optical_bloom`: Off / Selective / Legacy (0/1/2) | Selective |
| Bloom intensity | `optical_bloom_intensity`: 0–1.5 | 0.65 |
| Celestial glare | `celestial_glare`: 0/1 | On |

Selective bloom favors small LEDs, warnings and accents over broad displays,
diffusers and text. Turning bloom off skips its existing passes without disabling
emissive world lighting. Legacy bloom at intensity 1.0 restores the original
source weights and composite scale. Dusk glare adds a restrained, gaze-dependent
halo inside sky compositing, not a fullscreen lens flare or final-image exposure
histogram. Nearby sky can retain some halo when the disc is behind a silhouette.

Focused optimized C++17 and UBSan tests passed 24 exposure curves and 4,646
material-weight combinations. Full GPU appearance and runtime performance were
not established by those fixtures.

## Dynamic Atmosphere and Living Weather

The atmospheric clock extends the existing celestial and weather systems instead
of running another lighting engine. The developer reported the 1.0 gameplay tests
passed. Subsequent 1.1–1.3.1 source updates add visual and audio refinements;
focused tests passed, with complete runtime acceptance not separately reported.

| Control | Behavior |
| :--- | :--- |
| `atmospheric_clock` | 0 Off (authored/default), 1 Dynamic day and night, 2 Real-world local time. |
| `atmospheric_cycle_minutes` | Full simulated day in 6–60 active gameplay minutes; default 12. |
| `weather` | 0 Never, 1 Authored episodes (default), 2 Always, 3 Dynamic weather. |
| `moonlight` | Optional lunar phase at night with clock active; existing manual permanent moon when clock is off. |
| `mars_sky` | Optional Mars replaces the visible solar disc on supported Phobos/Deimos skies; default off. |
| `dynamic_wind_ambience` | Smooth variable wind gain, default on; off restores original wind behavior. |

### 1.0 — Clock and living weather

- Dynamic time starts at noon in a running process and advances with active game
  tics; phase persists across maps in that process, but is not a new saved-game
  field. Local time reads the computer's offline local clock and smooths time
  jumps. Dawn is 05:00–08:00, daylight 08:00–17:00, dusk 17:00–20:00 and night
  otherwise. Clock changes modulate direct, diffuse, bounce, sky and exposure
  contributions without rebaking every time step. The source direction is fixed.
- Dynamic rain is independent of clock selection. Recognized Phobos, Starport
  and Burning City environments may begin a map inside a rain front (30% chance)
  or develop one during play. Calm periods of 60–240 active seconds precede
  gathering clouds, developing rain, sustained rainfall/gusts, weakening and
  clearing. The current timed sky returns as the front passes; wet surfaces dry
  through the existing wetness system. No gameplay RNG or monster behavior changes.
- Deimos retains its icy/blizzard identity. Inferno and Blood Hell retain their
  themed weather and use a crimson eclipse cycle where eligible instead of an
  Earth-like day/night sky. Clock and dynamic weather use supported accelerated
  single-player Doom sessions, recognized stock artwork and existing prerequisites;
  unsupported replacement skies retain authored behavior. LAN, demos and Arcade
  retain compatibility guards.

### 1.1–1.2 — Night stars, changing clouds, reflections and Mars

- Procedural, direction-anchored emissive stars appear on supported clear nights
  in Phobos, Starport and Burning City, with smooth rain/cloud and horizon masking
  and footprint-aware filtering. Clouds and foreground geometry can obscure them.
- Recognized Phobos/E4/Starport sky presets follow an automatic clear/overcast
  blend when the clock is active. Seeded smooth 100-second cloud control points
  create clear, broken-cloud and overcast periods even with rain disabled. Dusk
  follows the clock, not random time jumps. City retains its own smoke identity;
  its original heavy cloud cover can still obscure stars.
- Glass reflection probes now invalidate captured daylight when the optical
  daylight/cloud epoch changes. Uncaptured panes use current-mood approximations;
  SOLID Performance 1.0 further makes captures demand-driven. The epoch is
  quantized with hysteresis, not a per-frame exact reflection simulation.
- Phobos manual Dusk selects a terrain valley and raises the canonical sun for
  improved visibility between mountain layers. Automatic dusk retains the stable
  reference and changes its disc/halo appearance. Parallax, foreground structures
  and weather can still occlude the disc.
- Mars view uses a fixed, Mars-facing direction with an approximate 42.4° apparent
  diameter from Phobos and 16.6° from Deimos, based on mean orbital distances.
  Procedural mineral/dust coloration, polar cap and artistic phases use existing
  sky textures. This is not planetary surface cartography or an ephemeris; the
  visual planet does not introduce a second baked light source.

### 1.3–1.3.1 — Atmospheric polish and audio repair

A subtle Milky Way-like galactic band, irregular dust lanes and increased stellar
concentration enrich clear nights. Rare amber, red and blue-cyan points suggest
planetary objects without claiming real astronomical positions. Existing cloud
and weather masking remains authoritative; the galactic band reuses existing noise
samples, with no new render pass or texture.

Daylight transitions into the warm, enlarged dusk sun, then into cool Moonlight
when enabled (28% of the solar reference at full night), or a dark starfield when
not. Solar and lunar illumination share fixed baked direction/visibility; there
is no simulated orbit or per-tic rebake. Hell retains eclipse precedence. Mars
can coexist with the optional nighttime lunar disc.

During water rain, redundant wind-blown grit, Starport dust, procedural Burning
City fires/smoke/ash, incoming dry portal particles and outdoor decorative embers
are suppressed. Indoor particles, actual artificial lights, rain, runoff and
lightning remain; Deimos and Hell's authored weather is preserved. Original
painted sky flames cannot be erased by these procedural switches. Some effects
switch at the rain threshold rather than fading.

Dynamic wind ambience alternates quiet conditions and smooth gusts using
level-seeded control points. Dry gain varies from 8–60% of the original nominal
field and returns toward full gain during heavy rain. Room/distance attenuation,
rain audio and unrelated ambient sounds retain their own paths. The 1.3.1 repair
uses existing `r_levelserial` and `gametic` inputs and moves the wind setter to
its owning audio module, removing the extra dependencies that caused isolated
computer-presence and movement-audio linker errors. Standalone C11/linkage and
144,000 wind/rain fixture cases passed; the actual MSVC targets remain to be checked.

### Atmosphere and lighting settings

The native F4 registry keeps the existing persistence keys while organizing
related controls together. These are the revised groups; Find is useful when
moving from an older saved configuration or launcher catalogue.

| Category / page | Related controls |
| :--- | :--- |
| Atmosphere → Day & night / sky | Clock, duration, sky profiles, immersive sky, moon, Mars, eclipse, celestial disc and glare. |
| Atmosphere → Weather / Air & particles | Rain, storms, wetness, environmental wind, dust, fog and particle effects. |
| Atmosphere → Episodes / Decorations / Footprints | Episode identity and existing environment detail groups. |
| Lighting → Global illumination | Model, baked lights, bounce, ambient occlusion and ambient brightness. |
| Lighting → Natural light | Celestial illumination, skylight, windows, sunbeams and cloud shadows. |
| Lighting → Live / Flashlight / Optical effects | Dynamic and emissive lights, flashlight, bloom and eye adaptation. |
| Audio → Ambience | Ambient sound volume, dynamic wind and machinery preferences. |
| Mods → Weapons | Fluid Ammunition and Fluid Plasma. |

Manual cloud selection is retained for clock-off play; the F4 manual selector
is disabled while the atmospheric clock is configured on, and eligible skies
choose their profile automatically. The 1.3 registry comparison retained
all 405 recognized original keyed options in that snapshot, adding only
`dynamic_wind_ambience`. This is not a current universal setting count.

### Rain and Pickup Contact 1.0

Distant storm curtains previously moved upward because their phase advanced from
the bottom. Rain now descends from a stable world-space top with fading ends,
sector-anchored phase and interpolated game time. Normal impact splashes can
still rise after striking the floor. Existing wetness, penetration and runoff
rules are preserved.

Ground-bound pickups now receive a soft contact patch scaled to sprite/actor
size and local illumination. One shared 32×32 RG8 mask uses the existing shadow
batch; floor-polygon clipping and interpolated sector heights prevent obvious
spill over ledges and support moving floors. Floating, ceiling, liquid, sky-floor
and fixed-colormap cases are excluded. Existing mirror passes omit the contact
batch.

Monsters with direct celestial exposure now project floor shadows. Health and
armor bonuses, medkits, backpacks, rockets, rocket boxes, cells and cell packs
also project shadows from the sun and local lights. Use **F4 → Lighting → Global
illumination** to toggle **Item shadows** or adjust their strength.

Health vial sprites use translucent blue glass that catches nearby light and
projects a blue tint. The nukage barrel liquid, medkit cross and selected armor
and cell LEDs receive soft emissive accents. The LEDs vary with their frame or
game time, and the nearest accents cast a small amount of colored light.

## Enhanced Stealth and Species Effects

**Enhanced invisibility** (`enhanced_invisibility`, default on) is an optional
single-player AI rule in F4 → Monsters → AI. An active partial-invisibility
power prevents new idle sight, sound-target and flashlight acquisition; Spectre
shadow flags do not count as the player's power. Already acquired targets retain
their normal chase, melee, missile and inaccurate aiming behavior. Expiration
restores ordinary acquisition.

The 1.1 witnessed-attack hotfix lets eligible idle monsters with geometric line
of sight react to the invisible player's weapon-noise event, even if the attack
misses. Blocked, physically blind and otherwise ineligible actors retain their
restrictions. Normal wake sounds/state actions are used, no new reveal timer or
lingering global target is created, and ordinary damage retaliation stays intact.
A weapon event may scan eligible idle thinkers once; large-map cost is unmeasured.
Multiplayer/LAN, demos, Arcade and No Target keep their compatibility rules.

Lost Souls and Spectres use ordinary impact puffs rather than biological blood
in supported native play; the accelerated renderer omits their blood spray,
pools, smears, bloody wound/skin variants and related biological gore effects.
Crusher damage, death artwork, critical/weak-point damage and non-biological
body reactions remain intact. Spectres are distinguished from ordinary Pinkies.
Native blood/puff and crusher behavior falls back in demo/network compatibility
modes; cosmetic exclusions may still apply. No replacement skull/fire effect or
new monster damage rule is introduced. Focused acquisition, species and witnessed
attack regressions passed; complete real-map integration remains unverified.

## SOLID Performance 1.0 — Large-map frame stability

DiE.wad MAP01 exposed major native simulation stalls on a 21,542-line,
15,404-subsector map with 1,413 dormant monsters at entry and 5,509 Boom
scrollers. Native profiling attributed approximately 13.58 s of 20.75 s of
measured simulation-tic work to SOLID visibility. Removing glass captures
reduced startup geometry but did not remove the roughly five-second freeze.
The existing exact negative-result cache was initially disabled; extended
verification later checked 637,112 cached negative results with no observed
mismatch, including 6,251 sector invalidation events. Blasts and collapses
were not exercised in that verification session.

| Observed pre-patch DiE.wad result | Measurement |
| :--- | :--- |
| Cold / warm map preparation | About 20.69 s / 2.08 s; four of six lighting stages restored on the warm run. |
| Short / extended exact-result reuse | 80.36% / 32.09% cumulative hits (different gameplay routes and verification conditions). |
| Extended 128 MiB ray-cache run | 5,184 mesh evictions; motivated a larger budget. |
| Latest pre-patch gameplay, cache on / 256 MiB | 5,203.57 ms worst frame, P95 150.63 ms, P99 261.76 ms, 209 retained frames over 100 ms. |
| Final recovered gameplay period | 59.68 sampled FPS, P95 19.15 ms, P99 21.30 ms. |

The latest trace retains 2,000 unique eligible frames, not an unbiased full-session
average. These measurements precede the consolidated performance patch and do not
prove a speedup from it. Different routes and diagnostic modes are not deterministic
A/B tests. GPU execution timestamps are unavailable.

### Default-on performance policy

Performance Defaults 1.0 is included in the consolidated SOLID Performance 1.0
source update. Normal eligible gameplay needs no optimization-enable launch flags.
The existing SOLID game mode itself is not forced onto classic play. Fresh settings
request hierarchy/region and actor optimizations, conservative sprite filtering,
ambush sight reuse and idle-monster hibernation automatically. Existing saved
explicit F4 preferences and all compatibility/fallback guards are respected.
Diagnostic and verification modes remain opt-in.

| Consolidated change | Implementation |
| :--- | :--- |
| Exact negative visibility cache | 65,536 entries (four-way, exact coordinates/heights), up from 16,384; about 2.52 MiB in the test fixture. Positive results are not cached. |
| Ray-mesh cache | Default 256 MiB maximum budget (not a preallocated 256 MiB); applied during initial map setup and save restoration. |
| Native acquisition prefilter | Existing facing and melee-range rejection before expensive SOLID sight in eligible sessions; all-around searches and sound ambushes retain their path. Same-action failed flashlight sight reuse is exact. |
| Ray adapter | Avoid redundant world initialization and profiling work; authoritative three-ray calculation retained. Optional cold/warm timing at MapWorld API boundary. |
| Invalidation | Coalesce generation changes when no live result remains, retaining mutation counters and invalidating all live results when necessary. |
| Idle monster reuse | Limited to eligible pristine SOLID maps with exact cache on and verification off. Sector motion invalidates; destruction, collapse, save restoration and verification failure revoke readiness. Modified definitions and original excluded modes remain guarded. |
| Glass probes | Glass Reflections off disables cached probes and live mirrors while preserving transparency, damage, tint and simple reflections. Lazy atlas, one nearby eligible probe per frame within 1,024 units, rather than four; actual secondary views determine culling bypass. |
| Mirror selection | Skip wall scans for candidates that cannot improve the selected mirror or hysteresis candidate. |
| Lighting cache fingerprints | Baked decoration flicker groups now hash stable spawn metadata, not memory addresses. Matching duplicates may share a group. Existing cache input validation remains intact. |

Demand-driven glass captures can leave distant windows or shards on simpler
reflections longer; actual secondary views still receive required geometry.
The stable light grouping changes affected cache keys once and should allow
repeatable identities with identical source metadata. Actual six-stage warm
restoration remains to be confirmed after the patch.

**Focused validation:** optimized and UBSan tests passed 600,000 randomized cache
iterations, 51,840 native acquisition comparisons, 262,144 hierarchy comparisons,
65,536 stable-group comparisons, launch policies and mutation/fallback scenarios.
In 1,000 synthetic mirror-selection fixtures, wall tests fell from 33,901 to 3,827
with the same selected mirror. These fixtures are not a full engine/GPU run.

**Remaining work:** full MSVC/CTest build, actual WAD frame-time measurements,
destructive geometry and save/load correctness, and GPU reflection checks. True
conservative backend geometry rejection, spatially localized invalidation,
mesh construction/traversal acceleration and full destruction-aware hibernation
are not yet implemented. They require the missing parent SOLID map/volume sources
and proof of equivalence. DEHACKED-modified monsters can remain ineligible for
idle reuse. The five-second startup freeze is not confirmed fixed. No reduction
in perception distance, coordinate quantization or artificial AI reaction delay
is introduced as a performance shortcut.

## Feature catalog

The broader feature set includes both recent changes and earlier implementation
reports. Historical validation results below retain their original test scope.

| Feature | What players get | Engineering highlights |
| :--- | :--- | :--- |
| **[Global Sun and optical lighting](#global-sun-33--celestial-lighting)** | Coherent sun/moon/eclipse lighting, diffuse sky access, aperture shadows, bloom and adaptation. | Shared CPU bake, separated celestial channels, streaming cache and guarded relighting. |
| **[Dynamic atmosphere and weather](#dynamic-atmosphere-and-living-weather)** | Day/night clock, local time, evolving clouds/rain, moon, stars, galactic band and optional Mars. | Existing sky/weather/light paths with live modulation, optical epochs and bounded cosmetic effects. |
| **[SOLID Performance 1.0](#solid-performance-10--large-map-frame-stability)** | Automatic guarded performance optimizations for ordinary launches. | Exact negative cache, facing prefilter, limited idle reuse, prioritized probes and stable cache source identities. |
| **[Enhanced stealth and species effects](#enhanced-stealth-and-species-effects)** | Idle invisibility protection, witnessed attacks, bloodless Lost Souls and Spectres. | Native acquisition guards and shared species-specific visual policy. |
| **[Rain and pickup contact](#rain-and-pickup-contact-10)** | Correct downward rain and grounded pickup sprites. | Interpolated sector-anchored rain and shared clipped soft shadow mask. |
| **[Speedrun HUD 2.0](#speedrun-hud-20)** | Classic, Colored and Dynamic stats, color-coded health/armor/ammo, key indicators and optional text shadow. | Semantic and state-dependent colors, configurable intensity, existing layout and HUD-only behavior retained. |
| **[Medical Supply Recovery](#medical-supply-recovery-10)** | Unused healing remains on the ground as a small recovery pack, available for later pickups. | Exact integer healing conservation, variable-value packs and partial consumption; classic behavior remains available. |
| **[Corrosive Barrels 2.0](#corrosive-barrels-20--shared-liquid-effects)** | Acid splashes adhere to walls, run downward and coat exposed sprite monsters with dripping green liquid. | Shared blood-liquid physics, decals and procedural textures with independent acid material ownership; cosmetic additions. |
| **[Rain 2.2](#rain-and-blood-effects)** | Water and crimson streams follow walls, ledges and exposed roof lips; exposed combat blood washes away in normal rain. | Shared surface-flow geometry, independent liquid reserves, cached support validation and bounded detail budgets. |
| **[Fluid Ammunition and Plasma](#fluid-ammunition-and-plasma)** | Alternative shotgun ammunition, charged plasma, dynamic sound, pixel flames and readable HUD indicators. | Native charge state, embedded WAV resources, dedicated mixer voice, bounded cosmetic particles and isolated audio callbacks. |
| **[Flashlight Monster Awareness](#flashlight-monster-awareness-10)** | Idle monsters can detect the player when directly illuminated, even when facing away. | Reuses the flashlight beam, visibility checks and normal idle-to-chase transition; optional gameplay behavior. |
| **[Imp Fireball Avoidance](#imp-fireball-avoidance-10)** | Imps can skip fireball attempts predicted to be blocked by another living Imp. | Bounded projectile-path queries, normal chase fallback and pre-spawn revalidation; geometry coverage and performance remain unverified. |
| **Immersive Sky Environment** | Moving layered clouds and distant rocky, icy, industrial, or infernal horizons, selectable through F4. | Three parallax horizon layers; WAD-sky-tinted pseudo-volumetric clouds; continuous wind; Off/Auto/manual profiles without changing map geometry or sunlight bakes. |
| **Soft Sun Shafts 2.0** | Smoother, less pixelated beams with gradual edges and depth transitions. | Removes 32-level alpha quantization and ordered dithering in the sunbeam shader; replaces stepped noise motion with continuous drift. |
| **HUD bloom ghosting fix** | HUD text and graphics no longer cast misplaced dark copies across bright emissive surfaces in the tested configuration. | Corrected bloom-mask sampling for the three-layer HUD texture atlas while retaining emissive textures. |
| **Progressive Monster Skin Damage** | Injuries, scratches, and blood increase as supported living monsters lose health. | Three health-driven artwork tiers; stock-sprite identity checks; reusable cached variants; independent of Wound Holes and gameplay bleeding. |
| **Corpse & Decoration Immersion** | Delayed flies, ground worms, and corpse-specific scavengers bring small encounters and biological decorations to life. | Reusable ambience profiles, deterministic selection, existing particle renderer, resurrection cleanup, and a hard cutoff at 200 spawned kill-count monsters. |
| **Corpse Decomposition & Organic Decay** | Selected corpses progressively dry and discolor; at Stage 2 their scavengers and associated blood pool disappear. | Map-wide gameplay-time aging, 2/5/8/10-minute F4 delays, eight stock monster types, cached palette-aware sprite variants, owned-pool cleanup, and the same 200-monster performance gate. |
| 🎯 **[Sprite-based headshots](../docs/changes/CRITICAL-PARTS.md)** | 2× human headshots, per-pellet hits, and shots through transparent sprite gaps. | Uses the displayed frame, rotation, mirroring, and silhouette; shares impact coordinates with attached wounds. |
| 👁️ **[Monster weak points](../docs/changes/ENHANCED-MONSTER-COMBAT.md)** | Heads, eyes, faces, brains, and mechanical legs have distinct combat rules. Weapon choice matters. | Monster profiles, conservative region classification, projectile provenance, and damage multipliers that do not stack. |
| **[Elemental Damage 2.0, combat notifications & Speedrun HUD](../docs/changes/ELEMENTAL-DAMAGE-2.md)** | Optional Imp/Mancubus fire damage, blue plasma burns, charred Cacodemons, colored combat events and session metrics. | One authoritative DoT stream per actor, v6 status saves, bounded event queue and event-based session history that survives checkpoint reloads. |
| **[Elemental combat & injury reactions](../docs/changes/ELEMENTAL-COMBAT.md)** | Cosmetic fire, blue plasma burns, charred corpses, Mancubus stagger, wounded Baron aggression and Arch-vile health siphoning. | Confirmed health-loss provenance, bounded local donor queries, immutable corpse artwork variants and versioned actor status saves. |
| 👁️ **[Eye Injuries 2.0](../docs/changes/EYE-INJURIES.md)** | Blinded Cacodemons and Pain Elementals show closed, bloodstained eyes until they recover by eating a corpse. Eye hits can also provoke ten seconds of Spider Mastermind rage. | Procedural stock-sprite variants, fingerprint-validated eye masks, suppressed injured-eye glow and shared texture caching. |
| 💥 **[Impact feedback & frenzy](../docs/changes/MONSTER-FEEDBACK-AND-STATUSES.md)** | Metal-leg sparks, headshot confirmation, and close super-shotgun hits that can provoke infighting. | Confirmed-impact events, per-discharge bookkeeping, bounded particles, and preserved attacker attribution. |
| **[Survival escape & frenzy retaliation](../docs/changes/SURVIVAL-ESCAPE-AND-FRENZY-RETALIATION.md)** | Wounded Cacodemons/Pinkies retreat to feed; Arch-viles hunt living prey; same-species frenzy opponents can retaliate after frenzy ends. | Bounded searches, earned healing, timed combat fallback and opponent-specific missile provenance. |
| 🩸 **[Progressive bleeding & survival AI](../docs/changes/MONSTER-SURVIVAL-AI.md)** | Three bleeding tiers; wounded Pinkies and Cacodemons can seek food and recover health. | Timed actor statuses, bounded food searches, collision-aware approaches, lifecycle cleanup, and versioned save extensions. |
| 🗺️ **[Large-WAD compatibility](../docs/changes/BIG-WAD-COMPATIBILITY.md)** | Larger textures and maps can load beyond original engine limits. | 32-bit texture offsets, uncompressed XNOD support, checked allocations, blockmap rebuilding, and configurable zone memory. |
| ⚙️ **[Settings that stay saved](../docs/changes/F4-SETTINGS-PERSISTENCE.md)** | Applied F4 choices survive quitting, Low-FX launches, and settings export/import. | A comment-tolerant config reader and same-directory temporary writes that preserve the previous file on failure. |
| ↩️ **[Use-to-load after death](../docs/changes/DEATH-SAVE-RECOVERY.md)** | Press Use after dying to return to the last save written or loaded in the current session. | An optional death-flow hook into the normal loader, with ordinary map restart when no usable save is available. |
| **[Launcher tools & settings tabs](../docs/changes/LAUNCHER-TOOLS-AND-SETTINGS.md)** | New forge icon, animated Arch-vile/fire, log/config shortcuts, backed-up fresh start and tabbed preferences. | Historical launcher report: 355 F4/balance controls, config-preserving edits and IWAD-sourced animation; saves remain intact. |
| **Launcher map and add-on loadout** | Keep a reusable add-on selection while switching between separately listed map WADs. | Map WADs are detected from map markers; only the selected map is launched before the ordered add-ons. Existing mixed lists migrate automatically. |
| **Organized F4 settings** | Browse grouped settings with focused sub-tabs, including Atmosphere, Lighting and Audio, or find a setting by name/help text. | Preserves the existing settings registry and persistence; Q/E cycles sub-tabs, F opens Find, and search results edit the same settings draft. |
| **Original Doom monster preview** | The launcher shows a Baron of Hell in the selected place for original Doom and Final Doom IWADs, and an Arch-vile for Doom II. | Uses the selected IWAD's sprite and palette for the preview; this is launcher artwork selection and does not change gameplay actors. |
| **Oku large-map geometry visibility** | Conservatively skips world geometry outside the camera view on large maps. | On the 64-view Oku harness, world preparation went from 8.58 ms to 4.73 ms and generated triangles from 122,036 to 35,068 per view. Full visual parity and moving-door coverage remain open; mirrors, reflections, probes, baking, and uncertain geometry use the existing path. |
| **Moving-sector baked-light relighting** | Reduce long CPU pauses when doors and other moving sectors trigger baked-light updates. | Oku live no-monster traversal improved from 28.07 to 33.22 FPS; median frame time changed 28.147 to 26.477 ms, p99 252.692 to 70.801 ms, and max 337.400 to 77.471 ms in the same harness. Background bake time was unchanged. |
| **[Encounter Director](../docs/changes/ENCOUNTER-DIRECTOR.md)** | Independent monster randomization, hidden reinforcements, category-safe item randomization and original-population staging. | Protected progression actors, native placement checks, separate budgets, single-player eligibility and nested F4 tabs. |
| **[Exact solid-world sight acceleration](../docs/changes/SOLID-SIGHT-MESH-CACHE.md)** | Reduce repeated visibility geometry work on large monster maps while retaining destruction and activation. | Bounded, invalidated geometry cache and conservative triangle filtering; the later SOLID Performance update also reuses exact negative visibility answers. |
| **[HUD opacity](../docs/changes/HUD-BACKGROUND-OPACITY.md) & [Speedrun layout](../docs/changes/SPEEDRUN-LAYOUT.md)** | Transparent panel backgrounds, screen-edge X/Y positioning and row/column statistics. | Independent persisted opacity controls, widescreen bounds and text-preserving layout. |
| **Custom Speedrun HUD** | Choose map/run and player stats, arrange them in one row or separate left/right columns, or use only the Speedrun HUD for a cleaner screen. | Independent persistent stat toggles and column anchors; HUD-only mode suppresses standard overlays while preserving menus, automap and weapon wheel. |
| **[Selected Texture Immersion](../docs/changes/SELECTED_TEXTURE_IMMERSION_REPORT.md)** | Opt-in motion and material effects bring selected flesh, faces, gates, eye switches, blood pipes, fire walls and Doom II skies to life using original WAD artwork. | Curated patch regions, shader masks and bounded animation; no replacement textures or gameplay changes. Windows/Vulkan gallery checks passed; Metal runtime coverage remains pending. |
| **Natural critical bloodspill** | Critical monsters can produce forceful, irregular blood jets, detached droplets, wall splashes and floor pools. | Bounded spray budget and blood-color profiles; effect remains optional and is separate from the critical-hit notification. |
| **Weapon Discovery** | Optional monster-drop modes replace dropped weapons with ammo, including a scarce-ammo option. | Uses native ammo/skill limits and persists the selected drop tier without changing the save-record layout. [Test report](../docs/changes/WEAPON_DISCOVERY_TEST_REPORT.md) |
| **[Smart Persistent Lighting Cache 2.0 — M1](#smart-persistent-lighting-cache-20--m1)** | Reuse compatible static lighting on restart, save load, and map revisit. | Stage-specific keys, checksummed storage, cache-aware loading labels, and corruption recovery. |
| **[Universal Atmospheric Fog](#universal-atmospheric-fog--sprite-and-voxel-coverage)** | Sprites and voxels receive the appropriate outdoor haze at their position. | Shared world-position sector exposure with Vulkan and Metal shader variants. |
| **[Storm & Environmental Immersion 3.0](#storm--environmental-immersion-30)** | Layered lightning, crown strikes, burning wood and gusting rain. | Four storm controls in F4, a 14-tic sky-bolt envelope and bounded local lighting. |
| **[Environmental Footprints](../docs/changes/ENVIRONMENTAL-FOOTPRINTS-1.0.md)** | Optional water, blood, and mud bootprints on dry floors in the accelerated Doom renderer. | F4 > Atmosphere > Footprints. Off by default, with independent material and persistence controls. |
| **[Environmental Corpse Reactions](#environmental-corpse-reactions-10)** | Bodies and fragments react to physical contact with acid and lava. | Contact-based progress, hazardous floor blood suppression, and native resurrection support. |
| **[Incendiary Barrels](#incendiary-barrels-10)** | Optional destructible burning barrels leak oil and ignite damaging pools. | Native blast damage, staged chain reactions, and save/load support for active hazards. |
| **[Large moving-platform protection](../docs/changes/LARGE-PLATFORM-SHIELD.md)** | Keep breakable surfaces enabled while protecting large floor movers from excavation damage. | Rejects protected cuts before remeshing; small platforms and ordinary surfaces retain destruction. Manual lag confirmation remains pending in the linked report. |
| **[Monster visibility performance](../docs/changes/AMBUSH-SIGHT-F4.md)** | Toggle ambush sight reuse from F4 without changing hearing or encounter activation. | Reuses only an unchanged false sight result within one action; no cross-tic LOS cache. |
| **[Conservative sprite filtering](../docs/changes/SPRITE-FRUSTUM-FILTERING.md)** | Reduce off-camera monster rendering work when safely outside view. | Artwork and shadow bounds, with fallbacks for mirrors, wounds, voxels and uncertain poses. |
| **[Boom conveyor and switch fixes](../docs/changes/ABANDON-PLATFORM-FIX.md)** | Restore affected voodoo conveyor releases and platform switch chains. | Preserves voodoo inertia and carries actors while their footprint still touches the conveyor. |
| **[Safer WAD sight checks](../docs/changes/SF2012-SIGHT-AND-DESTRUCTION-FIX.md)** | Avoid the identified SF2012 sight crash; keep wall destruction available. | Handles missing sectors on incorrectly flagged two-sided walls; normal launcher retains solid geometry. |

**Optional population staging:** [Initial monster budgets](../docs/changes/INITIAL-MONSTER-POPULATION-BUDGET.md) add count/percentage controls under F4 → Encounter Director → ED Population. Performance mode starts the supplied 4,317-monster WAD with 500 originals when requested, accepting visible absence/pop-in; Compatibility retains eager safety. No FPS benchmark is claimed.

**Start with F4.** Human critical parts, enhanced weak points, weapon
vulnerabilities, injuries, eye injuries, bleeding, feeding, frenzy, and death-save recovery
are optional and default off. Damaging elemental burns, colored notifications and the Speedrun HUD also default off. Immersive Sky, Monster Skin Damage, Decoration Immersion and Corpse Decomposition also default Off. Ambush sight reuse, conservative sprite filtering and idle-search
reuse now default on in fresh configurations, subject to runtime guards.
Previously saved explicit preferences are respected. Enhanced invisibility also
defaults on in supported sessions; disable it for classic acquisition behavior. Sprite combat additions are restricted to
single-player sprite rendering; multiplayer, demos, and voxel targets retain
their documented exclusions. Speedrun HUD 2.0 defaults to Classic colors;
Medical Supply Recovery, Flashlight Monster Awareness and Imp Fireball Avoidance
are opt-in. Corrosive Barrels 2.0 adds subordinate visual
preferences under the existing Corrosive Barrels feature. The recent updates
focus on sprite-based rendering; no new voxel work is included. Horror and
Physical Bodies are optional; enable Ragdoll deaths separately. See the
[recommended immersion setup](#recommended-immersion-setup).

> **Current behavior:** the survival-AI update supersedes the original flat
> bleeding and amber world-impact effects. It adds progressive bleeding,
> blood-colored headshot bursts, headshot sound, and optional feeding.
> The [latest survival update](../docs/changes/SURVIVAL-ESCAPE-AND-FRENZY-RETALIATION.md)
> adds escape/search behavior, Arch-vile hunting and persistent hostile-pair
> retaliation. Earlier reports remain linked as implementation history.

### Recent gameplay, HUD, environment and AI updates

These notes describe the current source and its configuration. The validation
scope varies by feature; manual gameplay and performance measurements are not
implied by a successful build or a focused test.

#### Eye Injuries 2.0 — Visible Blindness & Recovery

Blinded Cacodemons and Pain Elementals show a darkened eyelid with localized
blood in their species' colors. Their eye glow returns as soon as they recover
sight. The effect follows the current stock frame and viewing angle and
composes with Monster Skin Damage, Wound Holes and acid contamination.

**F4 → Combat → Injuries → Visible Eye Injuries** defaults on
(`visible_eye_injuries 1`). It requires accelerated sprite rendering, Enhanced
Monster Weak Points and Eye Injuries. The renderer generates the eye variants
from the loaded WAD artwork and palette. Existing saves supply the blindness
state. [Implementation and verification](../docs/changes/EYE-INJURIES.md).

#### Speedrun HUD 2.0

- **F4 → HUD → Run stats:** Classic retains the original appearance; Colored adds
  semantic information colors; Dynamic also responds to current player state.
  A color-intensity control blends semantic colors with neutral HUD text, and
  an optional one-pixel text shadow improves readability on bright backgrounds.
- Dynamic health colors distinguish overhealth, healthy, low and critical
  states (above 100 HP, 51–100, 26–50 and 25 or less). Armor distinguishes
  green/blue armor types and no armor; ammunition warnings reflect low supply
  and the equipped weapon's consumption. Map, deaths, killstreak, damage dealt
  and damage taken use distinct semantic colors. Completed secrets/items can
  be highlighted when their map totals are nonzero.
- Optional colored blue, yellow and red key indicators support **Compact**
  (one indicator per color) and **Cards / Skulls** (all six key types).
  Existing stat visibility, Row, Column, Split Columns, placement, background
  opacity and Speedrun HUD-only behavior are retained.
- **Compatibility:** Classic is the default color mode; key indicators and
  text shadow are initially off. The change is presentation-only and does not
  modify run counters, pickup rules or the existing Modern HUD.
- **Verification:** the earlier HUD report records isolated C++17 helper and
  option-registration tests. No new FPS or GPU-memory result is claimed.

#### Medical Supply Recovery 1.0

- Optional medical pickup overflow recovery preserves unused healing when a
  Medikit (25 HP) would bring the player to the normal 100 HP cap. The original
  pickup becomes a small recovery pack using existing Stimpack artwork, with
  the exact unused capacity instead of a fixed 10 HP reward.
- **Example:** a player at 90 HP uses 10 HP from a Medikit and leaves a 15 HP
  recovery pack. A later visit at 92 HP consumes 8 HP and leaves 7 HP. The final
  visit consumes the remaining 7 HP: **10 + 8 + 7 = 25 HP**, with no new healing
  created. At full or above-normal health, the original pickup remains untouched.
- Modes: **Classic** (default), **Medikits only**, and **Medikits and
  Stimpacks**; `graphics.cfg` key: `medikit_overflow` (0/1/2). Existing
  recovery packs retain their remaining value after switching to Classic.
- The implementation uses the normal health-giving path, existing pickup appearance and
  saved per-object metadata without growing the native actor record. Recovery
  packs preserve their value across saves, avoid duplicate item-count
  credit, and leave health bonuses, Soulspheres, Megaspheres and Berserk unchanged.
  New overflow generation is available in supported single-player sessions,
  excluding multiplayer/LAN, demos and Arcade.
- **Verification:** implementation and a passing test were reported by the
  developer. Detailed save/ABI and compatibility test logs were not supplied.
  The mechanic conserves healing but may make maps easier by reducing waste.
  Modified pickup definitions that cannot be transformed safely use classic
  behavior; older executables may not understand newer recovery-pack saves.
  [Implementation notes](../docs/changes/MEDICAL-SUPPLY-RECOVERY.md).

#### Corrosive Barrels 2.0 — Shared Liquid Effects

- Acid barrel explosions now produce toxic yellow-green liquid splashes on
  exposed walls and floors. Wall splatter adheres to the existing surface and
  develops downward-running streaks; nearby exposed sprite monsters receive
  localized contamination that follows their movement and can shed droplets.
- The implementation reuses the existing blood spray trajectories,
  gravity, impact detection, wall-relative decals, procedural splatter masks,
  runoff, lighting and depth-tested rendering. Acid is a separate material and
  tint, not ordinary green Baron/Hell Knight blood. New code is limited to
  material-aware filtering, explosion notification and sprite coating where needed.
- Acid effects are independent of the Blood/Blood Spray switches. The
  F4 controls are **Acid Splatters and Wall Runoff** (`acid_splatters`) and
  **Monster Acid Contamination** (`acid_monster_coating`), enabled by default
  under the existing Corrosive Barrels master switch. They require accelerated
  rendering; monster coating also requires Acid Splatters and Wall Runoff.
  No voxel work is included.
- The new splashes and drips are cosmetic: existing acid damage, hazardous
  pools, radiation-suit protection and explosion rules remain authoritative.
  Visual drips do not create additional damaging acid pools. Temporary effect
  records have bounded lifetimes and budgets; these cosmetic records are
  not retained in saves. [Implementation notes](../docs/changes/CORROSIVE-BARRELS-SHARED-LIQUID.md).
- **Verification:** the developer reported the feature implemented. A separate
  feature-specific test result and performance capture were not supplied in
  this update. No measured CPU/GPU savings or exhaustive visual coverage is claimed.

#### Incendiary Barrels 1.0

Enable **F4 → Combat → Barrels → Incendiary Barrels** to make stock burning
barrels destructible in single-player. Hits spray oil and widen an inert spill.
A rupture uses the stock five-frame explosion, spills burning oil, and can set
off nearby barrels in later chain waves. Active oil damages players and monsters
on contact and is saved with the game. The accelerated renderer draws the oil
film, flames, sparks, and smoke. The option defaults off and can be used alongside
Corrosive Barrels. [Design](../docs/changes/INCENDIARY_BARRELS_DESIGN.md) ·
[Native and Vulkan verification](../docs/changes/INCENDIARY_BARRELS_TEST_REPORT.md)

#### Rain and blood effects

Dynamic Rain 2.0 tracks how much water reaches each exposed blood mark. Rain
gradually discolors and removes deposits. Washout persists through dry intervals,
and fully washed corpse pools stay gone. Sheltered blood continues to age
normally.

Outdoor surfaces soak and dry gradually. Small puddles ripple in the rain and
shrink as they dry. Broken window sills and ceiling cracks can keep dripping
after rain stops. Runoff can collect at the bottom of exposed steps and ledges.
These effects are cosmetic.

In **F4 → Atmosphere → Weather**, **Rain** selects **Never**, **Authored
episodes** (default), **Always**, or **Dynamic weather** on supported skies. **Rain detail** offers **Performance**, **Balanced**
(default), and **Immersive**. All three use the same washout and drying rates.
**Dynamic rain puddles**, **Water runoff**, and **Window and ceiling dripping**
can each be switched off.

[Dynamic Rain 2.0 implementation details and resource limits](../docs/changes/DYNAMIC-RAIN-2.md).

**Rain 2.2 — Natural Surface Flow & Roof Drainage** extends this foundation:

- Fine wall-aligned runoff replaces oversized camera-facing blocks. Tapered
  streams, wet trails, moving beads and smaller window/ceiling drops retain
  the pixel-art presentation.
- Selected authored sky openings and exposed roof lips provide new drainage
  sites; geometry checks reject blocked or invalid supports. Automatic discovery
  of newly destroyed roof openings is not implemented.
- Blood Hell precipitation creates slower, darker crimson runoff with an
  independent cosmetic reserve, even when normal Rain is set to Never.
  It does not create combat blood decals, damage, or water puddles. Crimson
  takes visual priority for surface streams when both precipitation modes coexist.
- Existing **Water runoff**, **Window and ceiling dripping**, **Environmental
  penetration**, **Rain detail** and **Episode atmosphere particles** controls
  govern the feature without new configuration keys.
- Nearby stair/roof source caps are 4/2, 8/4 and 16/8 for Performance,
  Balanced and Immersive, sharing respective detail budgets of 128, 256 and
  512 geometry blocks. These are resource limits, not measured performance gains.

**Verification:** focused C++17 geometry and reserve tests were reported for
the Rain 2.2 source patch. Full engine compilation, visual tuning and roof
coverage on real maps remain pending. No new gameplay effects are introduced.

#### Flashlight Monster Awareness 1.0

- Optional **Flashlight Alerts Monsters** lets an idle monster directly
  illuminated by the player's flashlight detect the player, including when
  the monster initially faces away. It plays its usual alert sound and enters
  normal pursuit; it is not forced directly into an attack animation.
- The implementation shares the existing Classic/Modern beam
  geometry, simulation-time player pose, range/cone and visibility checks.
  Solid walls and closed doors block direct illumination. Blind monsters and
  No Target retain their restrictions. Active AI, infighting, normal sight and
  sound detection continue unchanged.
- The new idle detection runs before the negative-search hibernation return
  so a stationary player can rotate the flashlight and wake an eligible
  monster. It does not require a per-frame global monster scan. Switching
  the flashlight off after detection does not cancel normal pursuit.
- Configuration: `flashlight_monster_awareness` (0/1, default 0),
  available in supported single-player accelerated gameplay. Multiplayer,
  demos, Arcade and detached camera modes are excluded. No
  new persistent actor fields, animations or shaders are required.
- **Verification:** a focused real-engine smoke test passed eight checks.
  Manual gameplay, the wider geometry matrix and performance measurements
  remain unverified. [Implementation notes](../docs/changes/FLASHLIGHT-MONSTER-AWARENESS.md).

#### Imp Fireball Avoidance 1.0

- Optional **Imp Fireball Avoidance** can prevent an ordinary Imp from wasting a
  player-directed fireball attack when another living Imp reliably obstructs
  its predicted projectile path. Obstructed Imps continue their normal chase
  behavior and become eligible to attack when the path clears.
- The main check runs after the existing ranged-attack
  eligibility decision, before the missile animation. A second check before
  projectile creation handles an obstruction appearing during the animation.
  Melee attacks, ordinary infighting and supported enhanced AI remain available.
- Reuses the engine's projectile dimensions, collision semantics and bounded
  spatial blockmap queries. Vertical separation matters; nearby Imps outside
  the collision path must not prevent firing. Uncertain or unsupported
  trajectories fall back to original behavior. The policy does not alter
  existing fireball damage, speed, collision or same-species immunity.
- Configuration: `imp_fireball_avoidance` (0/1, default 0) under
  **F4 → Monsters → AI**. The policy is renderer-independent and
  restricted to supported single-player sessions. No additional actor save
  fields, new assets or new shaders are required.
- **Optimization intent:** fewer wasted fireballs may reduce projectile
  allocations, thinker and collision work, dynamic lighting and impact FX.
  Bounded queries run only for attack candidates, not every monster every
  frame. Net performance depends on query cost and actual encounter density.
- **Verification and limitations:** the Release game and focused smoke test
  built, and eight focused engine checks passed. The query does not establish
  whether world geometry stops the projectile before the predicted Imp
  collision; complex geometry, solid maps and the wider enhanced-AI matrix
  remain unverified. Manual gameplay and CPU/GPU benchmarks have not been
  performed, and no performance improvement is claimed. Searches are limited
  to 96 blockmap cells and 256 actors; incomplete queries allow the attack.
  [Implementation notes](../docs/changes/IMP-FIREBALL-AVOIDANCE.md).

### Latest survival and encounter updates

- **Monster Feeding** remains optional and default off under F4 → Combat.
  Cacodemons and Pinkies at **30% health or less** search/approach food with a
  nominal **20% walking boost**, avoid nearby visible danger and recover through
  actual meals, up to **60% health**. Ten seconds without a successful meal
  returns them to combat with a ten-second failed-search cooldown.
- **Arch-vile survival:** at **50% health or less**, the same feeding option
  enables hunting eligible living biological monsters. A close siphon removes
  **24 HP**; healing is capped by actual damage and the recovery ceiling.
  Players and protected prey are excluded; normal resurrection retains priority.
- **Frenzy retaliation fix:** a Mancubus and its confirmed same-species hostile
  opponent can damage each other after frenzy expires. The Knight/Baron family
  is covered too. This preserves shooter and unrelated same-species immunity.
- **Encounter Director** has one F4 category with **ED Monsters**, **ED
  Reinforcements**, **ED Items**, **ED Population** and **ED Advanced** tabs,
  avoiding the earlier overlapping controls. All four modules default off;
  initial randomization preserves population, reinforcements add bounded actors,
  and population staging controls deferred originals separately.

[Survival behavior, tuning and focused checks](../docs/changes/SURVIVAL-ESCAPE-AND-FRENZY-RETALIATION.md)
· [Director controls and progression guards](../docs/changes/ENCOUNTER-DIRECTOR.md)

### Recent atmospheric rendering and cosmetic FX updates

The following incremental changes target the **2026.11.15.6 source baseline**.
They do not introduce new gameplay damage or modify classic WAD content.
Corpse Decomposition Milestones 1–2 have since received user-reported Windows
build and gameplay acceptance after their visual-activation and linker repairs.
The relevant user-run verification is distinguished below from source-only tests.

#### Universal Atmospheric Fog — Sprite and Voxel Coverage

Burning City, Blood Hell, Starport, Inferno, and Deimos now apply their outdoor
haze to monsters, decorations, pickups, and other world sprites using the same
position and sector rules as nearby geometry. Deimos keeps its whiteout look.
Vulkan comparisons confirmed the indoor and outdoor separation at a doorway
and checked a Blood Hell voxel. The held weapon and HUD matched the baseline.
The Metal shaders were regenerated. Metal runtime remains unverified, and
separate bloom and flat debris passes have their own fog coverage.
[Verification and remaining coverage](../Log-Status.md#universal-atmospheric-fog--sprite-coverage-fix)

#### Storm & Environmental Immersion 3.0

Visible sky lightning follows a fixed world direction and fades across 14 tics.
Supported mountain skies place bolts at three depths. Flashes light exposed
surfaces and can briefly reach indoors through windows and open entrances.
Inferno and Blood Hell strikes meet the crown of original TRE1 and TRE2
sprites, then discharge down the trunk. Ignited trees develop glowing wood,
flames and smoke before turning to charcoal.

In **F4 → Atmosphere**, thunderstorms still default to **Off**. The new
controls are **Layered mountain lightning**, **Environmental lightning
illumination**, **Enhanced burning wood**, and **Storm wind** with Classic,
Dynamic (default), and Aggressive modes. Wind gusts affect rain and airborne
effects while wetness uses the stable map heading.

[Implementation and verification](../docs/changes/Storm-Environmental-Immersion-3.0.md)

#### Immersive Sky Environment (Milestones A–C)

- **Milestone A:** introduced moving procedural cloud layers over the original WAD
  sky, using the existing sky pipeline and cloud texture.
- **Milestone B:** corrected wind motion that appeared to reverse direction and
  added distinct rocky, icy, industrial-city and infernal horizon treatments.
  The user reported the Milestone B test passed.
- **Milestone C:** added three apparent-depth/parallax skyline layers, sparse
  softly shaded cloud puffs, and episode/map-range automatic presets. Classic
  sky pixels remain the underlying artwork; cloud colors follow the loaded sky.
  This is a *pseudo-volumetric* effect, not raymarched volumetric clouds.
- **F4 → Atmosphere → Day & night / sky → Immersive sky environment:** Off (default), Auto,
  Rocky mountains, Ice mountains, Inferno or Burning city. The F4 selector
  requires `Settings::immersiveSky`; a separate header repair was supplied for
  older headers missing this field. F4 choices use the normal `graphics.cfg`
  apply/persist mechanism.
- **Compatibility:** Auto assigns **DOOM E1 rocky / E2 icy / E3+ infernal**
  scenes and **DOOM II MAP01–11 rocky / MAP12–20 industrial city /
  MAP21–32 infernal** scenes. These are map-range conventions, **not** a
  fingerprint of replacement sky art. Custom WADs can select a
  manual profile or Off. These effects do not alter level geometry, actor
  collision or baked lighting; glass reflection probes now refresh on optical-epoch changes and are
  scheduled on demand by the later performance update.

#### Soft Sun Shafts 2.0 and emissive HUD fix

- **Soft Sun Shafts 2.0:** updated `platform/shaders/mist.frag` to remove Bayer
  dithering and 32-step shaft-opacity quantization, smooth beam edges/endpoints,
  soften intersections against scene depth, and animate low-frequency density
  continuously. Existing mist, sun direction, sun bake and shaft mesh remain.
  **User runtime test: passed and approved.**
- **HUD bloom ghosting:** bright emissive surfaces could display dark, displaced
  copies of HUD text and graphics. The bloom suppression mask in
  `platform/shaders/present.frag` sampled the 320×600 HUD atlas as **two**
  vertical bands even though it contains **three**. Correcting the main and
  widescreen HUD coordinates removed the observed artifact while keeping
  emissive textures enabled. **User runtime test: bug solved.**
  The separate third Speedrun HUD atlas layer was not given a new bloom mask
  by this narrowly scoped repair.
- Both fixes change **shader source**: run `Recompile-Shaders.bat` before
  `Build-Hellforge.bat` so updated shader binaries are embedded in the engine.

#### Demons Immersion 1.0

Enable **F4 → Monsters → Demons Immersion** in the accelerated renderer. The
master switch defaults to off. Each of the three cosmetic effects has its own
switch, enabled by default.

- **Cacodemon saliva.** An idle or chasing Cacodemon releases up to three blue
  drips that slide down its mouth and leave skin streaks. Drops that land on
  supported floors form small pools that fade out in the last four seconds
  of their 16-second lifetime.
- **Cacodemon attack vapor.** Small translucent blue puffs escape the mouth
  during the attack charge.
- **Pain Elemental mouth embers.** Orange sparks and brief flames escape
  between the teeth while the monster idles or chases.

The effects use verified front-facing stock sprites and preserve gameplay.
Saliva and embers fade with player distance from 192 to 256 map units. The
feature runs only below the engine's 400-monster count and caps each scene
build at 24 demons and 512 additional pixel blocks.

#### Progressive Monster Skin Damage

- **F4 → Combat → Combat → Monster skin damage:** independent On/Off setting,
  **Off by default**. Supported living monsters accumulate body-only scratches,
  cuts and blood as their *current health* decreases; this has no gameplay,
  damage-over-time or AI effect.
- Health bands: **76–100%** original sprite, **51–75%** light scratches,
  **26–50%** moderate injuries, **1–25%** severe injuries.
- **Supported monsters (10):** Imp, Baron of Hell, Pinky, Spectre, Mancubus,
  Arch-vile, Cyberdemon, Cacodemon, Hell Knight and Zombieman.
  Anatomy-aware masks protect heads and important non-skin areas such as
  Cyberdemon machinery, Mancubus cannons and the Cacodemon eye and mouth.
- Uses cached, shared damaged **sprite-frame variants** rather than tracking
  individual hit positions or allocating unique textures per monster. Wound
  Holes continue to attach to the *original* artwork. Sprite replacements
  lacking recognized stock fingerprints, voxel rendering, charred variants
  and death artwork are not given these cosmetic injury textures.
- The six-monster expansion raised the **estimated combined CPU/GPU variant
  payload budget from 16 MiB to 32 MiB**. At its limit the renderer falls back
  to unmodified artwork. This is a cache policy, **not a benchmark**.
- Barons and Hell Knights use the existing green-blood treatment. Exact
  Zombieman stock-frame recognition can be generated from a user-owned DOOM
  IWAD; if no verified fingerprints are available, its replacement artwork
  is intentionally not modified.
- **User runtime tests:** the original Imp/Baron/Pinky/Spectre prototype and
  subsequent six-monster expansion were reported as passed and approved.
  These cosmetic health-stage variants do **not** persist onto death sprites.

#### Corpse & Decoration Immersion

- **F4 → Atmosphere → Decorations → Decoration Immersion:** independent On/Off switch
  (**Off by default**), **Corpse insects** (Off / Flies / Flies and worms), and
  **Decay delay** (Short / Normal / Long). The more unusual ground creatures
  require **Flies and worms** mode.
- The reusable **Decoration Ambience Manager** supports ordinary monster
  corpses, crushed/gibbed or pre-placed remains, impaled bodies and hanging
  biological decorations. Delayed flies can surround suitable bodies;
  crawling worms are restricted to eligible ground-level remains.
- **Ordinary worms:** 1–3 per selected corpse, with a black head, flesh/pink-beige
  segmented body and slow wriggle. A visibility repair increased their chance
  and rendered size; the later visual pass uses tapered, overlapping particle
  blocks for a rounder-looking outline (not curved 3D mesh geometry).
- **Mancubus and Baron:** specialized **dark maroon-red earthworms**, 1–3 per
  selected corpse, with six segments and approximately **1.6–1.7×** the normal
  worm footprint after the latest refinement. Flies remain possible.
- **Revenant:** small bone-colored spiders with eight dark legs; **no flies**.
- **Arch-vile:** crawling fiery red/orange/yellow sea-slug-like scavengers with
  animated frills; **no flies**.
- **Cacodemon:** blue jelly-like scavengers with animated tassels and subtle
  pulsing; the newest palette is darker blue. **No flies.** Their glow is a
  color effect, **not** an added emissive light, bloom pass or shader.
- Other corpses retain ordinary fly/worm behavior; hanging and impaled bodies
  retain their general fly behavior. Special species are selected from known
  monster types; custom sprites using those existing types are **not**
  independently fingerprint-validated by the ambience system.
- Selection is deterministic and does not consume gameplay RNG. Generic flies
  have a **40%** selection chance; the worm visibility fix raised the ordinary
  worm chance to **45%**; special-species ground creatures have a **65%**
  selection chance. Appearance is intentionally not guaranteed per body.
  On Normal delay, flies start after roughly **15–30 seconds** and ground
  creatures after roughly **30–60 seconds**. Short/Long adjust the delays.
- **Performance gate:** automatically disabled when Doom's spawned
  kill-count monster population (`totalkills`) reaches **200 or more**.
  The manager caps tracking at **256 nearby bodies**, **12 active emitters**,
  **48 flies**, **24 ground creatures**, **192 ground-creature render blocks**,
  and **512 DOOM units** for rendering, with nearby scans about once per second.
  There are no new gameplay actors, shaders or save-format changes.
- Revived or removed corpses stop displaying scavengers. The delay begins
  when the corpse is first detected near the player. Ragdolls become eligible
  after they settle. Flies and ground scavengers use the final body position
  and the supporting sector's floor height and lighting.
- **User runtime tests:** corpse flies passed, the initial invisible-worm
  issue was corrected, and the black-headed worm visual update passed.
  Source-level mock tests cover the species-specific creatures. The later M2
  runtime pass also covers Stage 2 scavenger suppression; a separate exhaustive
  visual acceptance report for every individual creature variant is not recorded.

#### Environmental Corpse Reactions 1.0

In accelerated single-player, the death presentation settings let acid and
lava consume corpses, supported ragdolls, and physical gore fragments on contact.
Lava chars and collapses bodies, and acid dissolution uses the existing
**Acid Corpse Dissolution** option, which defaults off. Lava combustion,
hazardous floor blood suppression, and fragment reactions default on. Reaction
speed is configurable. The corpse remains available to native gameplay,
including Arch-vile resurrection, and cosmetic reaction progress is rebuilt
from current contact on save reload.

Native tests covered body and fragment contact, wall versus floor blood,
resurrection, and save/load. In-game particle appearance and large-map
performance remain unverified. [Settings, behavior, and verification](../docs/changes/ENVIRONMENTAL-CORPSE-REACTIONS.md)

#### Corpse Decomposition & Organic Decay (Milestones 1–2)

- **F4 → Atmosphere → Decoration Immersion → Corpse decomposition:** an independent
  **Off/On** switch (**Off by default**), with **Decomposition begins after**
  **2, 5 (default), 8 or 10 gameplay minutes**. It works even when flies and
  worms are disabled. Selection is deterministic: normally about **40% of
  eligible corpses**, not necessarily every body on a small test map.
- **Eight supported stock monster types:** Zombieman, Shotgun Guy, Imp, Pinky,
  Mancubus, Cacodemon, Hell Knight and Baron of Hell. **Spectre and Heavy Weapon
  Dude/Chaingunner are intentionally excluded**. Normal terminal corpse states
  qualify, including supported ragdolls after they settle. Gibbed, acid and
  charred corpses retain their own presentation.
- **Map-wide aging:** the age tracker scans about once per second regardless of
  camera distance. With the **2-minute** delay, **Stage 1** starts at **2:00**
  (initial drying), **Stage 2** at **2:45** (partial decomposition), and
  **Stage 3** at **4:00** (final dry appearance). The other delay presets use
  the same **+45-second / +120-second** stage offsets. Pausing does not advance
  the gameplay-time clock. Corpse age is reconstructed after loading a save;
  exact pre-save decomposition progress is not persisted.
- **Palette-aware visual decay:** the renderer derives desaturated, mottled,
  dry-looking variants from the **loaded WAD sprite artwork and PLAYPAL**, with
  stronger visual contrast after the M1 visual-activation repair. Cacodemons
  use a blue-grey drying treatment; Mancubus, Baron and Hell Knight use muted
  warm dried-flesh colors. The original sprite dimensions and transparency are
  preserved; unsupported/replacement artwork and voxel presentations can fall
  back to unchanged visuals.
- **Shared decay budget:** conventional sprite variants and immutable copies of
  fresh ragdoll artwork share an **estimated 8 MiB budget**. The renderer recolors
  the existing ragdoll card in place, preserving its resting pose and silhouette.
  Turning decomposition off restores the original colors. Unsupported artwork
  or exhausted budget can leave a corpse visually unchanged.
- **Permanent ragdoll blood pools:** the pool starts growing once the ragdoll
  has finished moving. It uses the final torso position and its supporting
  floor, including when the body falls onto a different sector.
- **M2 — Stage 2 cleanup:** after a **selected decomposing corpse** enters
  Stage 2, **flies, normal and large red worms, and all special scavengers**
  cease rendering around it. Its **owned blood-pool record is removed** from
  the active list. A marker for that death prevents the pool from reappearing.
  Other bodies' pools, impact splats, wall blood and hanging
  decorations are unaffected. Shared blood textures remain cached, so this
  reduces active decals/particles rather than guaranteeing large GPU-memory
  savings. Corpses not selected for decomposition retain normal ambience.
- **Performance and lifecycle:** decomposition and its cleanup are disabled on
  maps with **200 or more spawned kill-count monsters**. Cosmetic state is
  cleaned up on resurrection, corpse removal and level transitions. No new
  gameplay actors, damage logic, save-format changes or shaders are introduced.
  Existing Monster Skin Damage and Wound Holes retain their own rendering paths.
- **M1 visual-activation fix:** relaxed an overly strict death-presenter gate
  for settled terminal corpses, increased visible drying contrast, and added
  optional **`-decaytest`** (select every eligible corpse) and **`-decaydebug`**
  diagnostic flags. Test flags are **not** normal gameplay settings and must
  reach the engine process to take effect.
- **M2 linker fix:** restored the missing `doom3d::monsterSkinBloodIndex`
  definition in `platform/scene3d/blood.cpp`, resolving reported
  `LNK2019` errors in the engine and smoke-test executables while retaining
  ordinary, Cacodemon-blue and Baron/Hell-Knight-green blood tinting.
- **Verification:** the first three-minute gameplay test exposed an absence
  of visible decomposition; the M1 activation repair was then **reported
  passed in-game**. The M2 expansion initially hit a linker error; after the
  targeted repair, the user reported **all Windows build and game tests passed**.
  Isolated GCC/Clang rule and rendering-path tests also passed. These results
  are not a benchmark or exhaustive certification of all replacement WADs.

### Engineering and verification

The linked feature reports document native gameplay tests, collision and
wound regressions, isolated settings profiles, and save/load checks. Examples include
**571 combat/rule/save checks and a focused real-core survival fixture** for
the latest survival update, **121 detectable human head views with seven safe fallbacks**, **23 large-WAD
maps passing historical loading checks**, and **three live death/Use cycles
restoring saved player state**. These results belong to the builds and test
conditions recorded in their linked reports; loading coverage does not imply
full campaign or performance certification.

The 2 December lighting, atmosphere, stealth and SOLID performance updates have
their own validation scopes in the sections above. The latest consolidated
performance patch has focused fixture coverage, not full local engine acceptance.

The 1 December weapon, settings and rain updates retain their individual
verification scopes above. The developer reported passing tests and a commit
through Fluid Plasma 1.3.1; later patches have focused harness checks, not
confirmed full local runtime acceptance. The 26 November feature batch retains
the individual verification notes above.
For 27 November, Kinetic Horror and Physical Bodies M1/M2 have developer-reported
runtime acceptance; the latest Deep Wounds / giblet batch has developer-reported
passing tests. These newer results are not independently reproduced here, and no
aggregate test count, frame-rate improvement or new packaged build is inferred.

**Explore:** [Combat matrix](../docs/changes/ENHANCED-MONSTER-COMBAT.md#implemented-matrix)
· [Survival AI](../docs/changes/MONSTER-SURVIVAL-AI.md)
· [Build and test instructions](../BUILDING.md)
· [Documentation index](../docs/README.md)
· [Bug and debugging log](../Log-Status.md)

## Renderer, bundled content, and additional features

HELLFORGE builds on the DERP renderer and the Tuin-Doom-Enhanced fork. This
broader feature set includes inherited systems and integrations as well as
the extensions highlighted above.

### Renderer, lighting, and world presentation

- Global Sun 3.3 celestial and diffuse illumination, dynamic sky access,
  weather-responsive glass and indirect light, and 128 MiB lighting-cache entries.
- Smooth exposure, selective bloom, optional clock-controlled skies, changing
  weather, Mars, lunar light and procedural night stars.
- Demand-driven glass probes and deterministic baked-light group identities.
- Optional three-layer Immersive Sky Environment with sky-tinted cloud motion,
  episode/map-based automatic presets and manual F4 scene profiles.
- Soft Sun Shafts 2.0 (continuous alpha and density transitions) and the
  emissive HUD bloom-mask fix for dark duplicated HUD silhouettes.
- Native SDL3 accelerated 3D renderer with dynamic lights, colored materials,
  reflections, liquid surfaces, sky lighting, shadows, AO, caustics, and
  destruction geometry.
- Multithreaded lighting bake, spatial ray traversal, selective relighting,
  reusable geometry, and bounded light/shadow caches.
- Persistent map-lighting cache keyed per stage by resolved map, material and
  lighting inputs, plus the bake algorithm and output layout. F4 controls caching; the launcher
  can clear it. GPU handles, pointers, actors, blood, particles, and live
  effects are never serialized.
- Safe level-transition teardown, worker barriers, first-frame diagnostics,
  crash logs, retained PDB symbols, and Windows minidumps.
- Large-texture and large-WAD compatibility improvements, including expanded
  texture column offsets and configurable native zone memory.
- Procedural acid and lava bubbles under Living Surfaces; see
  [living liquid surfaces](#living-liquid-surfaces--acid-and-lava-bubbles).
- Shared acid liquid effects for corrosive barrel explosions, with wall
  adhesion, runoff and cosmetic sprite contamination.
- Dynamic rain accumulates blood washout and surface moisture on game tics.
  Puddles, drips, and runoff reuse the existing wear records and particle batch.

### Weapons and bundled content

- Native Fluid Weapons presentation for fists, pistol, shotgun, super shotgun,
  chaingun, rocket launcher, plasma rifle, BFG, and chainsaw.
- Recoil, reload and support hands, shell/bullet catches, muzzle flashes,
  plasma/BFG effects, weapon fidgets, smooth display interpolation, widescreen
  framing, fist alternation, weapon wheel, and optional fast-pistol behavior.
- Bundled Fluid Weapons, Fluid Weapons SFX, and FluidMonsters packages can be
  enabled independently through F4. Their original notices and credits remain.

### Monsters and combat

- **Enhanced stealth and species effects**: new idle invisibility protection,
  witnessed weapon attacks and species-aware biological effect exclusion.
- **Kinetic Horror**: stronger cosmetic impact reactions, textured physical
  giblets, wall adhesion, soft deformation, wet deposits and impact sounds.
- **Physical Bodies**: opt-in sprite ragdolls, environmental contact assistance,
  stable generated sprites and bounded reconstruction scheduling.
- **Deep Wounds & Visceral Giblets**: latest developer-tested visual update;
  see [development status](#deep-wounds-and-visceral-giblets) for verification limits.
- Optional health-driven **Monster Skin Damage**, using shared cached sprite
  variants for ten stock monster types and independent of gameplay bleeding.
- Optional **Corpse & Decoration Immersion**: delayed flies, pale worms,
  large dark-red worms, Revenant bone spiders, Arch-vile fire slugs and
  Cacodemon blue jelly creatures, bounded by a small-map performance gate.
- Optional **Corpse Decomposition**: age-driven dried sprite variants for eight
  monster types, with Stage 2 scavenger and owned blood-pool cleanup.
- Optional sprite-pixel critical parts with transparent-pixel misses and
  human headshots.
- Extended monster weak points and weapon vulnerabilities for humanoids,
  floating monsters, Lost Souls, Pinky/Spectre faces, and mechanical brain/leg
  regions, with explicit single-player sprite-only exclusions.
- Headshot impact feedback, metal-leg sparks, progressive bleeding, temporary
  injuries, localized effects, and optional monster frenzy/infighting rules.
- Native FluidMonsters movement for supported ground monsters, overlap recovery,
  door/corner chase fixes, floor/ceiling fitting, and typed notarget controls.
- Optional Flashlight Monster Awareness adds direct illumination to idle
  detection while preserving normal alert and chase behavior.
- Optional Imp Fireball Avoidance reduces wasted same-species-obstructed
  projectile attempts while retaining melee and infighting.

### HUD, input, and game flow

- Classic, compact modern, and tactical HUD layouts with scale and placement
  controls, widescreen anchoring, kills/secrets/items counters, notices, Toasty
  presentation, photo mode, camera director, arcade scoring, and LAN/co-op.
- Independent HUD/Speedrun background opacity down to **0%**, plus Speedrun
  **Column**, **Row**, or **Split Columns** layout and **X/Y offsets** that
  reach the widescreen edges. Split Columns place map/run information on the
  left and player information on the right, with independent player-column
  positioning.
- F4 → HUD → Speedrun and Run stats let players independently show the map name, secrets, items,
  health, armor, ammo, attempts, deaths, killstreak, time and damage metrics.
  **Speedrun HUD only** hides the standard HUD, crosshair and gameplay notices;
  menus, automap and weapon wheel remain usable. Disabled widgets skip their
  formatting and drawing work. This reuses the existing HUD atlas and does not
  remove its GPU allocation, so it is a clean-screen option rather than a
  claimed memory-saving mode.
- Speedrun HUD 2.0 adds Classic/Colored/Dynamic information colors, adjustable
  intensity, optional text shadow, and Compact or Cards / Skulls key indicators.
- Optional Medical Supply Recovery conserves unused Medikit/Stimpack healing
  through variable-value recovery packs left on the ground for later use.
- Local single-player movement options including autorun, jumping, mouse look,
  and limited air steering. Demo, multiplayer, voxel, and unsupported scripted
  content retain their documented restrictions.
- F4 settings persist only when applied through the normal close/apply flow;
  F10 discards unapplied drafts. Settings export/import creates recovery backups.

## Compatibility and limitations

The supported map target is classic DOOM/Boom-style WAD content. This fork does
not implement a general GZDoom ZScript/DECORATE/UDMF runtime, arbitrary custom
shaders, or full voxel-mod scripting. Native voxel rendering does not provide
sprite-specific anatomy or deformation. Multiplayer, demos, and several
renderer-only features intentionally bypass single-player sprite combat rules.

Performance depends on map complexity, hardware, resolution, lighting settings,
and accumulated destruction. The lighting cache skips compatible static bake
work. Level reconstruction, geometry preparation, GPU uploads, and oversized
stages still run where needed.
Decoration ambience and corpse decomposition are automatically disabled at
200 or more spawned kill-count monsters, but this is not a measured FPS
or memory-saving guarantee. Sprite skin injuries are deliberately limited to
recognized stock artwork; unusual PWAD replacements and non-sprite presentations
may remain visually unmodified. Decomposition's cosmetic corpse age is not
preserved across saved-game reloads.

The recent feature work is sprite-focused and does not require voxel models.
Existing upstream renderer capabilities and historical compatibility notes are
retained. The new medical, flashlight and Imp AI options can change gameplay
balance and timing when enabled; these settings default to classic/off
behavior and restrict gameplay-changing features in unsupported sessions.
Shared acid, rain and living-liquid effects are cosmetic. Kinetic Horror and
Physical Bodies are also presentation systems; they do not replace gameplay damage
or actor movement. Advanced Gore uses its existing below-200-monster gate. Sprite
profiles and ragdoll artwork may fall back on unsupported frames or voxel models.
Permanent pools and scavengers follow the resting visual ragdoll. Supported
terminal ragdoll corpses can decompose while retaining their original pose.
The DiE.wad measurements in [SOLID Performance](#solid-performance-10--large-map-frame-stability)
characterize the pre-patch bottleneck; no post-patch FPS uplift or full cross-WAD
certification is asserted.

See the [large-WAD compatibility report](../docs/changes/BIG-WAD-COMPATIBILITY.md)
and [reload/cache report](../docs/changes/RELOAD-LIGHTING-CACHE.md) for measured
limits and verification evidence.

## Building

Install Visual Studio 2022 C++ Build Tools, CMake, and the Windows SDK, then
double-click **Build-Hellforge.bat** in the repository root. Corpse Decomposition
M1/M2 and its blood-linker repair require a native rebuild **but no shader
recompilation**. For shader changes (including Immersive Sky, sun shafts and
HUD bloom masking), run
**Recompile-Shaders.bat** first; required tools are listed in
[BUILDING.md](../BUILDING.md). Command-line builds also work:

```powershell
powershell -ExecutionPolicy Bypass -File launcher/build.ps1
```

Fluid Plasma 1.2 introduces build-time generation of embedded WAV resources.
Reconfigure CMake when first applying that change; the source WAVs live in
`duct-tape-doom-main/assets/hellforgesounds/plasma/`. Later WAV edits should
trigger regeneration through the build dependencies. The HUD, Thermal pixel fire
and Rain 2.2 patches do not require new shader compilation.

The default output is `dist/DOOM-Hellforge.exe`. Native tests and optional GPU
checks are documented in [BUILDING.md](../BUILDING.md). No commercial IWAD is
bundled with the source or launcher.

**Forced rebuild:** double-click [Build-Hellforge-V2.bat](../Build-Hellforge-V2.bat)
to clean/rebuild native code and dependencies, then package the launcher, even
when edited/copied source files have older timestamps than existing binaries.
Use `Build-Hellforge-V2.bat -RecompileShaders` to regenerate shaders too.
Source, settings and the CMake cache are preserved; this takes longer than the
normal incremental build and does not run game tests.

**Stale-binary troubleshooting:** Some engine files were updated without a
correspondingly newer executable being launched. After applying a source patch,
ensure the changed files are rebuilt, embedded shaders are regenerated when
needed, and the launcher runs the newly built executable. A newer source
file alone does not prove its changes are present in a running binary.

## Developer resources

### Solid-world performance defaults

SOLID mode enables exact negative sight-result caching, spatial support rejection,
indexed cut reconstruction, reconstruction reuse, fast partitioning, per-tile
vertex reuse, parallel tile processing and indexed volume eviction by default.
The default result capacity is 65,536 entries and ray-mesh budget 256 MiB. The
existing 16,384-tile maximum and allocation fallbacks remain. Replay-shape reuse
requires indexed cut reconstruction; parallel work retains the existing minimum
of four dirty tiles and 4,096 triangles. Smart Visibility hierarchy, regional
visibility, actor preparation and conservative sprite filtering are default-on
requests in new configurations. Existing saved settings and eligibility guards
remain authoritative. See [SOLID Performance 1.0](#solid-performance-10--large-map-frame-stability).

No optimization-enable flags are required for ordinary launches. The following
are developer controls only:

| Purpose | Arguments |
| :--- | :--- |
| Compare active result capacity | `-solidsightresults16k`, `-solidsightresults32k` (default 64k; fixed maximum table remains allocated). |
| Compare ray-cache budget | `-solidraycache64`, `-solidraycache128`, `-solidraycache256` (smallest explicit budget wins). |
| Attribute ray work | `-profilesolidraywork -profilesolidsightresults -profilesolidraycache` |
| Verify exact negative reuse | `-verifysolidsightresultcache` (separate correctness run; repeats cached queries and disables SOLID idle reuse). |
| Roll back sight paths | `-nosolidsightresultcache`, `-nosolidsightfov` |
| Global rollback | `-nosmartoptimizations` (existing master policy, 64 MiB ray budget; master rollback takes precedence). |

Individual rollback switches remain: `-nosolidsupportspatial`,
`-nosolidcutreconstruction`, `-nosolidpartitionfast`, `-nosolidvertexreuse`,
`-nosolidreplayxy`, `-nosolidslicereuse`, `-nosolidcellmask`,
`-nosolidtilethreads`, and `-nosolidreplayshape`. Existing positive flags remain
accepted for compatibility. `-profilesolidreconstruction`, `-profilesoliddraw`,
`-profileskins`, `-profilemonsters`, and `-verifysolidreplayshape` remain optional
where supported by the diagnostic build.

For standalone source regression checks, use `python tests/performance_defaults.py`
and `python tests/solid_performance.py` from the engine source root with compatible
C/C++ compilers (CC/CXX overrides). These are fixture tests, not complete CTest or
GPU integration tests. Earlier [solid-world optimization defaults](../docs/changes/SOLID-WORLD-DEFAULTS.md)
report remains historical; the current defaults above supersede its opt-in policy.

| Area | Entry point |
| :--- | :--- |
| Native engine / renderer | [`duct-tape-doom-main/`](../duct-tape-doom-main) |
| F4 settings and feature gates | [`settings_panel.cpp`](../duct-tape-doom-main/platform/settings_panel.cpp) |
| Sprite wounds and cosmetic event resolution | [`wounds.cpp`](../duct-tape-doom-main/platform/scene3d/wounds.cpp) |
| Physical fragments and rendering | [`gore_giblets.h`](../duct-tape-doom-main/platform/gore_giblets.h) · [`giblet_scene.cpp`](../duct-tape-doom-main/platform/scene3d/giblet_scene.cpp) |
| Ragdoll simulation and sprite reconstruction | [`ragdoll.cpp`](../duct-tape-doom-main/platform/scene3d/ragdoll.cpp) · [`ragdoll_body.cpp`](../duct-tape-doom-main/platform/scene3d/ragdoll_body.cpp) |
| Original giblet assets and packer | [`assets/gibs/`](../duct-tape-doom-main/assets/gibs) · [`pack_giblets.py`](../tools/pack_giblets.py) |
| Fluid Plasma rules and status | [`p_fluid_plasma.cpp`](../duct-tape-doom-main/linuxdoom-1.10/p_fluid_plasma.cpp) · [`p_elemental.inc`](../duct-tape-doom-main/linuxdoom-1.10/p_elemental.inc) |
| Native plasma audio | [`native_sounds.cpp`](../duct-tape-doom-main/platform/native_sounds.cpp) · [`i_sdl_sound.c`](../duct-tape-doom-main/platform/i_sdl_sound.c) · [`resample.c`](../duct-tape-doom-main/platform/audio/resample.c) |
| Weapon and HUD presentation | [`weapon.cpp`](../duct-tape-doom-main/platform/scene3d/weapon.cpp) · [`modern_hud.h`](../duct-tape-doom-main/platform/scene3d/modern_hud.h) |
| Rain and runoff | [`weather.cpp`](../duct-tape-doom-main/platform/scene3d/weather.cpp) · [`wear.cpp`](../duct-tape-doom-main/platform/scene3d/wear.cpp) · [`rain_rules.h`](../duct-tape-doom-main/platform/scene3d/rain_rules.h) |
| Celestial lighting | [`bake_sun.cpp`](../duct-tape-doom-main/platform/scene3d/bake_sun.cpp) · [`bake_cache.cpp`](../duct-tape-doom-main/platform/scene3d/bake_cache.cpp) · [`relight.cpp`](../duct-tape-doom-main/platform/scene3d/relight.cpp) |
| Dynamic skies and exposure | [`atmospheric_cycle.h`](../duct-tape-doom-main/platform/atmospheric_cycle.h) · [`optical_exposure.h`](../duct-tape-doom-main/platform/optical_exposure.h) · [`sky.frag`](../duct-tape-doom-main/platform/shaders/sky.frag) |
| Wind ambience | [`ambience.c`](../duct-tape-doom-main/platform/audio/ambience.c) |
| SOLID visibility and caching | [`solid_runtime.cpp`](../duct-tape-doom-main/platform/solid_runtime.cpp) · [`solid_sight_result_cache.h`](../duct-tape-doom-main/platform/solid_sight_result_cache.h) · [`p_swarm.c`](../duct-tape-doom-main/linuxdoom-1.10/p_swarm.c) |
| Window reflection scheduling | [`windows.cpp`](../duct-tape-doom-main/platform/scene3d/windows.cpp) |
| Stealth and species policy | [`p_enemy.c`](../duct-tape-doom-main/linuxdoom-1.10/p_enemy.c) · [`p_gameplay_effects.h`](../duct-tape-doom-main/linuxdoom-1.10/p_gameplay_effects.h) |
| Settings layout | [`settings_layout.h`](../duct-tape-doom-main/platform/settings_layout.h) |
| Launcher | [`launcher/`](../launcher) |
| Tests and technical reports | [Build and tests](../BUILDING.md) · [Physical Bodies validation](../docs/physical-bodies-validation.md) · [Documentation](../docs/README.md) · [Change reports](../docs/changes) |

The Physical Bodies validation guide includes the native F4 and wound test targets,
seven-map arena generation and a manual validation matrix covering wall contacts,
mirroring, cached cards, lighting, moving supports and lifecycle behavior. Keep
Legacy/Enhanced comparisons as regression baselines when changing the cosmetic
pipeline. If embedded giblet artwork is changed, regenerate it with the existing
`python tools/pack_giblets.py` workflow and validate with `--check`; do not edit
the generated atlas by hand. Shader-source changes require shader regeneration
before packaging. See [Building](#building) for the supported Windows workflow.

Historical reports: [DOOM2 startup crash fix](../docs/changes/DOOM2-STARTUP-LIGHT-CACHE-CRASH.md) · [Large platform protection](../docs/changes/LARGE-PLATFORM-SHIELD.md) · [E1M8 exit and screen-edge fixes](../docs/changes/E1M8-AND-SPEEDRUN-FIXES.md) · [Speedrun position and layout](../docs/changes/SPEEDRUN-LAYOUT.md) · [HUD background opacity](../docs/changes/HUD-BACKGROUND-OPACITY.md) · [Elemental Damage 2.0 and Speedrun HUD](../docs/changes/ELEMENTAL-DAMAGE-2.md) · [Integration notes](../docs/changes/MAIN-INTEGRATION-2026-11-14.md)

## Source and credits

HELLFORGE is based on Tuin-Doom-Enhanced, which incorporates Duct-Tape DOOM /
DERP engine and renderer contributions. Attribution for those contributions:

- DERP, the DOOM Engine Remaster Project — https://github.com/robongrui/derp
- Duct-Tape DOOM — https://github.com/robongrui/duct-tape-doom

- [Tuin-Doom-Enhanced source fork](https://github.com/tuin-boop/Tuin-Doom-Enhanced)
- DOOM source by id Software; original notices are retained.
- MR's Fluid Weapons, Fluid Weapons SFX, FluidMonsters, SDL3, Nuked OPL3,
  TinySoundFont, Toasty media, and other dependencies retain their own credits
  and licenses.

See [LICENSE](../LICENSE), [licenses/NOTICE.txt](../licenses/NOTICE.txt), and
[licenses/THIRD_PARTY.md](../licenses/THIRD_PARTY.md).

The DERP notice is preserved in
[duct-tape-doom-main/NOTICE.txt](../duct-tape-doom-main/NOTICE.txt); the earlier
Duct-Tape DOOM notice is preserved in `licenses/NOTICE.txt`. These attribution
terms cover their respective upstream contributions. Other components retain
their own licenses, and HELLFORGE retains its own project name.

Launcher builds copy the license texts and both attribution notices into a
`licenses` directory beside the executable. Distribute that directory with
the executable, and provide the corresponding source for the exact build
under GPLv3. Distributing the executable alone omits these accompanying files.

## Project status

- **Severe critical bloodspill.** Enable it in F4 → Combat to see short,
  pressurized jets when damage drops one of seven supported monster types
  into critical health.
  Streams break into falling fragments as pressure drops. Jets leave colored
  splashes on solid walls, and fallout collects in small pools on dry floors.
  The effect needs Blood and Blood Spray and is limited to maps with fewer
  than 200 kill-count monsters. The monster must cross from above 25% of
  spawn health to 25% or less and survive the hit or shotgun discharge.
  A red **SEVERE CRITICAL** notice uses Colored Combat
  Notifications independently of the spray toggle.

Recent source updates for this build family:

- **2 December 2026 (Auckland).** Global Sun 3.3 completes the accepted celestial
  lighting foundation; Optical Lighting 1.0, Rain & Pickup Contact 1.0, Enhanced
  Stealth 1.0/1.1 and Dynamic Atmosphere 1.0–1.3.1 extend the source. The developer
  reported passing Global Sun 3.3 and atmospheric 1.0 tests. The later sky, audio,
  gameplay and performance patches have the individual focused validation scopes
  above. Consolidated SOLID Performance 1.0 supersedes Performance Defaults 1.0,
  enables eligible optimizations automatically and addresses redundant sight,
  glass captures and address-dependent light grouping. Full local integration and
  post-patch WAD performance remain pending. No new binary release ID is asserted.

- **1 December 2026 (Auckland).** Fluid Plasma 1.1–1.3.1 adds charge visuals,
  native audio and Thermal fire/pain reactions, with developer-reported passing
  tests through the committed linker repair. The 1.4 settings and 1.4.1 HUD
  patches address misplaced settings and text overlap. Rain 2.2 adds surface
  flow and authored roof drainage for water and atmospheric blood. See
  [weapon updates](#fluid-ammunition-and-plasma),
  [settings and HUD](#settings-and-hud-consistency) and
  [rain effects](#rain-and-blood-effects) for the separate validation scopes.

- **29 November 2026.** [Dynamic Rain 2.0](#rain-and-blood-effects) adds
  cumulative washout, gradual drying, and rain detail controls. Manual
  verification is pending.

- **28 November 2026.** See [what's new](#whats-new-in-hellforge) for M1
  lighting cache, world-sprite fog, lightning visibility, and hazardous
  liquid contact reactions. The reports distinguish Release builds, native
  regressions, Vulkan captures, and pending checks.

- **Recent combat immersion batch (27 November 2026):** Kinetic Horror and
  Physical Bodies M1/M2 received developer-reported gameplay acceptance; the
  latest Deep Wounds / giblet batch also received a passing-test report. See
  [combat immersion](#kinetic-horror-and-physical-bodies) for configuration,
  architecture and the scope of current verification. No new release ID is asserted.

- **Recent development batch (26 November 2026):** see the
  [feature details and verification notes](#recent-gameplay-hud-environment-and-ai-updates)
  for the HUD, medical recovery, acid, flashlight and Imp changes. The
  documented build identifier is unchanged.

- **Sunder 2308 MAP01 shutdown.** Closing the game during a background lighting
  update now cancels the remaining work. The in-game probe went from at least
  88 seconds before timeout to a clean exit in 0.17 seconds. [HF-001](../Log-Status.md#hf-001--sunder-2308-waits-on-exit)
- **Pinky feeding and retreat.** Pinky faces the direction of its actual step
  and turns toward food before biting. The Windows engine and launcher were
  rebuilt. The in-game visual check is still open. [HF-003](../Log-Status.md#hf-003--pinky-faces-the-player-while-moving-away)
- **DOOM II atmosphere profiles.** Episode Atmosphere includes Starport
  duststorms (SKY1), Burning City smoke and ash (SKY2), and Blood Hell rain and
  fog (SKY3). Burning City smoke was reduced to sparse, thin drifting haze
  with soft, masked edges instead of dense plumes filling the view. The F4 menu
  offers manual profiles and a mode that follows the active sky, including on
  custom WADs when selected. [Atmosphere settings](../duct-tape-doom-main/platform/settings_panel.cpp)
- **Launcher map/add-on separation.** The launcher now has separate tabs for
  the persistent add-on loadout and selectable map WADs. Adding WADs classifies
  them by map markers, legacy mixed lists migrate on load, and switching maps
  does not replace the add-on selection. The launcher preview selects a Baron
  for original Doom and Final Doom IWADs and an Arch-vile for Doom II; this only
  changes preview artwork. [Launcher source](../launcher/Launcher.cs)
- **F4 settings reorganization.** The former flat settings presentation is now
  grouped into 16 categories with relevant sub-tabs and a Find mode. All 312
  unique settings retain their existing keys, ranges, dependencies and saved
  values. Search can match setting names, keys and help text; editing remains
  part of the normal apply/discard flow. The native headless navigation check
  passed 1,910 checks against both Doom and Doom II WADs.
- **Expanded Speedrun HUD.** Secrets, items, health, armor and equipped-weapon
  ammo can each be enabled independently. Split Columns puts map/run statistics
  on the left and player information on the right with separately adjustable
  placement; Row and Column remain available. Speedrun HUD only hides other
  gameplay overlays while keeping menus, automap and the weapon wheel available.
  Settings persist through the normal F4 flow, and native settings/render
  checks cover the layouts and stat toggles.
- **Selected Texture Immersion expansion.** The opt-in shader effect now covers
  selected body and flesh panels, gates, eye switches, bleeding pipes and
  faces, animated fire walls, and Doom II skies. It uses original WAD artwork;
  the approved production pass removed the cavity enhancement that caused
  unwanted dark spots. The Doom II Vulkan gallery rendered 23 selected scenes;
  selected regions changed while sampled unselected artwork stayed unchanged.
  Shader generation and Windows x64 packaging passed. Metal runtime checks
  remain pending. [Design](../docs/changes/SELECTED_TEXTURE_IMMERSION_DESIGN.md) ·
  [Verification](../docs/changes/SELECTED_TEXTURE_IMMERSION_TESTS.md)
- **Critical bloodspill refinement.** Critical-hit blood was reshaped from a
  uniform burst into irregular pressure streams that fragment and fade, with
  wall splashes and small floor pools. The severe effect remains separately
  gated from the low-health/critical combat message. Monster color mappings and
  effect budgets are documented in the source and combat settings.
- **Weapon Discovery.** F4 can keep Classic monster weapon drops, replace them
  with skill-scaled ammo, or use Scarce Ammo quantities. Focused native checks
  covered quantities, ammo caps, save/load and mode fallbacks. The CTest run
  passed 38/39 in the existing build directory; the one portability test passed
  when rerun from a fresh writable directory. [Report](../docs/changes/WEAPON_DISCOVERY_TEST_REPORT.md)
- **Revenant Soul Release.** Added a bounded visual soul-release effect to
  Revenant deaths, with focused native smoke coverage. This is cosmetic and
  does not change weapon damage or monster behavior.
- **Arch-vile fire spawn coordinate.** Corrected `A_VileTarget()` to pass the
  target's Y coordinate as the fire actor's Y position. This is a one-line
  placement fix; Arch-vile AI, damage, sound, timing and rendering are unchanged.

- **Oku map visibility work.** Conservative camera-frustum checks reject
  subsectors and wall geometry before vertex generation, while uncertain cases
  keep the original renderer path. In the 64-view diagnostic comparison, world
  preparation measured 8.58 ms without culling and 4.73 ms with culling;
  generated world triangles fell from 122,036 to 35,068 per view. This is a
  geometry-stage result, not a claim of whole-game FPS improvement. Full image
  parity and moving-door edge-case coverage remain incomplete, so the README
  does not characterize the feature as fully validated.
- **Oku moving-sector relight optimization.** A reusable spatial index narrows
  the baked wall strips checked during relighting, and each job deduplicates
  identical marked regions. In a same-build, uninstrumented 12-second moving,
  no-monster traversal, frame rate changed from 28.07 to 33.22 FPS; median frame
  time changed from 28.147 to 26.477 ms, p95 from 57.625 to 52.393 ms, p99 from
  252.692 to 70.801 ms, and maximum from 337.400 to 77.471 ms. The player
  traveled 4,232 and 4,445 map units respectively, so path lengths were close
  but not identical. Detailed profiling measured relight setup at 201.435 to
  12.193 ms and marking at 185.413 to 0.483 ms; background worker time and GPU
  upload staging did not improve. The optimization preserves exact masks in
  the Oku verification run. [Relight implementation](../duct-tape-doom-main/platform/scene3d/relight.cpp)

### Known checks and debugging history

The [bug and debugging log](../Log-Status.md) records reproductions, causes,
fixes, verification levels and follow-up checks. Current open validation items:

- SOLID Performance 1.0: complete Windows build/CTest, comparable DiE.wad frame
  traces, destructible geometry, save restoration, glass GPU behavior and repeated
  light-cache source fingerprints. Deeper SOLID backend optimization remains blocked
  on the parent map/volume source and complete test tree.
- Atmospheric Polish 1.3.1: actual computer-presence and movement-audio MSVC test
  linkage, moon/dusk transitions, star/Mars/cloud occlusion, wind sound, F4 layout
  and updated launcher parity. Shader-source updates require regeneration.
- Optical Lighting, Rain & Pickup Contact and Enhanced Stealth: complete local
  rendering/gameplay integration beyond their focused fixtures.

- Inferno lightning now recognizes the short `TRE1` tree actor correctly, but
  the E3M1 in-game visual check is still open. See [HF-004](../Log-Status.md#hf-004--inferno-lightning-targets-only-the-large-tree).
- The Pinky facing correction builds successfully; its retreat, obstacle
  detour and feeding animation still need an in-game visual check. See
  [HF-003](../Log-Status.md#hf-003--pinky-faces-the-player-while-moving-away).
- Burning City smoke uses thin, soft-edged haze; inspect the result in-game
  against a bright sky. See [HF-010](../Log-Status.md#hf-010--burning-city-smoke-has-rectangular-edges).
- Large-map visibility culling still needs full image-parity and moving-door
  coverage. Its measured geometry-stage result is not whole-game FPS evidence.

Resolved build issues include relocation-stale CMake caches, launcher settings
skipped by fast builds, ambiguous Windows Python discovery, and tracked files
inside `test-references/`; see HF-005 through HF-008 in the log. The Sunder
2308 slow-exit and SDL storm-audio shutdown crash fixes are recorded as verified
there as well.

**README baseline: build 2026.11.15.6.** This identifier is the documented
source baseline; earlier documented improvements were rebuilt and packaged
afterward, but no new release identifier is asserted. The six 26 November feature
updates are described from developer-reported implementation and acceptance;
packaging and exact build identifiers for that batch were not supplied. The sky, soft sun-shaft, HUD bloom,
monster skin-damage, decoration-ambience and Corpse Decomposition M1/M2 updates
above were developed as incremental source patches for this build family.
The user reported successful Windows build and gameplay tests for decomposition
M1 after the visual-activation repair, and for M2 after its missing-symbol linker
repair. These reports establish the acceptance of the tested changes, **not**
comprehensive PWAD compatibility, per-effect GPU-memory savings or FPS results.
No new release/build identifier is asserted solely because a patch package exists.
The 27 November combat immersion update likewise records source development and
reported acceptance rather than a separately numbered binary release.

The survival and retaliation update has focused rules and real engine checks.
See the dated report for its original build coverage and remaining in-game
checks for visual steering, crowded-map performance, and animation.
[Survival and retaliation report](../docs/changes/SURVIVAL-ESCAPE-AND-FRENZY-RETALIATION.md)

Build 2026.11.14.1 was an earlier integration milestone. Its original performance
policy is superseded by the current default-on guarded SOLID Performance update.
Idle-search reuse now also permits eligible pristine SOLID maps, with revocation
on destruction or save restoration; normal solid-map launches retain destruction.
Profiling and verification remain opt-in; some benchmark tools require a
diagnostic build. Historical reports retain their original builds, dates and coverage
limitations; see the current release notes for the integration checks and
outstanding manual coverage.

## Visual showcase

A gallery of HELLFORGE's visual systems, organized by feature so that players
can see the experience and developers can connect the presentation to its
implementation. Browse the [screenshot assets](../docs/assets/) as they are added.
Captures should show actual gameplay or clearly identified diagnostic comparisons,
not concept renders. Some optional combat effects contain stylized pixel-art gore.

<!-- Gallery maintenance: insert verified relative image links from docs/assets/
     beneath the matching heading. Prefer one strong capture or a labeled
     before/after pair; use descriptive alt text, preserve aspect ratio, and
     avoid duplicate or near-identical frames. Do not add placeholder filenames.
     For animated effects, a short linked clip or compact GIF can complement
     screenshots. Include map, relevant settings and build when known. -->

### Atmosphere, skies and storms

Layered skies, outdoor fog, lightning, sun shafts, dynamic day/night, changing
clouds, stars, Milky Way-like band, moon, optional Mars and episode-specific
atmosphere. [Atmospheric rendering details](#recent-atmospheric-rendering-and-cosmetic-fx-updates).

<!-- Add verified day/dusk/night, Mars, galactic sky, fog, storm and sunlight captures here. -->

### Rain, roof drainage and living liquids

Surface-adhering runoff, skylight drips, Blood Hell rain, puddles, acid and lava
surface activity, corrected rain descent and pickup grounding. [Rain and blood effects](#rain-and-blood-effects) ·
[Living liquids](#living-liquid-surfaces--acid-and-lava-bubbles).

<!-- Add verified water and crimson runoff comparisons and liquid surface captures here. -->

### Physical lighting and materials

Source-driven illumination, emissive fixtures, celestial glass and bounce,
diffuse sky access, shadows, optical bloom and selected texture immersion. [Lighting architecture](#physical-environment-lighting-10).

<!-- Add verified lighting comparisons and material close-ups here. -->

### Destructible environments and reactive decorations

Broken surfaces, debris, extinguished fixtures and environmental reactions.
[Reactive decorations](#reactive-decorations-10) · [Feature catalog](#feature-catalog).

<!-- Add verified environmental before/after captures here. -->

### Weapon presentation and elemental effects

Fluid Ammunition, charged Ion and Thermal plasma, muzzle energy, projectile
lighting and pixel flames. [Weapon features and controls](#fluid-ammunition-and-plasma).

<!-- Add verified weapon charge, discharge and pixel-fire captures here. -->

### Monsters, injuries and physical bodies

Monster skin damage, visible eye injuries, ragdoll poses, physical impacts
and corpse reactions, enhanced invisibility and species-specific impact effects. [Combat immersion](#kinetic-horror-and-physical-bodies) ·
[Monster presentation](#demons-immersion-10).

<!-- Add selected verified combat-presentation captures here. -->

### Living environment and creature details

Cacodemon saliva and attack vapor, Pain Elemental embers, organic decoration
ambience and progressive corpse appearance.
[Demons Immersion](#demons-immersion-10) · [Atmospheric and cosmetic FX](#recent-atmospheric-rendering-and-cosmetic-fx-updates).

<!-- Add verified close-up creature and environmental captures here. -->

### Launcher, settings and HUD

The launcher, organized F4 pages, Modern HUD ammunition/charge presentation,
and configurable Speedrun HUD.
[Settings and HUD consistency](#settings-and-hud-consistency) ·
[Speedrun HUD](#speedrun-hud-20).

<!-- Add verified launcher, F4 and HUD screenshots here. -->

[Back to top](#doom-hellforge-by-thiago-scheffer)
