# Windows helpers

From the repository root, double-click `Build-Hellforge.bat` to build the engine
and launcher, or `Recompile-Shaders.bat` to regenerate the embedded Vulkan/Metal
shader header. The shader batch requires glslangValidator and SPIRV-Cross;
the regular build uses the existing header. See [BUILDING.md](../BUILDING.md)
for prerequisites, combined builds, launcher-only builds and logs.

## E1M8 lag capture

Close the game, then double-click **Trace-E1M8-Lag.cmd**. It uses
`dist/DOOM-Hellforge.exe` to select the matching engine, normal bundled resources
and your existing graphics settings. It starts original DOOM.WAD on E1M8; F3
can load your existing E1M8 save instead. No external add-ons are selected.

Reproduce the lowering-platform slowdown, watch it for roughly ten seconds,
then quit normally. Send the ZIP printed by the script under
`build/lag-capture/<UTC timestamp>-UTC.zip`.

The ZIP contains separate gameplay/sound and renderer/geometry timing logs,
the starting graphics settings and build/resource hashes. No WAD or save is
included. Existing saves remain in the normal game profile. Loading/saving
and applying F4 changes behave normally during this run.

The switches are `-profilespikes -profilegamesteps`; this uses existing
diagnostics without GPU fencing or gameplay changes. Logging adds overhead,
so use the capture to locate the stall, rather than as a benchmark. Normal
launcher launches do not enable these switches. The diagnostic log is separate
from the launcher's `last-game.log`.

Optional PowerShell usage:

```powershell
.\tools\Trace-E1M8-Lag.ps1 -Iwad 'C:\Games\DOOM.WAD'
.\tools\Trace-E1M8-Lag.ps1 -ValidateOnly
```

`-ValidateOnly` checks the launcher interface, IWAD and graphics profile without
starting the game, extracting resources or changing settings.

## Dystopian architectural artwork

The offline generator uses Python with NumPy and Pillow. Its source meshes are
in `dystopian_models.py`. Run the following from the repository root to update
the embedded atlases, shader metadata, contact sheet and manifest.

```powershell
$zone = [TimeZoneInfo]::FindSystemTimeZoneById('New Zealand Standard Time')
$stamp = [TimeZoneInfo]::ConvertTime([DateTimeOffset]::UtcNow, $zone).ToString('yyyy-MM-ddTHH:mm:sszzz')
python tools/generate_dystopian_art.py --timestamp $stamp
python tools/tests/test_dystopian_art.py
Build-Hellforge.bat -RecompileShaders
```

Edit the mesh and the profile pools together when adding a family. Review the
contact sheet and capture new gameplay frames if silhouette, scale, lighting or
ground anchors change. The generator's dependencies are only needed when the
artwork changes. See the [implementation report](../docs/changes/Dystopian-Ambient-2.0.md).
