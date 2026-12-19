# Vise Forge

![Vise Forge](https://raw.githubusercontent.com/zexrox/vise-forge/b8b22c12710a698cc28fae539cdcd3eb29322183/assets/branding/banner.svg)

**Source-only Developer Preview · v0.1.0-dev.1 · Windows x64 · [MIT](LICENSE)**

[Build](docs/BUILD.md) · [Startup contract](docs/ARCHITECTURE.md) · [Integration](docs/GETTING_STARTED.md) · [Contribute](CONTRIBUTING.md)

[Roadmap](ROADMAP.md) · [Issues](https://github.com/zexrox/vise-forge/issues) · [P0 issues](https://github.com/zexrox/vise-forge/issues?q=is%3Aissue%20is%3Aopen%20label%3A%22priority%3A%20P0%22) · [Good first issues](https://github.com/zexrox/vise-forge/issues?q=is%3Aissue%20is%3Aopen%20label%3A%22good%20first%20issue%22)

The immediate roadmap focuses on essential native add-on behavior, reliable runner and title compatibility, and a simpler setup and add-on workflow for players. GTA V conversion and additional import formats are P2 in Vehicle Forge.

Vise Forge connects installed [Vehicle Forge](https://github.com/zexrox/vehicle-forge) packages to an in-game add-on menu. The core coordinates startup with an optional host adapter. The menu reads local vehicle identities, requests models and tracks the vehicles it creates.

The default `vise-forge` branch contains this implementation. Build it locally using the [Vise Forge build guide](docs/BUILD.md). [Upstream VISE downloads](https://github.com/letilav0/VISE/releases) and upstream compatibility information apply to letilav0's VISE. For this fork, use the [Vise Forge compatibility notes](docs/RELEASE.md).

![Vise Forge menu rendered by the offline C++ preview fixture](assets/branding/menu.png)


Prepare the [five local native inputs](docs/EXTERNAL_NATIVE_INPUTS.md) before running CMake. The source repository keeps those headers external.

## Vehicle lighting preview

Hazards now address both native indicator groups in one script tick. For verified Vehicle Forge sessions on title 1.0.2.1, the menu suppresses donor light sprites on registered imports while retaining projected beams. This requires the updated menu. No diagnostic runner or global rendering filter is needed.

[Update the paired components](docs/LIGHTING.md) before testing. Brake-responsive imported surfaces and full model unloading remain unverified. Repeated stock spawns can time out or fault ([#13](https://github.com/zexrox/vise-forge/issues/13)).

## Build the offline host

Open a Windows x64 developer shell with CMake and an MSVC C++20 toolchain. Run the following from the repository root.

~~~powershell
./tools/Build.ps1
~~~

The default test run reports the portable subset. The [full suite](docs/BUILD.md) requires matching, independently authorized local profile inputs.

## Origin

Vise Forge is a GitHub fork of [VISE](https://github.com/letilav0/VISE), derived from commit `764aecefc931fa30550fa62450709a759dd66bb7`. The `vise-forge` branch contains the maintained source-only Developer Preview and keeps third-party native mappings and catalogs as external inputs. See the [upstream MIT license](LICENSE.upstream), [changes](CHANGELOG.md) and [third-party notices](THIRD_PARTY_NOTICES.md). This community project is independent of the upstream maintainers, Rockstar Games and Take-Two Interactive.

Report reproducible issues with the [diagnostic checklist](CONTRIBUTING.md). Keep game files, private assets and raw logs local.

[Developer interfaces](docs/API.md)

## Startup boundaries

![Workflow](assets/branding/flow.svg)

[Developer guide](DEVELOPMENT.md) · [Decisions](docs/DECISIONS.md) · [Support](SUPPORT.md) · [Community](CODE_OF_CONDUCT.md)

## Game Data & Resources

Use the shared Vehicle Forge profile or configure Vise Forge independently with tools/Prepare-Profiles.ps1. The build profile and native mappings are user-provided. They stay in a per-user cache outside this checkout. The portable tests run without them. Gameplay needs an authorized host and verified native inputs. See [local setup and storage](docs/RESOURCES.md).

Use [Vehicle Forge's GameData setup](https://github.com/zexrox/vehicle-forge/blob/main/docs/RESOURCES.md) for the integrated SixNG reader and compilation. A partial setup can supply stock references before native startup is available.

## Runner compatibility

| Host | Developer Preview status |
| --- | --- |
| Vodka 0.7.2 with Startup ABI 1 and title build 1.0.2.1 | Validated with integrated SixNG preparation, native registration, spawning and driving |
| LARP City and newer Vodka builds | Experimental |

The stock Vodka executable does not provide the early startup notification. See the [release notes](docs/RELEASE.md) for the acceptance scope.

## From source asset to native session

![Import, configure, validate, compile, install, spawn and drive](assets/branding/workflow.svg)

![Component boundaries](assets/branding/architecture.svg)

![Startup lifecycle](assets/branding/lifecycle.svg)

[Developer quick start](docs/DEVELOPER.md) · [Interfaces](docs/API.md) · [Windows build](docs/BUILD.md) · [Roadmap](ROADMAP.md) · [Security](SECURITY.md) · [Release notes](docs/RELEASE.md)

![Vise Forge](https://raw.githubusercontent.com/zexrox/vise-forge/b8b22c12710a698cc28fae539cdcd3eb29322183/assets/branding/contributors.svg)

## Why this fork exists

The original VISE plugin host provides the foundation. This fork adds a synchronized startup interface, vehicle add-on discovery and menu actions for a separately compiled runtime. The trainer and offline fixtures can be built without installing Vehicle Forge. Use the editor for model conversion and package installation. The menu does not compile meshes or edit the original game.

### Test locally

1. Build with the C++ desktop workload, Windows SDK and CMake. The pinned Dear ImGui archive must be available to CMake. Run the offline suite before using any runner.
2. With the isolated host stopped, check its ABI, native profiles and complete plugin set. Follow the [operator guide](docs/OPERATOR.md).
3. After successful native startup, open the vehicle spawner and look for Installed Add-ons. Use Check registration before Spawn or Spawn and enter. Exit before requesting removal. Verify actual entity disappearance independently.

A missing startup capability, unverified module pair or stale session index can prevent a vehicle from appearing. Menu visibility alone cannot establish drivability. Please contribute portable input tests, lifecycle coverage and clear compatibility reports. Optional scripting integrations are outside this build.
