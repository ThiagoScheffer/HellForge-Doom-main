#!/usr/bin/env python3
"""Focused UCAS tests using GCC/Clang on a Linux/WSL toolchain."""
import argparse
import os
from pathlib import Path
import subprocess
import tempfile

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--sanitize', action='store_true')
args = parser.parse_args()
root = Path(__file__).resolve().parents[1]
engine = root / 'linuxdoom-1.10'
common = ['-DNORMALUNIX', '-DLINUX', '-I'+str(engine)]
if args.sanitize:
    common += ['-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-fno-pie', '-no-pie']
cc = os.environ.get('CC', 'gcc')
cxx = os.environ.get('CXX', 'g++')
with tempfile.TemporaryDirectory(prefix='ucas-test-') as temp:
    temp = Path(temp)
    exe = temp / 'affinity'
    subprocess.run([cxx, '-std=c++17', *common, '-ffunction-sections', '-fdata-sections',
                    str(root/'tests/ucas_affinity_test.cpp'), str(engine/'p_weakpoints.cpp'),
                    '-Wl,--gc-sections', '-o', str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
    exe = temp / 'spatial'
    subprocess.run([cc, '-std=gnu11', *common, str(root/'tests/ucas_spatial_test.c'), '-o', str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
    # Compile the translation units that directly include or consume the changes.
    for name in ['p_map.c','p_maputl.c','p_pspr.c','p_user.c','p_inter.c']:
        subprocess.run([cc, '-std=gnu11', '-DNORMALUNIX', '-DLINUX', '-I'+str(engine),
                        '-c', str(engine/name), '-o', str(temp/(name+'.o'))], check=True)
    print('Five native C translation units compiled: PASS')
