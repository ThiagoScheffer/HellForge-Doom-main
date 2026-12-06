#!/usr/bin/env sh
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT HUP INT TERM
for flags in '-O2' '-O1 -g -fsanitize=undefined -fno-sanitize-recover=all'; do
  ${CC:-cc} -std=gnu11 $flags tests/map_checkpoint_test.c -o "$work/checkpoint"
  "$work/checkpoint"
  ${CXX:-c++} -std=c++17 $flags tests/abyssal_module_emission_test.cpp -o "$work/emission"
  "$work/emission"
  ${CC:-cc} -std=gnu11 $flags -DDOOM_NATIVE -Ilinuxdoom-1.10 -Iplatform tests/abyssal_modules_test.c -lm -o "$work/modules"
  "$work/modules"
done
${CC:-cc} -std=gnu11 -fsyntax-only -Ilinuxdoom-1.10 -Iplatform -DDOOM_NATIVE linuxdoom-1.10/g_game.c linuxdoom-1.10/p_inter.c linuxdoom-1.10/p_mobj.c
