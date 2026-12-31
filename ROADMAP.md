# Roadmap

## Runtime progress · forge.19

| Area | Implemented | Evidence still needed |
| --- | --- | --- |
| Startup | Direct inventory, VFS catalogue binding, stock fallback | More native pairings and interrupted-session teardown |
| Spawning | Task result, area selection, guarded older lookup | Repeated stock spawn traces and ownership after exit |
| Presentation | Scoped lamp scan, per-profile settings, optional synthesis | Frame times, glass damage and audio across donors |

The earlier milestones below refer to their specific builds.

Vise Forge owns the host adapter, startup lifecycle and in-game add-on management. Vehicle Forge owns Studio, the compiler and package preparation. Coordinate changes to the session index, runtime and runner contracts in both projects. [Vehicle Forge roadmap](https://github.com/zexrox/vehicle-forge/blob/main/ROADMAP.md) · [Contributor guide](CONTRIBUTING.md)

[Open issues](https://github.com/zexrox/vise-forge/issues) · [Open P0 issues](https://github.com/zexrox/vise-forge/issues?q=is%3Aissue%20is%3Aopen%20label%3A%22priority%3A%20P0%22)

## Available today

The 0.9.10-forge.1 player reads the stock changeset directly on verified original VODKA 0.9.0 and LARP More Better 0.8.1 installations. Both hosts passed six-vehicle gameplay on title 1.0.2.1. See [original-runner evidence](docs/FORGE_RUNTIME.md).

Vise Forge provides a synchronized startup adapter, discovers installed packages and lets users verify registration, spawn and enter add-ons through the menu. The public Kestrel test passed on Vodka 0.7.2 with Startup ABI 1 and title build 1.0.2.1. The source preview requires exact component pairing. The removal action checks ownership and occupancy, then waits for the original entity handle to disappear. [Acceptance and test limits](docs/RELEASE.md) · [Operator guide](docs/OPERATOR.md)

## P0 — Native vehicle functionality

**First milestone:** An independently compiled GLB add-on behaves like a stock vehicle through a complete native session. Confirm registration, spawn, ordinary animated entry, driving, exit, removal and respawn. Verify correct native behavior in-game and keep comparison results for the unchanged stock vehicle. [Entity lifecycle](https://github.com/zexrox/vise-forge/issues/5)

Coordinate with Vehicle Forge on the contracts for [body articulation, skeletons and seating](https://github.com/zexrox/vehicle-forge/issues/13), [lighting and emissive states](https://github.com/zexrox/vehicle-forge/issues/14), [steering, wheels and suspension](https://github.com/zexrox/vehicle-forge/issues/15), [materials](https://github.com/zexrox/vehicle-forge/issues/11), [collision](https://github.com/zexrox/vehicle-forge/issues/16), and [additional donors](https://github.com/zexrox/vehicle-forge/issues/17). Vise Forge provides the reference session, native lifecycle checks and diagnostics for the shared milestone.

## P0 — General compatibility and stability

- Qualify newer runners and title builds using explicit compatibility profiles and the exact native pair. Keep shared components compatible with upstream VISE where feasible. Preserve safe rejection, reduce runner-specific dependencies and document supported, experimental and untested configurations. [Host qualification](https://github.com/zexrox/vise-forge/issues/9) · [Pairing diagnostics](https://github.com/zexrox/vise-forge/issues/2)
- Improve startup and shutdown reliability, streaming, resource ownership, collision checks for model IDs and resource names, error recovery and stock resource fallback. Coordinate install and staging failures with the compiler and keep originals intact. [Dispatcher regressions](https://github.com/zexrox/vise-forge/issues/3) · [VFS fallback](https://github.com/zexrox/vise-forge/issues/6) · [Package conflicts](https://github.com/zexrox/vehicle-forge/issues/4)
- Measure menu performance and memory on reproducible synthetic inputs. Keep portable regression results separate from native spawn, behavior and shutdown evidence. [Performance baseline](https://github.com/zexrox/vise-forge/issues/8)

## P0 — End-user accessibility

- Report missing build inputs, unsupported pairing and empty or stale library indexes with clear recovery actions. Coordinate automatic dependency and runner detection and guided first-time setup with Studio. [Build prerequisites](https://github.com/zexrox/vise-forge/issues/1) · [Index diagnostics](https://github.com/zexrox/vise-forge/issues/4)
- Work with Vehicle Forge on a lightweight player workflow for finished add-ons, including one-click install and removal, compatibility checks, and safe updates, backups and rollback. Players should eventually need neither authoring tools nor a terminal. Ready-to-use builds are a future goal subject to applicable distribution rights. [Player-only workflow](https://github.com/zexrox/vehicle-forge/issues/18)

## P1 — Complete vehicle integration

- Stabilize the session-index, package and SDK interfaces. Improve support for multiple installed add-ons and shorten the in-game validation loop. [Session-index contract](https://github.com/zexrox/vise-forge/issues/7)
- Coordinate native validation for audio and instruments, damage and detachable components, expanded handling and physics, improved interiors, visual editors and optimized LODs. Extend coverage to more vehicle classes and specialized vehicles, including safe workflows for existing vehicles.

## P2 — Extended import and customization

Coordinate future GTA V YFT/YTD, OBJ, FBX and DAE support, Blender tools and batch import with Vehicle Forge. Plan runtime work for upgrade parts, liveries and advanced paint, special extras, specialized components, richer previews, particles and drivetrain customization after the essential native path has coverage. [Vehicle Forge import roadmap](https://github.com/zexrox/vehicle-forge/blob/main/ROADMAP.md#p2--extended-import-and-customization)

## P3 — Long-term modding ecosystem

Explore plugins and extensions, scripting interfaces, community libraries and distribution tooling, and multilingual support. Research future official PC compatibility and native add-ons beyond vehicles when relevant inputs and interfaces become available.

Contributors can pursue later work in parallel. Give P0 the most development attention and use `research` for unsettled native behavior.
