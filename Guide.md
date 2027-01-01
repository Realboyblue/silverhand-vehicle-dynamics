# Silverhand Vehicle Dynamics 0.5.0 beta 2

Street is the default. The hybrid replaces the driving forces for five exact player-car records. Cyberpunk handles the body, contact, suspension, gravity, collisions and damage.

Use a separate game profile. The native hooks target **Cyberpunk 2077 2.51 build 3.0.88.65183**. The tested setup uses RED4ext 1.32.0, Cyber Engine Tweaks 1.39.2 and Proton Experimental. Leave the mod disabled after a game update until the new build is verified. This project is independent of the track, driver appearance, dialogue and automation mods.

## Install

1. Close Cyberpunk. Install RED4ext and Cyber Engine Tweaks separately. Back up any older SilverhandDynamics folders outside the game. Never merge different versions.
2. Disable [Performance Handling](https://www.nexusmods.com/cyberpunk2077/mods/42826), the [legacy bundle](https://www.nexusmods.com/cyberpunk2077/mods/42418), flight or other vehicle force writers and driving controllers. Use one handling system. The adapter checks known CET identifiers, but cannot enumerate native writers or renamed mods.
3. Verify the archive checksum. Extract to an empty staging directory. Copy the two SilverhandDynamics folders to the exact destinations below. Keep this guide and the accompanying licence notices.
4. Launch the game. Drive a supported car on quiet ground. In the CET folder, the latest line in the generated status file should show **active** and the car name. An inactive or conflict line means the adapter has backed off. Close the game before troubleshooting.

- `bin/x64/plugins/cyber_engine_tweaks/mods/SilverhandDynamics`
- `red4ext/plugins/SilverhandDynamics`

## Controls and limitations

Use standard bindings. W or RT accelerates. S or LT brakes and selects reverse after a short stop. Steer with A/D or the left stick. Space or gamepad A applies the handbrake. The adapter reads keys and the first connected XInput pad directly. Custom mappings do not carry over. Use one device at a time. Testing used a virtual Xbox pad. Physical controller takeover and disconnect still need confirmation.

Park and quit before editing the single line in the CET folder's `profile` file. Use `street` for the approved response, `classic` for the earlier steering or `sport` for quicker turn-in. Tap the handbrake while turning for a deliberate slide. Centre the steering and ease off the accelerator to recover.

| Car | Required record after Vehicle. |
|---|---|
| Type-66 Hoon | v_sport2_quadra_type66_nomad_tribute |
| Archer Hella | v_standard2_archer_hella_player |
| Mizutani Shion | v_sport2_mizutani_shion_player |
| Rayfield Caliburn | v_sport1_rayfield_caliburn_player |
| Thorton Mackinaw | v_standard3_thorton_mackinaw_player |

Other variants, motorcycles and passengers retain native handling. The adapter suspends during combat, scripted driving, native AutoDrive, menus, airborne movement, steep slopes, health loss or health below 20 percent. Long frames can interrupt replacement forces. Leave room to slow down. A suspended adapter does not stop a moving car. Dashboard gears, wheel animation, sound and smoke can differ from model state.

Hybrid uses Jolt engine, transmission, differential and curve calculations with an adapted two-axle tire model. The research four-wheel solver is outside the playable profiles. No course, garage spawner, saves, virtual controller, training or automated driver is included.

The separate supervised Johnny experiment uses the `street-xinput-1` input contract and Street profile. Older Autonomous Driver releases are incompatible. A matching identifier alone cannot establish safe takeover. Keep autonomous control off for normal use.

## Remove or roll back

Park and exit the game fully. Move both listed folders outside the game. If returning to a previous build, restore both matching folders together. Keep shared framework files, key bindings and saves intact. Start the game again and confirm native steering and braking.

Report the exact game version, installed vehicle mods, car record, profile, input device and the steps to reproduce the issue. Exclude personal paths and saves from public reports.

## Changes in beta 2

A compatible driver can now distinguish a brief game-frame interruption from other losses of control. The signal is read-only. It does not drive the car or grant permission to resume. The driver must check the vehicle, destination and fresh motion data before continuing. Control can still drop during a trip. Stay ready to brake. The native library, handling presets and manual controls are unchanged from beta 1.
