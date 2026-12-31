# Building Silverhand Vehicle Dynamics

Use a clean Linux x86-64 workspace with Git, g++ 15, binutils, Python 3.14, liblua5.4 and Zig 0.13.0. Keep the Zig installation intact with its runtime licence files. Always use fresh output and Jolt object directories. Do not mix objects built with different compilers or options.

```bash
set -eu
export WORK="$(mktemp -d)"
export JOLT="$WORK/Jolt" SDK="$WORK/SDK" ZIG="$(command -v zig)"
export JOBS=2
git clone --filter=blob:none https://github.com/jrouwe/JoltPhysics.git "$JOLT"
git -C "$JOLT" checkout --detach 294d99a680c085d9afcd398a8e38c84854e249eb
git clone https://github.com/WopsS/RED4ext.SDK.git "$SDK"
git -C "$SDK" checkout --detach a8387fdd343564c0d5bf6fe6e0b9d9dc666ba551
mkdir "$WORK/out"
bash gate/player/build.sh "$WORK/out"
python3 -B tests/street_lease.py
bash tests/plant.sh "$WORK/out/plant.so"
archive="$WORK/SilverhandDynamics-0.5.0-beta.1.zip"
python3 -B package.py "$WORK/out" "$archive"
(cd "$WORK" && sha256sum -c SilverhandDynamics-0.5.0-beta.1.zip.sha256)
python3 -B tests/release.py "$archive"
```

The build checks the axle model for five vehicles at four update intervals before linking an x64 Windows DLL. The packager inserts the player record list and file helpers from garage.lua into init.lua, removes private selectors and disables instrumentation. Use the resulting archive. Copying raw source files into the game bypasses that process.

The disarmed Lua suite exercises the exact packaged adapter with synthetic game observations. It covers record changes, unsupported variants, mounting, ownership, focus, damage, stale counters and known conflicts. The release verifier checks the exact beta archive and performs an installation and rollback rehearsal in a temporary folder. It does not launch or modify the game. Neither test substitutes for live checks of vehicle behaviour.

## Beta 1 identity

| File | SHA-256 |
| --- | --- |
| SilverhandDynamics-0.5.0-beta.1.zip | `38a39110099acfff047951e54fc82d57e0e01eb147aabcbd3c6c128421bbed69` |
| SilverhandDynamics.dll | `dfcba2c2126d908acbac67aa98900ef9d30aaa800b7ce74b124e3d2be04c7a15` |
| Packaged init.lua | `63db4b0aa28a4413b7552b8f24460174f3b4a3ecf1aa30a682c64d4d13d5ad3c` |

A different compiler, source change, profile or compression library can change the digest. Investigate any mismatch before installing. For development builds, keep new output separate from the original artifacts and run the functional checks. The final identity check is specific to the unchanged beta.
