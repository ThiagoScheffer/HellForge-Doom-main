# DOOM: HELLFORGE by Thiago Scheffer

**Classic DOOM. A more physical world. Your rules.**

*An old vision, reforged two decades later.*

**Windows x64 · C / C++ / C# · SDL3 · Vulkan · GPLv3**

[Play](#download-and-play) · [Features](#explore-hellforge) · [Weapons](#weapons-and-combat) · [Living Acoustics](#living-acoustics) · [Abyssal Creatures](#abyssal-creatures) · [Screenshots](#visual-showcase) · [Build](#building) · [Recent changes](#recent-source-changes) · [Documentation](docs/README.md) · [Credits](#source-and-credits)

DOOM: HELLFORGE is a personal Windows fork of classic DOOM, built on Tuin-Doom-Enhanced and the DERP / Duct-Tape DOOM engine and renderer. It explores a more atmospheric, physical and reactive world while preserving the recognizable pixel-art identity of the original game.

Explore dynamic lighting, living weather, material-driven environmental audio, reactive environments, optional weapons, supernatural encounters, physical bodies and immersive equipment. Play close to the original or configure your own dystopian horror experience through **F4**. Cosmetic effects and gameplay-changing options are separated where practical.

**Source documentation updated: 7 December 2026 (NZDT, Auckland).** Covers Weapon Categories Expansion 1.2, Native Weapon Wheel 1.0, Living Acoustics 1.0 and Abyssal Monster Framework 3.1 — Living Darkness. These are subsystem revisions, not a new executable release number.

<!-- Add a current flagship screenshot here once supplied, using docs/assets/. -->

## Why HELLFORGE exists

Around 2005, I began writing ideas for a project I called **DOOM Reforged**. I had already imagined much of its visual identity, lighting, weapons and mood. But those ideas were beyond what I knew how to implement at the time. The project became something closer to a dystopian book: a collection of concepts and unfinished possibilities. Life took me in many different directions, and the ideas were forgotten.

Years later, with only my study laptop, I wanted to play DOOM again. I tried many source ports, including Vulkan projects, searching for the lighting and atmosphere I had imagined. There were many amazing projects, but none quite matched the experience I wanted. DOOM has always been part of my childhood memories. Somehow, coming back to it brings me a little peace.

One day, when I wasn't feeling particularly well, I discovered Tuin-Doom-Enhanced. I put on some DOOM music, downloaded it and gave it a try. I genuinely enjoyed it, and I could see possibilities. When I found its GitHub repository, I grabbed some snacks and a drink, set up my development environment and started reading the code. It compiled successfully. I began fixing things, experimenting with lighting and revisiting the old ideas. Suddenly, it felt possible.

Reading the source also led me to Duct-Tape DOOM and DERP. I remember finding its early development videos and being excited by what the project could do. Those developers' work made it possible for me to explore ideas I had carried for years.

HELLFORGE is the continuation of that forgotten vision. Much of it has taken shape during late nights while searching for employment and dealing with burnout. Coding, testing, listening to music and making some good food have become part of a routine that helps me keep going.

This is not an attempt to make the definitive version of DOOM or compete with the wonderful projects in its community. It is my interpretation of a game that has meant a great deal to me throughout my life.

**Because we love DOOM.** — Thiago Scheffer

## Design philosophy

- Preserve classic DOOM's recognizable artwork, architecture and rhythm.
- Make lighting, weather, materials, bodies and environments feel connected.
- Keep cosmetic immersion and optional gameplay rules independently configurable where practical.
- Favor bounded workloads, conservative optimizations, caching and explicit compatibility limits.
- Develop original HELLFORGE subsystems where practical, reusing compatible engine services rather than duplicating them.\n- Respect the DOOM community, upstream contributions and original licenses.

## Download and play

1. Build or obtain `DOOM-Hellforge.exe`.
2. Select a compatible Doom, Doom II, Final Doom or Freedoom IWAD. Commercial IWADs are not included.
3. Select the level WAD in **MAP WADS**, and arrange additional WAD/PK3 content in **ADD-ON LOADOUT**.
4. Start the game with **PLAY GAME**. Use **F4** and Find to discover settings; apply changes to save them.

The documented Windows launcher requires Windows x64, a Vulkan-capable driver and .NET Framework 4.5+. Game settings and saves use `%APPDATA%\Local Games\DOOM Hellforge`; launcher data uses `%LOCALAPPDATA%\DOOM-HellforgeLauncher`. For older configuration and launcher details see the [previous detailed README](docs/README-history-2026-12-02.md#download-and-play). The current launcher implementation was not supplied for this revision.

Weapon and monster modules have native resource-loading paths separate from ordinary add-on load order. See [optional monster modules](#optional-monster-modules) for local development setup. Public distribution of external asset packages is subject to their respective permissions; missing monster packages do not prevent ordinary gameplay.

## Explore HELLFORGE

### Lighting, optics and atmosphere

A world lit by celestial sources, windows, emissive materials and artificial fixtures. Global Sun, physical environment lighting, optical exposure, bloom, soft glow and lens flare provide different ways to shape the visual mood. Atmospheric Light Immersion connects lighting to rain, humid air and wet surfaces. Blood Eclipse 2.0 introduces an enhanced fictional corona; living skies include dynamic day/night, local time, storms, stars, Moonlight and optional Mars on supported environments. Dystopian Ambient adds distant architecture and powered infrastructure.

[Lighting and atmosphere guide](docs/features/lighting-atmosphere.md)

![Existing atmospheric screenshot](docs/assets/immersive-skies1.jpg)

### Weapons and combat

Fluid Weapons expands the original weapon presentation. Alternative ammunition includes Slugs and fictional Hellfire (Dragon's Breath); Fluid Plasma provides Ion and Thermal charge profiles. Infernal Particle FX adds optional thermal presentation and environmental impacts. Kinetic Combat Feedback adds configurable camera, body and audio responses without changing damage itself.

#### Weapon Categories Framework — Expansion 1.2

The optional Weapon Categories Framework registers **M16, Bolt Rifle, AK47 Assault Rifle, Dual Berettas, UAC Sniper Rifle, Arcwire, Nullpoint and SRSG (Super Riot Shotgun)**, with configurable availability and acquisition. Original categories and ammunition remain the framework's foundation. Modules use native gameplay controllers and separate artwork/audio resources.

- **Dual Berettas:** full-auto alternating fire; UAC Sniper retains semi-automatic behavior.
- **M16:** refreshed pickup and first-person artwork, with the existing gameplay and sound preserved.
- **SRSG:** an independent shotgun-category variant available in Doom 1 and Doom II. The default 25% alternative map-pickup policy applies to eligible regular Shotgun pickups, not Super Shotgun pickups. A converted pickup grants the variant; original weapons are not guaranteed. Ownership remains independent.
- **Category rotation:** cycle owned Shotgun and SRSG variants in Doom 1; Doom II also includes the independently acquired Super Shotgun. Original Slug and Hellfire modes remain isolated to their respective stock weapons.

| SRSG ammunition | Base behavior | Reserve |
|---|---|---|
| Birdshot | Ten hitscan pellets, 5–10 base damage per pellet; two shells per discharge, faster cadence | Ordinary shells |
| Bolo | Two nearby hitscan contacts, 22 + 23 base damage if both connect; one round per discharge, slower cadence | 12 rounds, 24 with backpack |

Bolo ammunition uses an independent reserve and the existing alternative-ammunition selection controls. By default eligible map shell boxes have a 5% chance to grant four Bolo rounds; a backpack grants six, subject to capacity. Bolo's enhanced bleeding is optional and respects the existing progressive bleeding master setting and biological eligibility. Lower-tier eligible monsters receive severe bleeding; larger eligible monsters escalate on subsequent qualifying hits. A single discharge cannot apply the escalation twice to the same target.

**Bolo Twin Impact:** the paired contacts can create elongated cut decals on supported wall sections and recessed cut-shaped wounds on supported living monster sprites. These are cosmetic effects controlled by Gun Impacts and Wound Holes, independent of the enhanced-bleeding switch. There is no simulated connecting wire or geometry incision; unsupported surfaces and artwork retain existing fallbacks. Wall marks use the existing decal budget and fade lifecycle (60-second lifetime).

#### Native Weapon Wheel 1.0

HELLFORGE's replacement radial selector uses original native C++ wheel code, a clean pixel-art background, nine fixed sectors, live weapon artwork and a restrained red selection highlight. It removes the previous baked wheel-art dependency while retaining the shared HUD font and engine APIs.

Hold **Q**, move the mouse toward the desired sector and release Q to equip. Unowned weapons are dimmed, and the existing category-cycling behavior, cancellation controls and HUD/session compatibility guards remain. The existing slowdown to **5% of normal simulation speed** in supported single-player sessions is unchanged. Stock weapons use loaded WAD sprites; WCF variants use their module pickup art. Missing artwork falls back to a text label. The new pixel geometry is cached rather than rasterized anew each frame.

#### Combat notifications

Critical-hit and critical-bleeding messages now resolve the creature's actual registered Abyssal identity instead of its stock native host. Frenzy and eye-injury/rage notices share the corrected name lookup where applicable. Deferred shotgun notifications retain their target name safely, and lethal later pellets still suppress the notice. This is a naming correction, not a change to damage thresholds or eligibility.

Examples: `CRITICAL HIT - AZAZEL`, `CRITICAL BLEEDING - SHOTGUN GUY`.

[Weapons and combat guide](docs/features/weapons-combat.md)

<!-- Future screenshots: native weapon wheel, SRSG, Bolo effects, weapon lineup and energy weapons in docs/assets/. -->

### Living Acoustics

**Living Acoustics 1.0 — Material-Driven Environmental Audio** introduces original procedural environmental sound profiles integrated with the existing spatial mixer, acoustic propagation, obstruction, stereo positioning, reverb and combat ducking. Sound placement follows loaded map materials rather than episode numbers.

| Profile | Environmental context | Sound character |
|---|---|---|
| Cavern | Enclosed rock surfaces | Sparse resonant drips and underground air |
| Organic | Flesh and skin surfaces | Wet pulses and subtle organic movement |
| Infernal | Demonic marble and Hell architecture | Slow, low atmospheric tones |
| Radioactive | Nukage and supported slime pools | Supplementary Geiger-like ticks |
| Electrical | Computer and electrical fixtures | Hum and intermittent resonance; destroyed fixtures fall silent |

The five profiles provide three original 16-second procedural variations each. Existing water, lava, fire, wind, rain and machinery ambience remain available. The implementation does not import Universal Ambience scripts, recordings or actors.

Configure the master switch, relative volume (65% default) and individual profiles in **F4 → Audio → Ambience**. The existing master ambience and effects-volume controls remain authoritative.

#### Optional OGG sound palette

Create a `LivingAcoustics` directory beside the active `graphics.cfg`, or pass an absolute directory using `-living-acoustics-dir "C:\\MySounds\\LivingAcoustics"`.

```text
LivingAcoustics/
  cavern-1.ogg        cavern-2.ogg        cavern-3.ogg
  organic-1.ogg       organic-2.ogg       organic-3.ogg
  infernal-1.ogg      infernal-2.ogg      infernal-3.ogg
  radioactive-1.ogg   radioactive-2.ogg   radioactive-3.ogg
  electrical-1.ogg    electrical-2.ogg    electrical-3.ogg
```

Replace any individual variation with an Ogg Vorbis file (not Opus), 1.25–30 seconds, mono or stereo, 4–192 kHz, at most 8 MiB per compressed file and within the decoder's sample limit. Restart the game to reload; no source changes or recompilation are needed. Missing or rejected files fall back to procedural sounds. Audio conversion includes seam blending and normalization to the existing 11,025 Hz, 8-bit mono ambience bus; this is not a high-resolution streaming audio system. Use recordings with appropriate permissions.

Material discovery occurs at level load, with sector-aware source merging, spatial indexing and bounded acoustic candidate selection. The new profiles have a maximum of 48 expensive acoustic evaluations per profile and 15 additional continuous voices. Audio decoding and preparation occur before opening the audio stream, not inside its callback. Arbitrary runtime texture substitutions do not rebuild the source map. Full Vorbis startup integration, listening quality and real-map performance were not independently established by the focused PCM/mixer tests.

[Living Acoustics implementation notes](docs/changes/Living-Acoustics-1.0.md)

### Abyssal Creatures

**Abyssal Monster Framework 3.1 — Living Darkness** expands the supernatural roster to 14 creatures: five existing built-in encounters and nine optional external resource modules with native controllers. Familiar maps can produce different encounters through night, rain, monster deaths, darkness, wall materials, water and toxic pools.

| Creature | Rarity | Encounter identity |
|---|---|---|
| DarkLostSoul | Rare | Revenant-linked emergence |
| BloodyLostSoul | Common | Nighttime Mancubus-linked corruption |
| Ghoul | Legendary | Harbinger of the Dead |
| HellRevenant | Legendary | Night portal after Revenant population completion |
| DemonMarine | Rare | Rain-dependent corrupted soldier replacement |
| Abaddon | Unique | Floating Cacodemon replacement with alternating projectile combinations |
| Azazel | Legendary | Portal following an eligible Baron death; infernal barrages and regeneration |
| Blood Ghost | Rare | Floating manifestation from map-placed dead marine remains |
| Blot | Unique | Dark wall emergence and movement-speed aura |
| Carrionnette | Rare | Revenge manifestation following a Revenant death |
| FleshWizard | Unique | Nocturnal water emergence and damage empowerment |
| ImpTrite | Rare | Toxic parasite released by a confirmed Imp gib |
| SlimeWorm | Unique | Independent predator emerging from mud or slime |
| SmallRat | Rare | Small scavenger around dark corpses |

#### New encounter profiles

The following are default values for the nine external modules, subject to the master Abyssal setting, individual configuration, asset availability, session guards, eligible locations and successful native collision checks.

| Creature (stable ID) | HP | Default chance / roll basis | Lifetime cap per map |
|---|---:|---|---:|
| Abaddon (6) | 1,200 | 8% / eligible map | 1 |
| Azazel (7) | 2,400 | 2% / eligible Baron encounter | 1 |
| Blood Ghost (8) | 180 | 10% / eligible marine corpse | 2 |
| Blot (9) | 300 | 6% / eligible map | 1 |
| Carrionnette (10) | 250 | 8% / eligible Revenant death | 2 |
| FleshWizard (11) | 750 | 5% / eligible map | 1 |
| ImpTrite (12) | 35 | 12% / confirmed eligible Imp gib | 4 |
| SlimeWorm (13) | 350 | 8% / eligible map | 1 |
| SmallRat (14) | 15 | 15% / eligible corpse | 4 |

These probabilities do not guarantee encounters. Original map monster counts and stock finale restrictions are preserved by the relevant native policies; compatibility with every custom boss script is not guaranteed.

- **Abaddon:** replaces an eligible original Cacodemon, preserving its kill-count contribution. Alternates two large shots and a three-projectile barrage.
- **Azazel:** additional portal encounter with a three-second delay and bounded placement. Regenerates up to 60 HP every eight seconds on eligible pain reactions, capped at maximum health. White missiles track their original target with a three-degree-per-tic steering limit. Optional night-only portals and explosion resistance default to off.
- **Blood Ghost:** manifests near an eligible map-placed marine corpse as the player approaches, excluding player corpses. On death, its body compresses toward the ground over three seconds using the existing acid-residue presentation; this creates no new damaging hazard. The original marine corpse remains.
- **Blot:** manifests from accessible dark wall faces with `BODY_1`, `BODY_2`, `W102_2`, `WALL50_1` or `WALL50_2`, then pursues through normal monster collision and movement. Doubles movement speed of eligible nearby monsters within 384 units, with a two-second grace period and immediate removal when the source dies. Identical buffs do not stack; the bounded cache can limit recipients in dense maps.
- **Carrionnette:** prioritizes the original Revenant's killer if alive. Uses native melee and ranged attacks. On death, removes the linked Revenant corpse only if it still exists and is dead; resurrected Revenants are protected.
- **FleshWizard:** appears during atmospheric night in unlit `FWATER1–4` pools. Gray-white sprite illumination and a support aura double direct attack damage for up to four eligible monsters within 512 units. Environmental and periodic damage are excluded; empowerment ends when the source dies.
- **ImpTrite:** only appears after a confirmed original Imp extreme death, not an ordinary kill. Its toxic bite uses the existing native acid damage pathway (6 HP per bite). On death, the incorrect `IMHDH0` frame is suppressed and the actor is replaced with a single stock `POL5A0` blood pile.
- **SlimeWorm:** emerges from `NUKAGE1–3`, `SLIME01–08` or `MUD`/`MUD1–3`, not the solid rock/metal `SLIME09–16` floors. Attacks monsters and players independently, using acid melee and ranged attacks. Searches for eligible corpses within 192 units, pulls one at a time within 96 units through native collision-aware movement, and consumes a corpse after two seconds at close range for up to 25 HP of healing.
- **SmallRat:** scavenges eligible corpses in dark environments, nibbles without removing the body, and retreats or bites defensively rather than continuously pursuing the player. Uses a small per-instance collision footprint.

Darkness-dependent spawns use validated local illumination and sunlight information from the renderer. They fail closed when required lighting data is unavailable, disabled, stale or rebuilding. Environmental sites are cached at map load and revalidated before spawning; emergence starts at a collision-valid destination and is visually presented rather than permitting normal movement through walls.

DROPITEMS adds configurable Common, Rare, Unique and Legendary reward policies, with optional visual effects and MK-II identification. New monsters participate through the existing registry and rarity lookup, rather than a separate reward system. Encounter and reward probabilities are not guaranteed spawns or drops.

#### Optional monster modules

The native resource layout is parallel to `weapons/`:

```text
duct-tape-doom-main/
  weapons/
  monsters/
    registry.h
    monster_definition.h
    presentation.h
    abaddon/assets.pk3
    azazel/assets.pk3
    blood_ghost/assets.pk3
    blot/assets.pk3
    carrionnette/assets.pk3
    fleshwizard/assets.pk3
    imptrite/assets.pk3
    slimeworm/assets.pk3
    smallrat/assets.pk3
```

Module directories contain their definitions, credits and archive checksums. Their required sprite resources are validated in isolated banks; optional audio is namespaced and falls back to stock sounds if missing. No original DECORATE or ZScript gameplay is executed. Additional monsters still require explicit native registration and behavior integration; merely adding a folder is insufficient.

For local development, keep `monsters/` alongside `weapons/` in the resource root, or specify the parent directory with `-monsters-root "C:\\Hellforge\\resources"`. The existing `-wcf-root` can serve as the shared resource root. Restart after modifying packages. Do not load the archives into the global sprite namespace with `-file`. Missing or invalid required artwork disables the affected encounter instead of preventing startup.

In **F4 → Abyssal Creatures → Monster Modules**, enable desired modules and set encounter probabilities; availability and compatible session restrictions still apply. Existing single-player guards exclude LAN, demos and Arcade; new external modules require the accelerated Doom renderer. Settings for encounter admission apply to future maps. Existing saves use versioned Abyssal extensions through AB06; earlier formats remain supported by the implementation. Missing assets trigger module-specific host normalization or deferred removal of additional actors, with pending encounters canceled as appropriate. Aura caches rebuild after loading. Full interoperability across every old save and custom map is not asserted.

**Distribution:** the optional archives are prepared for local development. Public redistribution of the exact third-party artwork and sounds has not been cleared. The runtime folder layout is ready for eventual bundling, but launcher bundle automation remains outstanding. See [monster packaging notes](duct-tape-doom-main/monsters/PACKAGING.md) for resource layout and provenance; the 3.1 registry supersedes the earlier staged-module status described in those notes.

[Bestiary and DROPITEMS guide](docs/features/abyssal-creatures.md)

<!-- Future bestiary screenshots belong in docs/assets/. -->

### Immersive visor and UAC equipment

An optional helmet presentation combines Unified HUD instruments, illuminated trim, curved glass, liquid droplets, contamination and drying. Classic HUD remains available. Stored Night Amplifier equipment, MK-II spectral vision and a configurable health scanner offer optional gameplay extensions. Corner peeking and damage-responsive Terror Immersion effects provide further ways to customize the experience.

[Visor, equipment and controls guide](docs/features/visor-equipment.md)

<!-- Future screenshots: Unified HUD, visor rain and MK-II modes in docs/assets/. -->

### Monsters, survival and a reactive world

Monster injuries, survival behavior, feeding, patrols, pursuit and encounter controls can reshape combat. Smart AI provides optional sight and distant attack policies; these can alter gameplay and are not purely performance optimizations. Physical sprite bodies, material-aware impacts, environmental corpse reactions, organic decay, breakable decorations, liquid runoff, destructible surfaces and incendiary/corrosive barrels help the world retain the aftermath of encounters.

[Monsters and reactive world guide](docs/features/monsters-world.md)

![Existing reactive decoration screenshot](docs/assets/dynamic-decorations-breakinglight1.jpg)

### Performance and compatibility

Guarded visibility optimization, persistent lighting cache, bounded simulations and conservative filtering aim to keep complex maps playable without unnecessarily reducing visual quality. Recent additions use cached radial-wheel geometry, spatially indexed ambience sources, deterministic encounter RNG, bounded environment searches and shared monster projectile budgets. The Living Darkness controller limits cached sites to 256 per profile, placement checks to eight per profile per second, new encounter records to 16 and shared custom projectiles to 32. These are implementation budgets, not measured frame-rate improvements. Real performance depends on hardware, WAD complexity and enabled effects. Some gameplay extensions are single-player only, and replacement sprites, voxel models or modified actor definitions can limit support. The documented target is classic Doom/Boom-style WADs, not a general GZDoom scripting runtime.

[Performance and compatibility guide](docs/features/performance-compatibility.md)

## Visual showcase

These are existing project screenshots, not a representation of every current feature. New screenshots will replace or supplement them as updated gameplay captures become available.

| Existing atmosphere | Existing lighting |
|---|---|
| ![Sky](docs/assets/immersive-skies2.jpg) | ![Lighting](docs/assets/New-ImmersiveLight1.jpg) |
| ![Cold fog](docs/assets/immersive-weathercoldfog1.jpg) | ![Light fixtures](docs/assets/mmersive-lightingtypes-fluorescent1.jpg) |

[Image directory and screenshot plan](docs/visual-showcase.md)

## Building

The documented Windows build uses Visual Studio 2022 C++ Build Tools, CMake and the Windows SDK. Run the Windows build entry point from the repository root. The supplied README documents `Build-Hellforge.bat`; the recent native patch reports specify `Build-Hellforge-V2.bat` for their local acceptance builds. Use the script present in the matching local checkout; the parent build scripts were not supplied for verification in this update. Shader changes may require `Recompile-Shaders.bat`; the recent weapon, audio and Abyssal patches introduce no shader-source changes. See [BUILDING.md](BUILDING.md) for requirements, native tests and packaging. The documented output is `dist/DOOM-Hellforge.exe`.

The documented engine build identifier remains `2026.11.15.6`; no replacement identifier has been supplied. This README describes source features, not a newly certified binary release.

## Recent source changes

| Date (NZDT) | Subsystem revision | Main additions and fixes |
|---|---|---|
| 6 Dec 2026 | Weapon Categories Expansion 1.0 | Automatic Dual Berettas, M16 artwork, SRSG Birdshot and Bolo, independent reserve and bleeding policy |
| 6 Dec 2026 | SRSG Doom 1 Hotfix 1.1 | Regular Shotgun host, independent pickup ownership, Doom 1 compatibility, save migration |
| 6 Dec 2026 | Bolo Twin Impact 1.2 | Paired hitscan contacts, wall cuts and sprite wounds, per-discharge bleeding deduplication |
| 6 Dec 2026 | Native Weapon Wheel 1.0 | Original radial selector, live weapon sprites, retained controls and slowdown |
| 6 Dec 2026 | Living Acoustics 1.0 | Five procedural sound profiles, optional OGG palette, bounded spatial audio queries |
| 7 Dec 2026 | Abyssal Framework 2.0 Foundation | Abaddon, Azazel, isolated resource packages, AB05 persistence and availability fallback |
| 7 Dec 2026 | Combat Notification Names 2.0.1 | Correct registered monster names in critical and related HUD notices |
| 7 Dec 2026 | Abyssal Framework 3.0 Corpse Foundation | Blood Ghost, Carrionnette, ImpTrite, seven additional resource packages and AB06 persistence |
| 7 Dec 2026 | Abyssal Framework 3.1 — Living Darkness | Blot, FleshWizard, SlimeWorm, SmallRat, support auras, Azazel seeking/night/resistance options, three corpse-death fixes |

Detailed patch reports are retained in the development change history. The latest available source archives contain the SRSG/Bolo, wheel and Living Acoustics components; the monster framework descriptions incorporate the sequential 2.0, 2.0.1, 3.0 and 3.1 patch deliveries. This is a documentation consolidation, not a new merged source patch.

### Current validation and outstanding work

The project author reported successful tests and approval through Bolo Twin Impact 1.2, Abyssal Framework 2.0, Combat Notification Names 2.0.1 and the 3.0 Corpse Foundation. The native wheel and Living Acoustics deliveries passed focused fixtures; their components are present in the later supplied source, but no separate full runtime acceptance report was supplied here. Living Darkness 3.1 passed optimized native and UBSan fixtures, asset checks and targeted native syntax checks in its implementation report; a subsequent local gameplay acceptance report has not yet been provided.

The focused tests cover weapon ownership and ammunition isolation, wheel selection, sound synthesis and PCM conversion, environmental source budgets, monster identity, encounter eligibility, buffs, corpse lifecycle and save-record restoration. Fixture results do not establish full Windows linking, Vulkan rendering, real-map lighting behavior, decoder playback or complete savegame compatibility. No new executable or performance benchmark was produced for this README revision.

The following remain outside the implemented scope:

- Carrionnette's dedicated leap and Azazel's persistent ground-fire hazard.
- SlimeWorm's proposed two-corpse simultaneous suction; the implemented controller handles one at a time.
- FleshWizard's world-emitting gray light (currently sprite illumination); SmallRat's feeding is non-consuming.
- Full consolidation of legacy monster controllers into one modular instance system; exact temporary aura timers are rebuilt rather than serialized.
- Critical-hit thresholds still use native host maximum health rather than effective Abyssal maximum health; the notification fix changes names only.
- Launcher bundle automation, settings catalogue parity, and clearance of externally sourced artwork/audio for public redistribution.

Visceral Anatomy (the proposed gore-pack expansion) was deferred; neither gore pack nor its code was integrated.

## Development and creative tools

HELLFORGE combines engine programming, shader development, pixel-art editing, sound design and DOOM asset work. Tools used include Visual Studio Code, OpenAI Codex, Notepad++, Python, Adobe Photoshop, Microsoft Paint, Adobe Audition, Audacity and SLADE.

## Documentation and project status

[Documentation index](docs/README.md) · [Historical detailed README](docs/README-history-2026-12-02.md) · [Change history](docs/changes/) · [Documentation audit](docs/documentation-audit.md)

Source observations, historical implementation reports, focused test results and developer-reported playtests are different forms of evidence. A registered control or native integration hook does not establish full runtime correctness. Experimental features retain their compatibility restrictions. No new executable build or performance benchmark is claimed by this documentation update.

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

Original HELLFORGE additions include the native wheel-specific implementation, Living Acoustics material/synthesis policies and new Abyssal gameplay controllers. They continue to use existing engine APIs and dependencies; rewriting a subsystem does not remove the project's upstream attribution or GPL obligations. External WCF and Abyssal artwork and audio retain their respective creator credits and licensing requirements. The supplied development archives do not establish public redistribution rights.

See [LICENSE](LICENSE), [licenses/NOTICE.txt](licenses/NOTICE.txt), and
[licenses/THIRD_PARTY.md](licenses/THIRD_PARTY.md).

The DERP notice is preserved in
[duct-tape-doom-main/NOTICE.txt](duct-tape-doom-main/NOTICE.txt); the earlier
Duct-Tape DOOM notice is preserved in `licenses/NOTICE.txt`. These attribution
terms cover their respective upstream contributions. Other components retain
their own licenses, and HELLFORGE retains its own project name.

Launcher builds copy the license texts and both attribution notices into a
`licenses` directory beside the executable. Distribute that directory with
the executable, and provide the corresponding source for the exact build
under GPLv3. Distributing the executable alone omits these accompanying files.
