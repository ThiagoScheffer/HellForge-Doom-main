#!/usr/bin/env python3
"""Compile and run the engine's actual firing-policy include with mock blockmap.
Usage: python tests/monster_firing_coordination_test.py [--sanitize]
Requires GCC/Clang-compatible CC and the standard C library; no IWAD/SDL.
"""
import argparse
import os
from pathlib import Path
import shlex
import re
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--sanitize', action='store_true')
args = parser.parse_args()
with tempfile.TemporaryDirectory(prefix='hellforge-mfire-') as temp:
    exe = Path(temp) / ('mfire.exe' if os.name == 'nt' else 'mfire')
    # Execute the actual native action bodies, not hand-written replicas.
    source = (root/'linuxdoom-1.10/p_enemy.c').read_text()
    names = ['A_PosAttack','A_SPosAttack','A_CPosAttack','A_BspiAttack','A_TroopAttack',
             'A_HeadAttack','A_CyberAttack','A_BruisAttack','A_SkelMissile','A_FatAttack1','A_FatAttack2','A_FatAttack3']
    native = [re.search(r'^#define FATSPREAD .*$', source, re.M).group(0)]
    for name in names:
        start = re.search(r'^void '+name+r' *\(', source, re.M).start()
        stop = source.index('\n}', start)+2
        native.append(source[start:stop])
    (Path(temp)/'monster_firing_native_actions.inc').write_text('\n\n'.join(native))
    cc = shlex.split(os.environ.get('CC', 'cc'))
    flags = ['-std=gnu11', '-O2', '-g', '-DNORMALUNIX', '-I'+str(root/'linuxdoom-1.10'), '-I'+str(root/'platform'),'-I'+temp]
    if args.sanitize:
        flags += ['-O1','-fsanitize=address,undefined','-fno-omit-frame-pointer','-fno-sanitize-recover=all']
    subprocess.run(cc+flags+[str(root/'tests/monster_firing_coordination_test.c'),str(root/'linuxdoom-1.10/tables.c'),'-lm','-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
