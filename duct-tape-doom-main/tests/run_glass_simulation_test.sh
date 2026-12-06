#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
for mode in optimized ubsan; do
  flags=(-O2); if [[ $mode == ubsan ]]; then flags=(-O1 -fsanitize=undefined -fno-sanitize-recover=all); fi
  "${CXX:-g++}" -std=c++17 "${flags[@]}" tests/glass_simulation_test.cpp -o "$tmp/core"; "$tmp/core"
  "${CC:-gcc}" -std=gnu11 "${flags[@]}" tests/glass_synthesis_test.c platform/audio/fracture_synth.c platform/audio/glass_synth.c -lm -o "$tmp/audio"; "$tmp/audio"
done
