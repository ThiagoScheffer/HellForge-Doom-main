# DOOM: HELLFORGE by Thiago Scheffer

**Classic DOOM. A more physical world. Your rules.**

*An old vision, reforged two decades later.*

**Windows x64 · C / C++ / C# · SDL3 · Vulkan · GPLv3**

[Play](#download-and-play) · [Features](#explore-hellforge) · [Abyssal Creatures](#abyssal-creatures) · [Screenshots](#visual-showcase) · [Build](#building) · [Documentation](docs/README.md) · [Credits](#source-and-credits)

DOOM: HELLFORGE is a personal Windows fork of classic DOOM, built on Tuin-Doom-Enhanced and the DERP / Duct-Tape DOOM engine and renderer. It explores a more atmospheric, physical and reactive world while preserving the recognizable pixel-art identity of the original game.

Explore dynamic lighting, living weather, reactive environments, optional weapons, supernatural encounters, physical bodies and immersive equipment. Play close to the original or configure your own dystopian horror experience through **F4**. Cosmetic effects and gameplay-changing options are separated where practical.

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
- Respect the DOOM community, upstream contributions and original licenses.

## Download and play

1. Build or obtain `DOOM-Hellforge.exe`.
2. Select a compatible Doom, Doom II, Final Doom or Freedoom IWAD. Commercial IWADs are not included.
3. Select the level WAD in **MAP WADS**, and arrange additional WAD/PK3 content in **ADD-ON LOADOUT**.
4. Start the game with **PLAY GAME**. Use **F4** and Find to discover settings; apply changes to save them.

The documented Windows launcher requires Windows x64, a Vulkan-capable driver and .NET Framework 4.5+. Game settings and saves use `%APPDATA%\Local Games\DOOM Hellforge`; launcher data uses `%LOCALAPPDATA%\DOOM-HellforgeLauncher`. For older configuration and launcher details see the [previous detailed README](docs/README-history-2026-12-02.md#download-and-play). The current launcher implementation was not supplied for this revision.

## Explore HELLFORGE

### Lighting, optics and atmosphere

A world lit by celestial sources, windows, emissive materials and artificial fixtures. Global Sun, physical environment lighting, optical exposure, bloom, soft glow and lens flare provide different ways to shape the visual mood. Atmospheric Light Immersion connects lighting to rain, humid air and wet surfaces. Blood Eclipse 2.0 introduces an enhanced fictional corona; living skies include dynamic day/night, local time, storms, stars, Moonlight and optional Mars on supported environments. Dystopian Ambient adds distant architecture and powered infrastructure.

[Lighting and atmosphere guide](docs/features/lighting-atmosphere.md)

![Existing atmospheric screenshot](docs/assets/immersive-skies1.jpg)

### Weapons and combat

Fluid Weapons expands the original weapon presentation. Alternative ammunition includes Slugs and fictional Hellfire (Dragon's Breath); Fluid Plasma provides Ion and Thermal charge profiles. Infernal Particle FX adds optional thermal presentation and environmental impacts. Kinetic Combat Feedback adds configurable camera, body and audio responses without changing damage itself.

The optional Weapon Categories Framework registers **M16, Bolt Rifle, AK47 Assault Rifle, Dual Berettas, UAC Sniper Rifle, Arcwire and Nullpoint**, with configurable availability and acquisition. Original categories and ammunition remain the framework's foundation.

[Weapons and combat guide](docs/features/weapons-combat.md)

<!-- Future screenshots: weapon lineup, Hellfire and energy weapons in docs/assets/. -->

### Abyssal Creatures

Optional supernatural encounters add a new dimension to familiar maps. Night, rain, monster deaths and other encounter conditions can influence their appearance.

| Creature | Rarity | Encounter identity |
|---|---|---|
| DarkLostSoul | Rare | Revenant-linked emergence |
| BloodyLostSoul | Common | Nighttime Mancubus-linked corruption |
| Ghoul | Legendary | Harbinger of the Dead |
| HellRevenant | Legendary | Night portal after Revenant population completion |
| DemonMarine | Rare | Rain-dependent corrupted soldier replacement |

DROPITEMS adds configurable Common, Rare, Unique and Legendary reward policies, with optional visual effects and MK-II identification. Encounter and reward probabilities are not guaranteed spawns or drops.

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

Guarded visibility optimization, persistent lighting cache, bounded simulations and conservative filtering aim to keep complex maps playable without unnecessarily reducing visual quality. Real performance depends on hardware, WAD complexity and enabled effects. Some gameplay extensions are single-player only, and replacement sprites, voxel models or modified actor definitions can limit support. The documented target is classic Doom/Boom-style WADs, not a general GZDoom scripting runtime.

[Performance and compatibility guide](docs/features/performance-compatibility.md)

## Visual showcase

These are existing project screenshots, not a representation of every current feature. New screenshots will replace or supplement them as updated gameplay captures become available.

| Existing atmosphere | Existing lighting |
|---|---|
| ![Sky](docs/assets/immersive-skies2.jpg) | ![Lighting](docs/assets/New-ImmersiveLight1.jpg) |
| ![Cold fog](docs/assets/immersive-weathercoldfog1.jpg) | ![Light fixtures](docs/assets/mmersive-lightingtypes-fluorescent1.jpg) |

[Image directory and screenshot plan](docs/visual-showcase.md)

## Building

The documented Windows build uses Visual Studio 2022 C++ Build Tools, CMake and the Windows SDK. Run `Build-Hellforge.bat` from the repository root. Shader changes may require `Recompile-Shaders.bat`. See [BUILDING.md](BUILDING.md) for requirements, native tests and packaging. The documented output is `dist/DOOM-Hellforge.exe`.

The supplied engine source still identifies itself as `2026.11.15.6`. This README describes source features, not a newly certified binary release.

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
