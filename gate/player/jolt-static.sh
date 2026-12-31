#!/bin/bash
# SPDX-License-Identifier: MIT
# Pinned static x64 archive for the optional private vehicle rig.
set -euo pipefail
root=$(realpath "${JOLT:?}"); out=$(realpath "${1:?build directory}")
test "$(git -C "$root" rev-parse HEAD)" = 294d99a680c085d9afcd398a8e38c84854e249eb
cmp "$root/LICENSE" "$(dirname "$0")/Jolt-LICENSE.txt"
mkdir -p "$out/obj"
export root out ZIG
cd "$root"
git ls-files 'Jolt/*.cpp' | grep -vE '/Compute/|/ObjectStream/(ObjectStream|TypeDeclarations)' | xargs -P "${JOBS:-10}" -n1 bash -ec '
    file="$out/obj/${1//\//_}.o"
    if ! test -s "$file";then
        "$ZIG" c++ -target x86_64-windows-gnu -O2 -g0 -std=c++20 -DNDEBUG -DJPH_DISABLE_CUSTOM_ALLOCATOR -ffunction-sections -fdata-sections -fno-rtti -I"$root" -c "$1" -o "$file"
    fi
' _
"$ZIG" ar rcs "$out/Jolt.a" "$out"/obj/*.o
