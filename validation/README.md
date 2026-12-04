# Validation scope

- `shader_compile.log`: final shader compilation matrix, using Mesa llvmpipe OpenGL 4.5. Vulkan descriptor-set qualifiers are removed for the desktop GLSL check; METAL branches are exercised as GLSL, not translated MSL.
- `material_execution.log`: actual shared material GLSL executed in a small offscreen float framebuffer with synthetic inputs, including inactive behavior, material presets, waterfall direction, distance/footprint filtering and 240 bounded grazing/large-coordinate cases. This is not a gameplay render or a full-frame regression.
- `classification.log`: g++ C++17 compilation of the actual classification helper against stubbed engine lookups, plus exhaustive float32 packing tests. It is not a native application build.

To repeat from a Linux environment with Mesa EGL/OpenGL and g++:

```
HF_BASELINE_PLATFORM=/path/to/platform python validation/check_glsl.py
HF_BASELINE_PLATFORM=/path/to/platform python validation/test_liquid_model.py
python validation/test_classification.py
```

Use a complete copy of the supplied platform source as `HF_BASELINE_PLATFORM`; the overlay directory contains only changed files. The actual application, MSVC, Vulkan SPIR-V and Metal shader generation, full-frame Off-state comparisons, WAD-specific visual acceptance and GPU timings remain pending.
