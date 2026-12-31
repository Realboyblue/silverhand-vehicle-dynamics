# Silverhand Vehicle Dynamics

[Download Beta 1 on Nexus Mods](https://www.nexusmods.com/cyberpunk2077/mods/43006) · [GitHub release and checksums](https://github.com/Realboyblue/silverhand-vehicle-dynamics/releases/tag/v0.5.0-beta.1) · [Watch the Hoon comparison with game sound](https://github.com/Realboyblue/silverhand-vehicle-dynamics/releases/download/v0.5.0-beta.1/Silverhand-Vehicle-Dynamics-0.5.0-beta.1-Hoon.mp4)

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

## Beta 1 observations

The automated comparison shows one valid pair per task. Both cars used the same keyboard sequence or gate controller. The Street Hoon reached 100 km/h sooner from a rolling start, but its measured 80 to 5 km/h braking distance was 2.8% longer. Traffic and frame timing varied.

On a separate 5.3 km city run Street suspended twice, once at speed. Both interruptions overlapped a saving indicator. Leave space to coast. A virtual Xbox pad passed progressive partial-pedal tests, but one abrupt first accelerator press was missed. Connect before launch. Physical pads remain unverified.

## Compatibility

| Project | Purpose | Compatibility |
| --- | --- | --- |
| [Who's Driving?](https://www.nexusmods.com/cyberpunk2077/mods/42823) | Driver appearance and seating | Optional. Use one camera and seat replacement. |
| [Johnny Personality](https://www.nexusmods.com/cyberpunk2077/mods/42825) | Trip dialogue | Optional. Works with native AutoDrive. |
| [Performance Handling](https://www.nexusmods.com/cyberpunk2077/mods/42826) | Assists native handling | Choose this or Vehicle Dynamics. |
| [Vehicle Dynamics](https://www.nexusmods.com/cyberpunk2077/mods/43006) · [source](https://github.com/Realboyblue/silverhand-vehicle-dynamics) | Jolt hybrid beta for five player cars | For manual driving. Remove Performance Handling and other force writers first. |
| [Autonomous Driver](https://www.nexusmods.com/cyberpunk2077/mods/42838) | Experimental Linux/Proton route planning and control | Start with stock handling. Performance Handling is optional. Keep the public driver separate from Vehicle Dynamics. Only a private pair has been tested. |
| Night City Proving Grounds | Standalone driving and test course | In development for stock driving. No Silverhand controller required. |
| [Original Johnny Takes the Wheel](https://www.nexusmods.com/cyberpunk2077/mods/42418) | Legacy combined release | Keep it in a separate profile. |
| Night City Traffic Intelligence | Ambient traffic research | Deferred. No dependency. |

### Upgrading from the legacy release

Park, exit the game and stop the old host. Back up the current profile. Follow the removal guide for the exact legacy version before installing individual components. Keep the original archive for rollback. Avoid deleting shared framework folders.

When reporting a compatibility problem, include game and mod versions, vehicle, input device, enabled components and the steps that reproduce it. Keep saves and personal paths out of public reports.
