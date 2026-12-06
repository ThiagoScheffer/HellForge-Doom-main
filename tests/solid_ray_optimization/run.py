#!/usr/bin/env python3
"""Compile actual root geometry with a C++17 GCC/Clang toolchain; no SDL/WAD."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[2]
platform = root / 'duct-tape-doom-main/platform'
with tempfile.TemporaryDirectory(prefix='hf-srq-') as tmp:
    for source in (root/'tests/solid_ray_optimization/test.cpp', root/'tests/solid_ray_optimization/spatial_test.cpp', root/'ray_mesh_tests.cpp', root/'map_world_tests.cpp'):
        exe = Path(tmp)/('test.exe' if os.name=='nt' else 'test')
        subprocess.run([os.environ.get('CXX','g++'),'-std=c++17','-O2','-I'+str(root),'-I'+str(platform),
                        str(source),*(str(root/f) for f in ('map_world.cpp','map_source.cpp','volume.cpp')),
                        '-o',str(exe)],check=True)
        subprocess.run([str(exe)],check=True)
subprocess.run([os.environ.get('PYTHON',sys.executable),str(root/'duct-tape-doom-main/tests/performance_tracer_v3/run.py')],check=True)

if '--benchmark' in sys.argv:
    with tempfile.TemporaryDirectory(prefix='hf-srq-bench-') as tmp:
        exe = Path(tmp)/('benchmark.exe' if os.name=='nt' else 'benchmark')
        subprocess.run([os.environ.get('CXX','g++'),'-std=c++17','-O2','-I'+str(root),'-I'+str(platform),
                        str(root/'tests/solid_ray_optimization/benchmark.cpp'),
                        *(str(root/f) for f in ('map_world.cpp','map_source.cpp','volume.cpp')),
                        '-o',str(exe)],check=True)
        subprocess.run([str(exe)],check=True)
