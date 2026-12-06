#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
build=$(mktemp -d)
trap 'rm -rf "$build"' EXIT
compiler=${CXX:-c++}
"$compiler" -std=c++17 -O2 -Wall -Wextra -Werror hellforge_weapon_wheel_test.cpp -o "$build/wheel"
"$build/wheel"
"$compiler" -std=c++17 -O1 -g -fsanitize=undefined -fno-sanitize-recover=all hellforge_weapon_wheel_test.cpp -o "$build/wheel-ubsan"
"$build/wheel-ubsan"
