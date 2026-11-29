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
