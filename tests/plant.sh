#!/bin/bash
# SPDX-License-Identifier: MIT
set -eu
cd "$(dirname "$0")/.."
test "$(git -C "${JOLT:?}" rev-parse HEAD)" = 294d99a680c085d9afcd398a8e38c84854e249eb
g++ -std=c++20 -O2 -shared -fPIC -fvisibility-inlines-hidden -DNDEBUG -DJPH_DISABLE_CUSTOM_ALLOCATOR -ffunction-sections -fdata-sections -Wl,--gc-sections -I"$JOLT" gate/player/{axles,upstream}.cpp tests/plant.cpp -o "${1:?output.so}"
python3 -B - "$1" <<'PY'
import ctypes as c, sys
from pathlib import Path
lib=c.CDLL(str(Path(sys.argv[1]).resolve()))
lib.svd_new.restype=c.c_void_p
lib.svd_step.argtypes=[c.c_void_p]+[c.c_float]*7+[c.c_int,c.POINTER(c.c_float)]
lib.svd_delete.argtypes=[c.c_void_p]
assert not lib.svd_new(3)
def step(mode,speed,steer,gas,brake,hand):
    m=lib.svd_new(mode)
    assert m
    r=(c.c_float*3)()
    try:
        assert lib.svd_step(m,speed,0,0,.02,steer,gas,brake,hand,r)
        return tuple(r)
    finally:lib.svd_delete(m)
for state in [(10,0,1,0,0),(12,1,0,0,1),(37,1,1,0,0),(-3,.6,0,1,0)]:
    assert len({step(k,*state) for k in range(3)})==1
turn=[step(k,12,1,0,0,0)[2] for k in range(3)]
print('first yaw moment / mass',turn)
assert 0<turn[0]<turn[1]<turn[2]
PY
