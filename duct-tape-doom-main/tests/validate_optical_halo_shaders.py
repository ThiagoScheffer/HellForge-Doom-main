#!/usr/bin/env python3
"""Compile the two modified shaders in their actual Vulkan GLSL form.
Run: python3 tests/validate_optical_halo_shaders.py
Requires glslangValidator on PATH; spirv-val and spirv-cross are optional.
This is a focused check, not a replacement for the project's normal shader build.
"""
from pathlib import Path
import shutil
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1] / "platform" / "shaders"
compiler = shutil.which("glslangValidator")
validator = shutil.which("spirv-val")
cross = shutil.which("spirv-cross")
if not compiler:
    raise SystemExit("glslangValidator not found on PATH; run the project's normal shader build.")
with tempfile.TemporaryDirectory(prefix="hellforge-optical-") as tmp:
    for name in ("emission.frag", "present.frag"):
        for metal in (False, True):
            for glow in (False, True):
                label = f"{name}-metal{int(metal)}-glow{int(glow)}"
                output = Path(tmp) / (label + ".spv")
                defines = (["-DMETAL=1"] if metal else []) + (["-DOPTICAL_GLOW=1"] if glow else [])
                subprocess.run([compiler, "-V", "-S", "frag", f"-I{root}", *defines,
                                "-o", str(output), str(root / name)], check=True)
                if validator:
                    subprocess.run([validator, str(output)], check=True)
                if metal and cross:
                    subprocess.run([cross, str(output), "--msl", "--output",
                                    str(output.with_suffix(".metal"))], check=True)
                print("PASS", label)
print("SPIR-V compilation complete; validation:", bool(validator), "MSL translation:", bool(cross))
