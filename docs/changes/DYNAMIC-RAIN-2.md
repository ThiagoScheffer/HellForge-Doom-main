# Dynamic Rain 2.0

Blood now accumulates exposure on game tics. Rain discolors exposed pigment before removing the decal permanently. Dry intervals retain prior washout. Corpse pools keep their ownership marker after washing away. Acid, ceiling blood, water prints, and mud prints stay outside blood washout.

Outdoor surfaces soak and dry against the existing baked shelter map. Local puddles use the existing wear records and irregular darkening. Water collects beneath verified broken window sills, eligible ceiling cracks, and descending steps. Drip reserves continue after fresh rain stops. The rain renderer thins distant samples on an aligned grid and reuses the existing lit streaks and impact rings. Corpse pool discovery runs every four tics, and repeated scene builds reuse packed wear records.

| Limit | Performance | Balanced | Immersive |
| --- | ---: | ---: | ---: |
| Animated puddles | 8 | 16 | 24 |
| Animated runoff edges | 4 | 8 | 16 |
| Animated window sources | 4 | 8 | 12 |
| Animated ceiling sources | 4 | 4 | 4 |
| Supplemental pixel blocks per frame | 128 | 256 | 512 |

Map caches hold up to 128 puddles, 128 runoff edges, 64 sill drip sites, and four leaks. A sector gets at most four additional wear records. Runoff uses up to four descending edges per chain and four local upstream links per edge. Rain quality changes presentation budgets. The presets share washout, moisture, and drying rates.

Recognized broken panes and authored pre-broken panes admit water when the opening and wind support it. The existing detector creates cosmetic panes from eligible frames, so openings without a distinguishable pane state are unsupported. Puddles require a solid floor and valid perimeter. Tight recesses, fake floors, edited holes, reversed steps, and obstructed transitions may reject a source. Runoff may land in compatible water. Puddles use highlights from the animated rings and existing darkening. There are no new shaders, textures, reflection passes, persistent raindrop objects, or gameplay water mechanics.

Compilation and runtime validation were intentionally deferred. Verify rain start/stop and washout offscreen, corpse ownership, the F4 controls at each quality level, sill and leak drying, runoff across moving steps, and pause, reload, and level transitions in game.

## Dynamic Rain 2.1

Source review confirmed that 2.0 discovered windows only with **Window Glass**
enabled and required a broken pane for rain input. The renderer had no
equivalent path for indoor wind or dust. Indoor moisture came from windows and
leaks, with no directional coverage through outdoor entrances. Puddles used
the same shader darkening as damp ground. Placement favored baked exposure of
at least 0.60, and size and opacity rose slowly above 0.35 moisture. Runoff
needed 0.55 local wetness before it started, and both stair flow and sill drips
used the same narrow 0.55-unit streaks as ordinary rain.

- Standing water uses an irregular, stable boundary, a restrained cool tint,
  light-dependent sheen and surface waves through existing surface lighting.
  Floor-aligned impact rings expand for up to 0.60 seconds. Residual water
  keeps its sheen while drying.
- Outdoor saturation starts at 0.60 on already rainy maps and uses 15-second
  soak and 150-second dry constants. Puddle formation begins at 0.15 moisture.
  Radii grow from up to six units toward their validated maximum. Outdoor
  candidates request 12 to 28 units with larger requests on broad floors.
  The hard radius cap is 40 units. Unsupported candidates shrink or are rejected.
- Architectural windows remain available with glass off. Enabled intact
  panes block precipitation and airborne particles. Open or broken windows
  and clear outdoor entrances admit ordinary rain, dry wind dust, and Starport
  sand where geometry allows. Signed wet strips cover local receiving floors.
  A second connection receives at most 45% of the first connection's fresh
  input, and requires the first strip to reach it. Portal moisture uses
  eight-second soak and 150-second dry constants. Dry particles supply no water.
- Steps admit runoff above 25% local wetness and use visible streams on
  supported drops of 4 to 40 units. Sills use up to three stable lanes, wider
  falling streaks, a five-second fill and 18-second drain constant. The
  original cumulative blood exposure and corpse ownership are retained.
- **Environmental penetration** is under **F4 > Atmosphere > Weather**.
  Set `DOOM_RAIN_DEBUG=1` before launching to log source, particle and block
  counts once per game second.

Portal storage is capped at 128 with up to two validated connections from
outdoors. The original limits for puddles, stairs, sills, leaks and supplemental
blocks remain in place. The same frame budget additionally caps indoor
atmospheric particles at 16, 32 or 48. Masked barriers, fake floors, closed
doors, excavated or unsupported landings, and turns outside the validated
strip may reject coverage. No new gameplay water, reflections or lighting
rebakes are introduced.

The shader sources `world.frag`, `world/wear.glsl` and
`world/surface_light.glsl` require the normal shader compilation step.
Compilation and manual validation were deferred. Verify directly in game with
glass toggled, moving doors and steps, dry wind with Rain set to Never,
flashlights on puddles, and each quality preset.
