# ArcWire / thermal corpse regression checks

From the complete HELLFORGE repository root (or the two supplied source trees), run on Linux/WSL with Python 3, GCC, G++ and GNU ld:

```sh
python3 tests/arcwire_thermal/run_tests.py
```

The runner compiles the real `p_spec.c` and `p_weakpoints.cpp` and links their reachable production functions into a temporary test executable. It does not replace or edit game sources. Engine boundary fixtures supply map animation entries, session flags, SOLID support, burn-status queries and damage receivers. The checks cover grounding eligibility and flags, damage interval and dispatch, and thermal attribution/corpse flag handling. Actor copying is a persistence-layout check, not an actual savegame round trip. SOLID support and fire timers are fixtures, not live-engine simulations.

## Required full-engine acceptance checks

Use the normal local build workflow and test maps containing native animated damaging LAVA and NUKAGE floors, harmless liquid, dry land, a raised SOLID platform and a lift. Use the normal F4 settings. Do not substitute decorative liquids for damaging sectors.

| Case | Expected |
|---|---|
| Default setting off, or Monster Environmental Damage off | Existing ArcWire behavior; no new grounding |
| Enable WCF, ArcWire, environmental damage and Flight Disruption | Only confirmed surviving hits can ground eligible airborne stock Cacodemons and Pain Elementals over actual damaging liquid |
| Miss, non-damaging hit, lethal initial hit, dry land, harmless lava, raised SOLID platform | No flight injury |
| Both species over acid/lava with Advanced Tactics on/off | Natural descent; no upward floating or Cacodemon tactic lift; native attacks still work |
| Grounded actor lands and then walks onto safe floor | Native periodic damage only during liquid contact; injury persists after leaving liquid |
| Moving floor, lift, steps, ledges, doors, monster blocking | Native collision and supporting floor behavior; no teleport down or resumed flight |
| Repeated hits and thermal FX cache expiry | Injury remains once; no additional independent damage timer |
| Ordinary fliers, Lost Souls, Abyssal variants, captured actors | No new injury |
| Save airborne while falling and again while grounded; reload | Flags and gravity state persist |
| Resurrect grounded/thermally killed actors where native resurrection permits | Native flags restored and corpse classification reset |
| Grounded Pain Elemental dies | Existing Lost Soul spawning remains unchanged |
| Fatal direct or periodic Hellfire, Thermal Plasma, oil/incendiary, Imp, Mancubus, Arch-vile, Abyssal burn, lava or ArcWire | No decay or corpse scavengers, including with optional cosmetic FX disabled |
| Kill by bullet while genuinely burning | No decay or scavengers |
| Extinguish a nonfatal burn, wait until it has ended, then kill normally | Ordinary decay and scavenger eligibility; no new thermal flag |
| Fatal Ion, ordinary rocket/bullet, acid | No inappropriate thermal flag; acid follows existing dissolution policy |
| Move ordinary corpse into lava while environmental corpse reactions enabled | Existing decay/emitter invalidation; thermal exclusion remains on moving it away or disabling reaction visuals |
| Previously burned corpse and ordinary neighboring corpse; save/reload and wait beyond cosmetic cache lifetime | Burned corpse stays excluded; ordinary corpse uses existing rules |
| Long-running large map, high corpse count | No new global scan or unbounded cache; existing performance caps intact |
| Network/LAN/demo modes | No new flight mechanic; native thermal-death flag not set by damage boundary |

The complete-engine checks above are a manual acceptance matrix, not executed test results. Test actual save/load, all fire pathways, renderer behavior and local Windows/SOLID build before merging.
