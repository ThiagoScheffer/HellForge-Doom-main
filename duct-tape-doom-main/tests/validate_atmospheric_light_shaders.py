#!/usr/bin/env python3
"""Compile affected shader variants with the native Vulkan GLSL toolchain.
Requires glslangValidator; spirv-val and spirv-cross are optional.
Run from the repository root before the normal engine shader regeneration.
"""
from pathlib import Path
import shutil
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1] / 'platform' / 'shaders'
compiler = shutil.which('glslangValidator')
validator = shutil.which('spirv-val')
cross = shutil.which('spirv-cross')
if not compiler:
    raise SystemExit('glslangValidator not found; native shader compilation not performed.')
variants = {'world.frag': [(), ('OPAQUE',), ('CUTOUT',), ('COVERAGE',), ('OVERLAY',)],
            'sky.frag': [(), ('SURFACE',)], 'glass.frag': [()], 'mist.frag': [()],
            'world.vert': [(), ('REFLECT',)],
            'emission.frag': [(), ('OPTICAL_GLOW',)], 'present.frag': [(), ('OPTICAL_GLOW',)]}
with tempfile.TemporaryDirectory(prefix='hellforge-atmosphere-') as tmp:
    for name, options in variants.items():
        for metal in [(), ('METAL',)]:
            for option in options:
                defines = metal + option
                label = '-'.join((name, *defines))
                output = Path(tmp) / (label + '.spv')
                subprocess.run([compiler, '-V', '-S', Path(name).suffix[1:], f'-I{root}',
                                *[f'-D{d}=1' for d in defines], '-o', str(output), str(root / name)], check=True)
                if validator:
                    subprocess.run([validator, str(output)], check=True)
                if metal and cross:
                    subprocess.run([cross, str(output), '--msl', '--output', str(output.with_suffix('.metal'))], check=True)
                print('PASS', label)
print('SPIR-V compilation complete; validation:', bool(validator), 'MSL translation:', bool(cross))
