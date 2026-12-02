#!/usr/bin/env python3
"""Focused native Smart AI fixture; GCC/Clang on Linux or WSL, no GPU/WAD.
Links the actual p_enemy.c acquisition code and policy, with unrelated engine
functions discarded. --sanitize adds ASan and UBSan. Not a full game build.
"""
import argparse
import os
from pathlib import Path
import shlex
import subprocess
import tempfile


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--sanitize', action='store_true')
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[1]
    engine = root / 'linuxdoom-1.10'
    cc = shlex.split(os.environ.get('CC', 'gcc'))
    with tempfile.TemporaryDirectory(prefix='hellforge-smart-ai-') as tmp:
        output = Path(tmp) / 'smart_ai_test'
        flags = ['-std=gnu11', '-O1', '-g', '-ffunction-sections', '-fdata-sections']
        if args.sanitize:
            flags += ['-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-fno-pie', '-no-pie']
        sources = [root / 'tests' / 'smart_ai_test.c', engine / 'p_maputl.c']
        subprocess.run(cc + flags + ['-I' + str(engine)] + list(map(str, sources)) +
                       ['-Wl,--gc-sections', '-lm', '-o', str(output)], check=True)
        env = os.environ.copy()
        if args.sanitize:
            env.setdefault('ASAN_OPTIONS', 'detect_leaks=1:halt_on_error=1')
            env.setdefault('UBSAN_OPTIONS', 'halt_on_error=1')
        subprocess.run([str(output)], check=True, env=env)


if __name__ == '__main__':
    main()
