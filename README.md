# Vise Forge

![Vise Forge](https://raw.githubusercontent.com/zexrox/vise-forge/b8b22c12710a698cc28fae539cdcd3eb29322183/assets/branding/banner.svg)

**Vise Forge 0.9.10-forge.1 · Windows x64 · [MIT](LICENSE)**

[Build](docs/BUILD.md) · [Startup contract](docs/FORGE_ARCHITECTURE.md) · [Integration](docs/GETTING_STARTED.md) · [Contribute](CONTRIBUTING.md)

[Roadmap](ROADMAP.md) · [Issues](https://github.com/zexrox/vise-forge/issues) · [P0 issues](https://github.com/zexrox/vise-forge/issues?q=is%3Aissue%20is%3Aopen%20label%3A%22priority%3A%20P0%22) · [Good first issues](https://github.com/zexrox/vise-forge/issues?q=is%3Aissue%20is%3Aopen%20label%3A%22good%20first%20issue%22)

[Integration notes](docs/FORGE_RUNTIME.md) · [Upstream architecture](docs/architecture.md)

Vehicle Forge prepares a private catalogue for the verified original Windows x64 builds of VODKA 0.9.0 and LARP More Better 0.8.1. On title 1.0.2.1 the Forge VFS reads the stock changeset through the game's device, applies the supplemental declarations and mounts the resulting document for that session. These profiles use ABI 0 and need no exported XML. The [adapter contract](docs/FORGE_ARCHITECTURE.md) remains available for earlier paired hosts.

Use the matching [Vehicle Forge](https://github.com/zexrox/vehicle-forge) setup to acquire and verify the six components together. The original VISE 0.9.10 bundle cannot replace this fork for direct reads. The verified VISE 0.9.7 fallback uses a separate configuration.

![Vise Forge menu rendered by the offline C++ preview fixture](assets/branding/menu.png)


For a source build, prepare the [five local native inputs](docs/EXTERNAL_NATIVE_INPUTS.md) before running CMake. They are absent from this source tree. The integrated upstream Git history includes the original inputs.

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

For integrated use, select the original runner folder in Vehicle Forge and follow [GameData setup](https://github.com/zexrox/vehicle-forge/blob/main/docs/RESOURCES.md). Studio uses the integrated SixNG reader for local preparation. Launch the matching profile through Studio. A stock launcher outside that profile does not select its add-ons. Keep original data, saves and settings in place.

The player archive includes the two matching build and native profiles. For standalone development, [prepare authorized profiles](tools/Prepare-Profiles.ps1) separately. See [local setup and storage](docs/RESOURCES.md).

## Runner compatibility

| Windows x64 host | Evidence on title 1.0.2.1 |
| --- | --- |
| Original VODKA 0.9.0 | Six add-ons confirmed playable, ABI 0, direct device read |
| Original LARP More Better 0.8.1 | Same six confirmed playable, ABI 0, direct device read |
| Adapted VODKA 0.7.2 | Earlier Kestrel test with the separate Startup ABI 1 adapter |
| Other builds, including LARP City and PascalVODKA | Outside this validation scope |

See [release notes](docs/RELEASE.md) for the exact scope. A matching version string alone does not establish compatibility.

## From source asset to native session

![Import, configure, validate, compile, install, spawn and drive](assets/branding/workflow.svg)

![Component boundaries](assets/branding/architecture.svg)

![Startup lifecycle](assets/branding/lifecycle.svg)

[Developer quick start](docs/DEVELOPER.md) · [Interfaces](docs/API.md) · [Windows build](docs/BUILD.md) · [Roadmap](ROADMAP.md) · [Security](SECURITY.md) · [Release notes](docs/RELEASE.md)

![Vise Forge](https://raw.githubusercontent.com/zexrox/vise-forge/b8b22c12710a698cc28fae539cdcd3eb29322183/assets/branding/contributors.svg)

## Why this fork exists

The original VISE plugin host provides the foundation. This fork adds a synchronized startup interface, vehicle add-on discovery and menu actions for a separately compiled runtime. The trainer and offline fixtures can be built without installing Vehicle Forge. Use the editor for model conversion and package installation. The menu does not compile meshes or edit the original game.

### Test a source build locally

1. Build with the C++ desktop workload, Windows SDK and CMake. The pinned Dear ImGui archive must be available to CMake. Run the offline suite before using any runner.
2. With the isolated host stopped, check its ABI, native profiles and complete plugin set. Follow the [operator guide](docs/OPERATOR.md).
3. After successful native startup, open the vehicle spawner and look for Installed Add-ons. Use Check registration before Spawn or Spawn and enter. Exit before requesting removal. Verify actual entity disappearance independently.

A missing startup capability, unverified module pair or stale session index can prevent a vehicle from appearing. Menu visibility alone cannot establish drivability. Please contribute portable input tests, lifecycle coverage and clear compatibility reports. Optional scripting integrations are outside this build.
