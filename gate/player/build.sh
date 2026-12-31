#!/bin/bash
set -eu
cd "$(dirname "$0")/../.."
out=$(realpath "${1:?existing private build directory}")
sdk=${SDK:?RED4ext.SDK checkout}
jolt=${JOLT:?JoltPhysics checkout}
test "$(git -C "$jolt" rev-parse HEAD)" = 294d99a680c085d9afcd398a8e38c84854e249eb
cmp "$jolt/LICENSE" gate/player/Jolt-LICENSE.txt
core=(-O2 -std=c++20 -DNDEBUG -DJPH_DISABLE_CUSTOM_ALLOCATOR -ffunction-sections -fdata-sections -I"$jolt" gate/player/axles.cpp gate/player/upstream.cpp)
g++ "${core[@]}" gate/player/check.cpp -Wl,--gc-sections -o "$out/check"
"$out/check"
mkdir -p "$out/inc/RED4ext"
ln -sfn "$sdk/include/RED4ext/RTTI" "$out/inc/RED4ext/rtti"
echo '#include <windows.h>' > "$out/inc/Windows.h"
archive="${JOLT_ARCHIVE:-$out/Jolt.a}"
if ! test -f "$archive";then bash gate/player/jolt-static.sh "$out";fi
"${ZIG:?zig executable}" c++ -target x86_64-windows-gnu -g0 -s -std=c++20 -fms-extensions \
  -DInterlockedExchange8=_InterlockedExchange8 -Wno-inconsistent-missing-override \
  "${core[@]:0:${#core[@]}-1}" -Wl,--gc-sections -shared -I"$out/inc" -isystem "$sdk/include" gate/player/plugin.cpp gate/player/rig.cpp "$archive" -o "$out/SilverhandDynamics.dll"
cp gate/LICENSE gate/player/*-LICENSE.* "$out/"
cp "$sdk/LICENSE.md" "$out/RED4ext.SDK-LICENSE.md"
python3 -B gate/player/reproducible.py "$out/SilverhandDynamics.dll"
objdump -p "$out/SilverhandDynamics.dll" | grep -E 'DLL Name| (Main|Query|Supports)$'
# Retain the exact runtime notices from the Zig distribution used for linking.
toolchain=$(dirname "$(realpath "$(command -v "$ZIG")")")
mkdir -p "$out/notices"
cp "$toolchain/LICENSE" "$out/notices/Zig.txt"
cp "$toolchain/lib/libc/mingw/COPYING" "$out/notices/MinGW-w64.txt"
for name in libcxx libcxxabi libunwind;do
    cp "$toolchain/lib/$name/LICENSE.TXT" "$out/notices/$name.txt"
done
