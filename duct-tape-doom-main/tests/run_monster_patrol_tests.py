#!/usr/bin/env python3
"""Standalone native patrol regression fixture (GCC/Clang on Linux or WSL).

No WAD, SDL3, GPU or root CMake configuration needed. --sanitize enables
AddressSanitizer/UndefinedBehaviorSanitizer. This is not a full game build.
"""
import argparse
import os
from pathlib import Path
import shlex
import subprocess
import tempfile


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sanitize", action="store_true")
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[1]
    engine = root / "linuxdoom-1.10"
    cc = shlex.split(os.environ.get("CC", "gcc"))
    with tempfile.TemporaryDirectory(prefix="hellforge-patrol-") as tmp:
        output = Path(tmp) / "monster_patrol_test"
        flags = ["-std=gnu11", "-O1", "-g", "-ffunction-sections", "-fdata-sections"]
        if args.sanitize:
            flags += ["-fsanitize=address,undefined", "-fno-omit-frame-pointer", "-fno-pie", "-no-pie"]
        sources = [root / "tests" / "monster_patrol_test.c"] + [
            engine / (name + ".c") for name in ("p_fluid", "p_map", "p_maputl", "m_fixed")
        ]
        subprocess.run(cc + flags + ["-I" + str(engine)] + list(map(str, sources)) +
                       ["-Wl,--gc-sections", "-lm", "-o", str(output)], check=True)
        env = os.environ.copy()
        if args.sanitize:
            env.setdefault("UBSAN_OPTIONS", "halt_on_error=1")
            env.setdefault("ASAN_OPTIONS", "detect_leaks=1:halt_on_error=1")
        subprocess.run([str(output)], check=True, env=env)


if __name__ == "__main__":
    main()
