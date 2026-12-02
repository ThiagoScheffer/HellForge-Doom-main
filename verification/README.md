# Focused verification (not an engine build)

The supplied source archives were used as the baseline. Compile the policy and layout test against the updated local `duct-tape-doom-main` directory, from this extracted package directory (adjust paths for your local GCC/Clang toolchain):

```sh
ROOT=/path/to/HellForge-Doom-main/duct-tape-doom-main
c++ -std=c++17 -O2 -I"$ROOT" -I"$ROOT/linuxdoom-1.10" verification/adaptive_test.cpp -o adaptive_test
./adaptive_test
python verification/wad_audit.py /path/to/uacultra.wad ./adaptive_test
```

The isolated settings test uses the real `settings_panel.cpp` and mocks only unrelated engine services. Its SDL shim is intentionally minimal and must NEVER be added to the normal HELLFORGE build include directories.

```sh
c++ -std=c++17 -Iverification/shim -I"$ROOT" -I"$ROOT/platform" -I"$ROOT/linuxdoom-1.10" verification/settings_test.cpp "$ROOT/platform/settings_panel.cpp" -o settings_test
./settings_test
```

The four C++ translation-unit syntax checks were run with the uploaded native headers and minimal declarations of unavailable SDL3/miniz APIs. This checks C++ syntax, not library ABI, linkage or GPU behavior. `scene.cpp` could not be fully checked because the platform archive omits `audio/ambience_spots.h` and other root assets. Its only change is the declared `latchAdaptiveEmissive()` call after image cache clearing. The actual WAD audit confirms candidate names, not emissive masks or visual results. Existing `z_zone.h` literal-suffix warnings are unchanged. The PowerShell installer could not be executed in this Linux environment; its manifest and file hashes were validated separately.
