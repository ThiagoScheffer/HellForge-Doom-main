# Engine crash register

Keep each original engine log and minidump together in this directory. Append one entry per matching crash ID and link both files. Record the engine version and executable hash when available so the dump can be decoded with the matching executable and symbols. Include the observed failure, the cause, the source change, and the verification result.

## 19152-38340125 · 3 December 2026

| Field | Evidence |
| --- | --- |
| Engine | Windows build `2026.11.15.6` |
| Executable SHA-256 | `ff524530ad9a641951d4331ffc26de3457dd08e6c1bf9e99dc56148e36154cd3` |
| Map | `E2M1`. The log records the first rendered frame before the crash. |
| Exception | `0xC0000005`. The engine tried to read address `0x10` through a null linedef pointer. |
| Original artifacts | [Engine log](last-game-engine-19152-38340125.log) · [Windows minidump](engine-19152-38340125.dmp) |

### Cause

The dump resolves to `P_XYMovement` → `P_TryMove` → `P_PointOnLineSide`. The moving object was a plasma projectile. `P_TryMove` passed a null pointer from its special-line list to `P_PointOnLineSide`.

The engine reproduced the access violation when a Thermal plasma impact triggered another actor move during the projectile’s collision check. Both moves used the same collision state. The nested move could leave the special-line count at `-1`. The outer loop treated that negative value as a remaining entry and indexed before the list. The dump captures the final invalid read. The regression test exercises the nested move that produces it.

### Fix

- Preserve the projectile’s collision state around Thermal impact processing and give the subsequent line scan a fresh visitation mark. [Movement and collision code](../duct-tape-doom-main/linuxdoom-1.10/p_map.c)
- Consume special lines only while the count is positive. This covers successful movement and the monster fallback that activates specials after a blocked move. [Movement code](../duct-tape-doom-main/linuxdoom-1.10/p_map.c) · [Monster movement code](../duct-tape-doom-main/linuxdoom-1.10/p_enemy.c)

### Verification

- The native regression exited with `0xC0000005` before the fix. After the fix, it confirmed that the target completed its nested move and the Thermal projectile continued with its own collision state. [Regression test](../duct-tape-doom-main/tests/fluid_plasma_rules.cpp)
- The fixed Windows Release engine built successfully. The original E2M1 gameplay session was unavailable for replay. Broader Fluid Ammunition and Fluid Plasma save/load checks reported separate assertion failures.
Manually tested - Pass - fixed
