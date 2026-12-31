# Silverhand Vehicle Dynamics

An experimental Cyberpunk 2077 driving mod for the Type-66 Hoon, Archer Hella, Mizutani Shion, Rayfield Caliburn and Thorton Mackinaw. Street is the default. A short handbrake tap starts a slide. Ease off the accelerator and centre steering to recover.

[Install, controls and removal](Guide.md) · [Build from source](BUILD.md) · [Contributing](CONTRIBUTING.md) · [MIT licence](LICENSE)

## Before you drive

Use **Cyberpunk 2077 2.51 build 3.0.88.65183**, RED4ext 1.32.0 and Cyber Engine Tweaks 1.39.2. The test environment uses Proton Experimental. The hook addresses and body layout are build-specific. Leave this mod disabled on an unverified game version.

Install only one handling system. Remove [Silverhand Performance Handling](https://www.nexusmods.com/cyberpunk2077/mods/42826) and other vehicle force writers from the test profile. The adapter checks known Cyber Engine Tweaks identifiers. It cannot identify every native writer. Keep a separate profile for older combined releases.

The five exact player records are listed in the guide. Bikes and other variants should use native driving. Neither a custom track, virtual controller nor any other Silverhand mod is required. Physical controller unplugging, Windows outside Proton and compatibility with unrelated handling mods have no validation claim. The autonomous input contract is for supervised experiments.

## How it works

- `gate/player/axles.cpp` computes combined longitudinal and lateral forces for two axles using Jolt engine, transmission, differential and interpolated friction curves. The tire model estimates wheel load and slip. It does not measure each wheel's speed.
- `gate/player/plugin.cpp` samples default keyboard and XInput controls, reads current body motion and temporarily suppresses native driving helpers for the leased vehicle. The native lease expires after 180 ms without renewal.
- `gate/player/init.lua` checks the driver, vehicle record and play state. It queues two horizontal impulses per active update and stops on unsafe transitions. The adapter rejects update intervals over 150 ms. The game continues to simulate the body, terrain contact, gravity, damage and collisions.
- `gate/player/rig.cpp` is a separate experimental wheel solver. No playable beta profile enables it. The model gearbox, wheel animation and dashboard can disagree.

## Project credits

The original work uses the [MIT licence](LICENSE). It builds on [Jolt Physics](https://github.com/jrouwe/JoltPhysics/tree/294d99a680c085d9afcd398a8e38c84854e249eb), [RED4ext.SDK](https://github.com/WopsS/RED4ext.SDK/tree/a8387fdd343564c0d5bf6fe6e0b9d9dc666ba551), the [Let There Be Flight helper interception pattern](https://github.com/jackhumbert/let_there_be_flight/blob/e7264b34547fbedbbc7384f58be306f377a062e4/src/red4ext/Physics/VehiclePhysicsUpdate.cpp) and prior Silverhand Performance Handling work. Retain the accompanying copyright and toolchain notices with redistributed binaries. No game assets or saves are included.
