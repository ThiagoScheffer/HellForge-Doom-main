# Abyssal Creatures and rarity rewards

[Documentation index](../README.md) · [Project README](../../README.md)

**Evidence:** current uploaded source observations and historical implementation reports. Source inspection is not runtime verification.

Optional supernatural encounters extend the classic bestiary. The native registry exposes these variants and a separate DROPITEMS reward system. Encounter controls may apply on the next map; visual controls can be independent. These are not guaranteed spawns.

| Creature | Rarity | Encounter concept |
|---|---|---|
| DarkLostSoul | Rare | Revenant death emergence |
| BloodyLostSoul | Common | Nighttime Mancubus death emergence |
| Ghoul | Legendary | Special supernatural encounter |
| HellRevenant | Legendary | Night portal after the effective Revenant population is defeated |
| DemonMarine | Rare | Rain-dependent replacement of eligible original Shotgun Guys |

These descriptions follow the current settings registry; detailed probabilities, eligibility, health tuning and compatibility should be checked against the current native rules. Historical PRDs may retain earlier balance values. Native death, tick, map initialization and save/load integration are visible in the supplied source.

## DROPITEMS

The optional reward policy replaces variant-specific drops. The settings describe Common (small ammunition or Berserk), Rare (Soul Sphere), Unique (Soul Sphere and Invisibility) and Legendary (Megasphere or Invulnerability) rewards. Probabilities and weighting are configurable; non-commercial WADs have compatibility filtering. Player attribution is the default policy described by the registry; monster-infighting rewards are separately configurable. Temporary light, particles and MK-II identification are optional presentation features. Rarity categories are reward policies, not guarantees of item acquisition.

## Source inspection

`linuxdoom-1.10/p_abyssal.inc`, `p_abyssal_bloody.inc`, `p_abyssal_ghoul.inc`, `p_abyssal_harbingers.inc`, `p_dropitems.inc`, `p_dropitems_policy.h`, `p_mobj.c`, `p_enemy.c`, `p_inter.c`, `p_setup.c`, `p_tick.c`, `g_game.c`; `platform/abyssal_environment.h`, `abyssal_health_balance.h`, `dropitems_visuals.h`, `settings_panel.cpp`. Integration call sites checked; full encounter reproduction, artwork and save compatibility not independently tested.

## Implementation reports and further reading

- [Abyssal Creatures 1.0](../PRD_Abyssal_Creatures_1.0.md)
- [Abyssal Creatures 1.1 Ghoul](../PRD_Abyssal_Creatures_1.1_Ghoul.md)
- [Abyssal Creatures 1.2 BloodyLostSoul](../PRD_Abyssal_Creatures_1.2_BloodyLostSoul.md)
- [Abyssal Creatures 1.3 Harbingers](../PRD_Abyssal_Creatures_1.3_Harbingers.md)
- [DROPITEMS 1.0](../PRD_DROPITEMS_1.0.md)

[Previous detailed README](../README-history-2026-12-02.md) — historical feature catalog, benchmarks, and limitations.
