#!/usr/bin/env python3
"""Run native regression harness using GCC/G++ and GNU linker (Linux/WSL)."""
import os
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
src = root / 'linuxdoom-1.10'
cc, cxx = os.getenv('CC', 'gcc'), os.getenv('CXX', 'g++')
with tempfile.TemporaryDirectory(prefix='hf-arcwire-thermal-') as temp:
    temp = Path(temp)
    objects = []
    for file, compiler, standard in [(src/'p_spec.c', cc, 'gnu11'),
                                      (src/'p_weakpoints.cpp', cxx, 'c++17'),
                                      (Path(__file__).with_name('test_native.c'), cc, 'gnu11')]:
        obj = temp / (file.stem + '.o')
        subprocess.run([compiler, '-std='+standard, '-I'+str(src), '-O1', '-ffunction-sections',
                        '-fdata-sections', '-c', str(file), '-o', str(obj)], check=True)
        objects.append(str(obj))
    exe = temp/'test_native'
    subprocess.run([cxx, '-Wl,--gc-sections', *objects, '-o', str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
