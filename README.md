# Vise Forge

![Vise Forge](assets/branding/banner.svg)

**Vise Forge 0.9.10-forge.19 · Windows x64 · [Fork license](LICENSE) · [Component terms](THIRD_PARTY_NOTICES.md)**

[Build](docs/BUILD.md) · [Startup contract](docs/FORGE_ARCHITECTURE.md) · [Integration](docs/GETTING_STARTED.md) · [Contribute](CONTRIBUTING.md)

[Roadmap](ROADMAP.md) · [Issues](https://github.com/zexrox/vise-forge/issues) · [P0 issues](https://github.com/zexrox/vise-forge/issues?q=is%3Aissue%20is%3Aopen%20label%3A%22priority%3A%20P0%22) · [Good first issues](https://github.com/zexrox/vise-forge/issues?q=is%3Aissue%20is%3Aopen%20label%3A%22good%20first%20issue%22)

[Integration notes](docs/FORGE_RUNTIME.md) · [Upstream architecture](docs/architecture.md)

Vise Forge is an independent fork of [VISE v0.9.10](https://github.com/letilav0/VISE/tree/331c34c436040ece900668ce9da5e3d89cd6210f) for [Vehicle Forge Studio](https://github.com/zexrox/vehicle-forge). It loads a prepared vehicle catalogue, streams add-on resources and exposes an in-game F4 menu. Use the **Vehicle Forge Windows ZIP** for normal installation. Studio checks the runtime identity and places the matching files together.

The [runtime archive](https://github.com/zexrox/vise-forge/releases/download/v0.9.10-forge.19/Vise-Forge-0.9.10-forge.19-windows-x64.zip) contains five Windows modules and two build profiles. A session uses **one** entry point.

| Part | Purpose |
| --- | --- |
| VehicleForge.dll | Native mods loader on supported installations |
| xinput1_4.dll | Alternate managed player entry point |
| vise_core.dll | Host setup and lifecycle |
| vise-menu.asi | Spawning, vehicle controls and optional engine audio |
| vise-vfs.asi | Catalogue mounting, changeset handling and stream registration |
| Two JSON profiles | Title and native bindings for 1.0.2.1 |

## Install and recover

1. Close the game. Select the runner in Studio. Review its identity, title build, requested permissions and selected installation method.
2. Install a vehicle and let Studio finish writing its session receipt. It retains original catalogue entries and adds separate model and handling records. A matching loader can consume the catalogue directly without duplicating packs.rpf.
3. Launch through Studio for the first check. Open **F4 → Vehicle Spawner** after entering the world. Check the index, registration and actual spawn separately.
4. To change versions, stop the game and use Studio to repair or remove the owned integration. Restore a complete previous profile if needed. Avoid mixing plugins between versions. Menu preferences belong to the selected profile.

The managed startup archive and legacy paired hosts remain available for other contracts. Original-runner device reads do not need an XML export, a separately compiled runner or Startup ABI 1. Some older VISE profiles require prepared metadata.

![Vise Forge menu rendered by the offline C++ preview fixture](assets/branding/menu.png)


For a source build, prepare the [five local native inputs](docs/EXTERNAL_NATIVE_INPUTS.md) before running CMake. They are absent from this source tree. The integrated upstream Git history includes the original inputs.

## Add-on windows

Choose **Vehicle Menu > Add-on Windows** while seated in a Vehicle Forge vehicle.
The menu requires a complete matching session inventory. Lower or raise a supported
side pane, inspect the six main slots or break one for a damage test. Repair the
vehicle to restore broken glass. A zero in the inspection may also mean a lowered
or absent pane. The vehicle layout determines which controls work.

## Vehicle lighting preview

Hazards now address both native indicator groups in one script tick. For verified adapter sessions with a matching startup resource manifest on title 1.0.2.1, the menu suppresses donor light sprites on registered imports while retaining projected beams. This requires the updated menu. No diagnostic runner or global rendering filter is needed.

[Update the paired components](docs/LIGHTING.md) before testing. Brake-responsive imported surfaces and full model unloading remain unverified. Repeated stock spawns can time out or fault ([#13](https://github.com/zexrox/vise-forge/issues/13)).

## Build the offline host

Open a Windows x64 developer shell with CMake and an MSVC C++20 toolchain. Run the following from the repository root.

~~~powershell
./tools/Build.ps1
~~~

The default test run reports the portable subset. The [full suite](docs/BUILD.md) requires matching, independently authorized local profile inputs.

## Origin

Vise Forge is a GitHub fork of [VISE](https://github.com/letilav0/VISE), derived from commit `764aecefc931fa30550fa62450709a759dd66bb7`. This integration uses the official v0.9.10 tag and retains separate third-party input checks. See the [upstream MIT license](LICENSE.upstream), [changes](CHANGELOG.md) and [third-party notices](THIRD_PARTY_NOTICES.md). This community project is independent of the upstream maintainers, Rockstar Games and Take-Two Interactive.

The native picture reader uses a C++ port of [bcpack-rs by Ahmet Dedeler](https://github.com/Ahmet-Dedeler/bcpack-rs) through Kerosene. See the [picture licenses](plugins/vise-menu/PREVIEW_NOTICES.md) and [catalog and runtime credits](docs/licenses/Runtime.txt).

Report reproducible issues with the [diagnostic checklist](CONTRIBUTING.md). Keep game files, private assets and raw logs local.

[Developer interfaces](docs/API.md)

## Startup boundaries

![Workflow](assets/branding/flow.svg)

[Developer guide](DEVELOPMENT.md) · [Decisions](docs/DECISIONS.md) · [Support](SUPPORT.md) · [Community](CODE_OF_CONDUCT.md)

## Game Data & Resources

Use [GameData setup](https://github.com/zexrox/vehicle-forge/blob/main/docs/RESOURCES.md) for authorized local resources. A direct mods loader must actually load the adapter and provide the required title layout and session. A managed profile needs its own launch path. Never infer standalone play from a successful file copy.

## Runner compatibility

| Windows x64 host | Evidence on title 1.0.2.1 |
| --- | --- |
| Original VODKA 0.9.0 | Six add-ons confirmed playable, ABI 0, direct device read |
| Original LARP More Better 0.8.1 | Same six confirmed playable, ABI 0, direct device read |
| Adapted VODKA 0.7.2 | Earlier Kestrel test with the separate Startup ABI 1 adapter |
| VODKA 0.9.2 (discontinued) | Earlier mount and stream registration only |
| LMB 0.9.1 | Managed direct player staged, in-game behavior unconfirmed |
| Darner | Earlier native startup, build-specific |
| VODKA Continued | Experimental. See [registration report #24](https://github.com/zexrox/vise-forge/issues/24) |
| Suspect, PascalVODKA, Tequila and other forks | No blanket gameplay qualification |

The six-car results above are from forge.1. For the new runtime, verify each actual installation. See [release notes](docs/RELEASE.md) for the exact scope. A matching version string alone does not establish compatibility.

## From source asset to native session

![Import, configure, validate, compile, install, spawn and drive](assets/branding/workflow.svg)

![Component boundaries](assets/branding/architecture.svg)

![Startup lifecycle](assets/branding/lifecycle.svg)

[Developer quick start](docs/DEVELOPER.md) · [Interfaces](docs/API.md) · [Windows build](docs/BUILD.md) · [Roadmap](ROADMAP.md) · [Security](SECURITY.md) · [Release notes](docs/RELEASE.md)

![Vise Forge](assets/branding/contributors.svg)

## Why this fork exists

The original VISE plugin host provides the foundation. This fork adds a synchronized startup interface, vehicle add-on discovery and menu actions for a separately compiled runtime. The trainer and offline fixtures can be built without installing Vehicle Forge. Use the editor for model conversion and package installation. The menu does not compile meshes or edit the original game.

### Test a source build locally

1. Build with the C++ desktop workload, Windows SDK and CMake. The pinned Dear ImGui archive must be available to CMake. Run the offline suite before using any runner.
2. With the isolated host stopped, check its ABI, native profiles and complete plugin set. Follow the [operator guide](docs/OPERATOR.md).
3. After successful native startup, open the vehicle spawner and look for Installed Add-ons. Use Check registration before Spawn or Spawn and enter. Exit before requesting removal. Verify actual entity disappearance independently.

A missing startup capability, unverified module pair or stale session index can prevent a vehicle from appearing. Menu visibility alone cannot establish drivability. Please contribute portable input tests, lifecycle coverage and clear compatibility reports. Optional scripting integrations are outside this build.
