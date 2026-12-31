#!/bin/bash
# SPDX-License-Identifier: MIT
# Compile with exactly the Jolt library's native CMake flags.
set -euo pipefail
cd "$(dirname "$0")/.."
build=${JOLT_BUILD:?native Jolt CMake build}
out=${1:?existing output directory}
test "$(git -C "${JOLT:?}" rev-parse HEAD)" = 294d99a680c085d9afcd398a8e38c84854e249eb
flags="$build/CMakeFiles/Jolt.dir/flags.make"
read -ra args <<< "$(sed -nE 's/^CXX_(DEFINES|FLAGS) = //p' "$flags" | tr '\n' ' ')"
g++ "${args[@]}" -I"$JOLT" -c gate/player/rig.cpp -o "$out/rig.o"
for test in rig_check wheel_replay;do
    g++ "${args[@]}" "$out/rig.o" "tests/$test.cpp" "$build/libJolt.a" -o "$out/$test"
done
"$out/rig_check"
