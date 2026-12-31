#!/bin/bash
# SPDX-License-Identifier: MIT
set -eu
cd "$(dirname "$0")/.."
out=$(realpath "${1:?build directory}")
shift
g++ -O2 -std=c++20 -DNDEBUG -DJPH_DISABLE_CUSTOM_ALLOCATOR -ffunction-sections -fdata-sections \
    -I"${JOLT:?pinned Jolt checkout}" gate/player/{axles,upstream}.cpp tests/replay.cpp \
    -Wl,--gc-sections -o "$out/replay"
"$out/replay" "$@"
