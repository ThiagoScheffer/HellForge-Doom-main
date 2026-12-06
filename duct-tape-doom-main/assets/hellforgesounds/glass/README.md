# HELLFORGE glass sound palette

Place licensed or original OGG Vorbis recordings here, using the exact names below. Variants `01` through `06` are supported per profile. No recordings are distributed in this patch.

| Prefix | Event |
|---|---|
| GlassImpact | Puncture |
| GlassCrack | Progressive cracking |
| GlassShatter | Pane break |
| GlassFracture | Fracture |
| GlassFractureBig | Large fracture |
| GlassExplosion | Catastrophic break |
| GlassMelt | Thermal impact |
| GlassDebris | Debris settling |

Example: `GlassMelt-01.ogg`. Mono/stereo, 4–192 kHz input, 0.01–10 seconds, maximum 8 MiB compressed. Startup conversion uses the existing 22,050 Hz mono 8-bit glass bank. Missing/invalid recordings use synthesis. Run `python tools/pack_glass_sounds.py` from this source subtree before compiling; the generated `platform/glass_sounds_data.inc` is compiled into the game. No loose assets are needed at runtime. The parent launcher/build scripts are not in this source snapshot: integrate this generation command before native compilation in the full repository. Retain credits/licenses for any recordings added.
