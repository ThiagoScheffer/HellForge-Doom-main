#!/usr/bin/env bash
# Standalone focused Linux/GCC or Clang test. No game, IWAD or GPU required.
set -euo pipefail
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cc=${CC:-gcc}; cxx=${CXX:-g++}
flags=(-O2 -DNORMALUNIX -ffunction-sections -fdata-sections -Ilinuxdoom-1.10 -Iplatform)
extra=()
if [[ "${SANITIZE:-0}" == 1 ]]; then extra=(-fsanitize=undefined -fno-sanitize-recover=all); fi
for f in p_user d_items; do "$cc" -std=gnu11 "${flags[@]}" "${extra[@]}" -c "linuxdoom-1.10/$f.c" -o "$tmp/$f.o"; done
for f in p_ammunition p_weakpoints; do "$cxx" -std=c++17 "${flags[@]}" "${extra[@]}" -c "linuxdoom-1.10/$f.cpp" -o "$tmp/$f.o"; done
"$cxx" -std=c++17 "${flags[@]}" "${extra[@]}" -Wl,--gc-sections tests/srsg_native_test.cpp "$tmp"/*.o -o "$tmp/srsg_native_test"
"$tmp/srsg_native_test"
