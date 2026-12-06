#!/usr/bin/env bash
# Standalone focused audio checks. Run from any directory with GCC/Clang.
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
cd "$root/platform"
bin=$(mktemp -d);trap 'rm -rf "$bin"' EXIT
cc=${CC:-gcc};cxx=${CXX:-g++}
# The source fixture uses the real Doom material rules and native ambience units.
map=(../tests/living_acoustics_test.c audio/ambience_map.c audio/ambience.c audio/ambient_synth.c audio/machine_synth.c audio/liquid_synth.c audio/fire_synth.c games/doom/materials.c)
mix=(../tests/living_acoustics_mixer_test.c audio/{made_bank,ambience_voices,resample,ambient_synth,computer_synth,fire_synth,liquid_synth,machine_synth,impact_synth,step_synth,gore_synth,glass_synth,fracture_synth,spark_synth,hidden_synth,flyby_synth}.c)
for mode in optimized ubsan;do
  flags=(-O2);if [[ "$mode" == ubsan ]];then flags=(-O1 -g -fsanitize=undefined -fno-sanitize-recover=all);fi
  echo "Living Acoustics: $mode"
  "$cc" -std=c11 "${flags[@]}" -ffunction-sections -fdata-sections -I../linuxdoom-1.10 -I. "${map[@]}" -Wl,--gc-sections -lm -o "$bin/map"; "$bin/map"
  "$cc" -std=c11 "${flags[@]}" -I. "${mix[@]}" -lm -o "$bin/mix"; "$bin/mix"
  "$cxx" -std=c++17 "${flags[@]}" -I. ../tests/living_acoustics_pcm_test.cpp -o "$bin/pcm"; "$bin/pcm"
done
