# Fatal Headshot Reactions 1.0

F4 → Combat → Deaths exposes **Fatal Headshot Effects**. **Off** is the default.
**Natural** uses a short, restrained spray. **Horror** allows more droplets,
larger deposits and longer dripping. The graphics config key is
`fatal_headshot_effects` with values `0`, `1`, and `2`.

A verified anatomical `WP_HEAD` bullet or shotgun pellet must take the target
from living to dead. The exact damage invocation carries the copied event past
death cleanup. The existing death director uses the head-fall ragdoll when the
current art and corpse state support it. The existing spray sampler follows the
solved head using the ragdoll's mirrored world transform. The droplets use
the existing bounded giblet geometry sweep. Floor, wall and ceiling marks
share the native blood renderer and palette. A ceiling drip starts after
its parent mark lands and stops if the mark is evicted or the ceiling becomes
invalid. It follows the current ceiling height while the surface is supported.

The feature requires accelerated single-player play and Ragdoll deaths. Blood
and Blood spray are independent controls. Enhanced wall blood gates the new
wall deposits. The visible sprite must supply a verified head region. In a
configuration where no eligible locator runs, the game uses its ordinary death
presentation. Body hits, face/eye/brain classifications, blast damage, native
gibs, unsupported or voxel bodies and periodic damage use their existing paths.

| Resource | Natural | Horror | Shared limit |
| --- | ---: | ---: | ---: |
| Head spray duration | 14 tics | 24 tics | 16 active emitters |
| Head drops per event | 18 | 36 | 12 new head drops per tic |
| Wall and flat marks per event | 3 / 5 | 5 / 8 | Existing decal capacities |
| Ceiling drops per source | 2 | 4 | 24 sources, 3 new drops per tic |
| Ceiling source lifetime after impact | 4 seconds | 7 seconds | Existing 768 ordinary blood drops |

Transient state uses game tics and is cleared on the relevant renderer, level
and actor lifecycle hooks. Turning the feature off cancels pending emission and
dripping. Existing marks use their ordinary lifetime. No transient state enters
game saves.

## Windows playtest

1. In accelerated Doom II, use F4 Find to enable **Ragdoll deaths**, **Critical
   parts** for humanoids, **Blood**, **Blood spray and trails**, and
   **Fatal Headshot Effects → Horror**. Use mouselook to place a lethal pistol or
   shotgun hit on the visible head of a Zombieman.
2. Repeat beside a wall and beneath a low solid ceiling. Watch the moving head
   during the fall, then check walls, floor and ceiling. Some ceiling marks
   should drip briefly. Repeat outdoors under sky and under a high ceiling.
3. Compare Natural and Off with the same setup. Try a torso kill and a rocket
   kill. Toggle Off during the effect and restart the map while drips are active.

## Validation

The Windows Release engine and focused native targets built from vendored
dependencies. Six CTest cases passed, including F4 navigation, wound placement,
weakpoint rules, environmental corpse contact and the new fatal-headshot
fixture. The fixture compares health, kills, momentum, native death state and
gameplay RNG across all three modes. It also covers nested damage, mixed
pellets, mirrored head sampling, emitter lifetime and budgets, wall and sky
support, and drip admission, timing, moving ceilings and expiry.

The existing Gore M2.1, G1 and G1 solid-world smoke cases passed separately.
A Vulkan run with the local Doom II IWAD fired a real pistol hitscan at a stock
Zombieman. Captured frames were inspected in both an ordinary room and a room
with a 68-unit ceiling. They show collapse, airborne blood and supported floor
and ceiling marks. Drip timing was verified in the native fixture. Multiplayer,
demo playback and the full manual hazard and reload matrix were outside this run.
