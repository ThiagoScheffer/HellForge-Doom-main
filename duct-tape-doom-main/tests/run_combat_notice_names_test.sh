#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d); trap 'rm -rf "$work"' EXIT HUP INT TERM
cxx=${CXX:-c++}
"$cxx" -std=c++17 -O2 -ffunction-sections -fdata-sections -Wl,--gc-sections tests/combat_notice_names_test.cpp -o "$work/native"
"$work/native"
"$cxx" -std=c++17 -O1 -g -fsanitize=undefined -fno-sanitize-recover=all -ffunction-sections -fdata-sections -Wl,--gc-sections tests/combat_notice_names_test.cpp -o "$work/ubsan"
"$work/ubsan"
