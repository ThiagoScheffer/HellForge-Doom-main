# README overhaul — documentation PRD and audit

**Revision:** 2026-12-06 16:13 NZDT (UTC+1300)

## Objective

Replace the accumulated main README with a player-facing introduction and feature summaries; organize current feature navigation without moving historical evidence; preserve upstream credits and the author's supplied personal history; reserve `docs/assets/` for current screenshots.

## Inputs and authority

- Uploaded root `README.md`: working documentation baseline. Remote GitHub `main/README.md` and its raw URL were attempted but inaccessible; parity cannot be verified.
- `platform.zip` and `duct-tape-doom-main.zip`: exclusive source-code evidence; unpacked as `duct-tape-doom-main/platform`, `duct-tape-doom-main/linuxdoom-1.10` and `duct-tape-doom-main/weapons` for path interpretation.
- `docs.zip`: historical PRDs, implementation reports, validation outputs and images. Their original status claims remain scoped to their original snapshots.
- User-provided project history and tool list: author narrative, not an independently verified historical record.

## Evidence levels

**Documented:** present in supplied README or reports. **Source-observed:** inspected registry, declarations, selected implementation/include sites or native lifecycle hooks. **Runtime-verified:** independently executed runtime test (none in this revision). **Hypothesis:** proposed or not verified; do not advertise as established behavior.

## Changes and corrections

| Topic | Evidence and decision |
|---|---|
| HUD | `settings_panel.cpp` exposes Classic/Unified. Earlier Modern HUD descriptions preserved as historical. |
| Weapon categories | `weapons/registry.h` lists seven modules, with ID 3 retired. `p_inter.c`, `p_user.c`, `g_game.c` show acquisition/selection/persistence hooks. |
| Hellfire | Current registry and `p_ammunition.cpp`/`p_hellfire.inc` present; historical PRDs describe thermal behavior. |
| Abyssal and DROPITEMS | Native includes in `p_mobj.c`; map, death, tick and save hooks in `p_setup.c`, `p_inter.c`, `p_tick.c`, `g_game.c`. Variant and rarity descriptions from settings. |
| Patrols and Smart AI | Native includes and call sites in `p_enemy.c`, reset in `p_setup.c`; Smart AI changes gameplay, not exact-equivalence optimization. |
| Visor and equipment | Current F4 controls, `scene.cpp` references and inventory save hook. Full renderer and input behavior not certified. |
| Optics and atmosphere | Current registry plus matching components and PRDs; historical shader validation retained. |
| Organic feeding | Registry explicitly lists dependency on reactive/destructible organic decorations and feeding. Full feeding path not certified. |
| Version | `platform/build_version.h` defines 2026.11.15.6. No release bump. |

## Scope limitations and acceptance

This is an initial documentation integration, not an exhaustive line-by-line source audit. Complete relevant implementation/dependency review is still needed before asserting exact defaults, per-module behavior, full save compatibility or all feature interactions. Parent build files, launcher source and full tests were not supplied. No native build, GPU execution, gameplay tests or benchmark run was performed. Historical report claims are preserved, not re-certified. No source or asset files changed. The main README omits older low-level details in favor of links to the preserved historical snapshot. All existing PRDs and change reports retain paths and bytes.

Acceptance: review the personal narrative, verify current local root links and upstream notices, check F4 labels against the compiled build, replace older screenshots when new captures are available, and review remaining source-only gaps before calling the catalog exhaustive. Newly introduced guide links and image targets are checked against the supplied archives; root-only paths remain subject to local repository verification.

## Suggested commit

`docs: reorganize README and expand feature documentation`

## Link check

Checked 182 relative link occurrences in newly authored content (excluding archived content and inherited index). Unavailable root-only targets: ../../BUILDING.md, BUILDING.md, LICENSE, duct-tape-doom-main/NOTICE.txt, licenses/NOTICE.txt, licenses/THIRD_PARTY.md. These paths were inherited from the previous main README and must be verified locally.
