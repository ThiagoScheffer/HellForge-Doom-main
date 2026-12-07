#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
ogg=assets/hellforgesounds/glass/GlassImpact-01.ogg
# Independent decoder fixture for this exact supplied recording.
ffmpeg -v error -i "$ogg" -f f32le -acodec pcm_f32le -ar 44100 -ac 1 "$tmp/decoded.raw"
for mode in optimized ubsan; do
  flags=(-O2); if [[ $mode == ubsan ]]; then flags=(-O1 -fsanitize=undefined -fno-sanitize-recover=all); fi
  objs=()
  for name in made_bank impact_synth spark_synth glass_synth fracture_synth step_synth flyby_synth gore_synth ambient_synth machine_synth liquid_synth fire_synth hidden_synth computer_synth; do
    "${CC:-gcc}" -std=gnu11 "${flags[@]}" -c "platform/audio/$name.c" -o "$tmp/$name.o"
    objs+=("$tmp/$name.o")
  done
  "${CXX:-g++}" -std=c++17 "${flags[@]}" tests/glass_palette_test.cpp "${objs[@]}" -lm -o "$tmp/test"
  "$tmp/test" "$ogg" "$tmp/decoded.raw"
done
