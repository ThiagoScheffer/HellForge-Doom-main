#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d); trap 'rm -rf "$work"' EXIT HUP INT TERM
cc=${CC:-cc}
"$cc" -std=gnu11 -O2 -Ilinuxdoom-1.10 -Iplatform tests/abyssal_modules_test.c -lm -o "$work/native"
"$work/native"
"$cc" -std=gnu11 -O1 -g -fsanitize=undefined -fno-sanitize-recover=all -Ilinuxdoom-1.10 -Iplatform tests/abyssal_modules_test.c -lm -o "$work/ubsan"
"$work/ubsan"
${CXX:-c++} -std=c++17 -O2 tests/abyssal_presentation_test.cpp -o "$work/presentation"
"$work/presentation"
python3 tests/abyssal_assets_test.py
