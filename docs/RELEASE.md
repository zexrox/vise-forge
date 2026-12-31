# Vise Forge release history



## Current Windows package

Use [the seven-file runtime](../README.md) with the matching Vehicle Forge alpha. See [the changes since forge.1](../CHANGELOG.md) and [the build recipe](FORGE_RUNTIME.md). Older entries below describe their original tests and distribution layouts.

## Archive · v0.9.10-forge.6

Local inspection candidate. The existing per-vehicle lamp check follows
changes to the active light list after startup, including beam switches.
It checks the registered owner before each pass. Stock vehicles are excluded
from changes. The test profile can sample light and sprite parameters, compare
the previous sampling schedule and use repeatable vehicle-relative views.
The comparison commands require the local road inspection option.

## Vise Forge v0.9.10-forge.5

Local candidate. Installed add-ons check streamed ground, vehicle dimensions
and nearby vehicles before creation. When all five positions are unavailable,
move to a clear, level area and retry. Existing vehicles stay where they are.
Stock spawns and garage restoration keep their original placement.

Remove last add-on uses the vehicle-specific removal request after the
existing identity, script ownership and empty-seat checks. The status
reports handle release. Local seating inspection can also compare the most
recent menu-spawned stock vehicle.

## Vise Forge v0.9.10-forge.4

Local candidate. On original runners, verified spawns, entries and menu
lighting changes now start a short series of lamp checks. The work stops
after three retries. Each pass still verifies the vehicle and its light
owner. The previous adapted-host path is unchanged.

Removal messages distinguish the request and loss of the original handle
from visible disappearance of the vehicle.

## Vise Forge v0.9.10-forge.3

Local candidate for original runners. A confirmed add-on spawn or entry
registers only its vehicle slot. The existing guarded light filter rechecks
ownership before suppressing displaced front and rear donor sprites. Stock
vehicles, projected beams, turn signals and imported lens geometry are excluded
from that change. No periodic vehicle search runs on this path.

## Vise Forge v0.9.10-forge.2

The local candidate adds window controls for confirmed add-ons, recovers
interrupted VFS operations and limits legacy lighting work. No changes to
the original runner or the two game profiles are required. The 163 native
tests passed. The previous observations below apply to forge.1 only.

## Vise Forge v0.9.10-forge.1

Use `Vise-Forge-0.9.10-forge.1-windows-x64.zip` with the matching Vehicle Forge source update. Studio checks the archive length, SHA-256, source revision, individual component hashes and notices. A GitHub source archive is for development. Keep the four runtime files and two profiles together. No runner, diagnostic plugin, original game files or vehicle models are included.

## Tested scope

Both original Windows x64 hosts (VODKA 0.9.0 and LARP More Better 0.8.1, title 1.0.2.1) retained 327 original identities alongside six add-ons. The device reader applied 19 operations and registered 30 streams per session. The user confirmed spawning, entering, driving and exiting on each host. These observations cover the tested profiles and local package contents. Public delivery is a separate check.

For recovery, stop the game and select the previously verified profile. Keep the VISE 0.9.7 fallback separate with its readable document or authorized export. Official VISE 0.9.10 lacks this fork's reader correction. The optional synchronized path for adapted hosts remains available.

See [runtime and build provenance](FORGE_RUNTIME.md), [MIT terms](../LICENSE) and [input notices](../THIRD_PARTY_NOTICES.md).

## Historical developer review 0.1.0-dev.1

The following procedures describe the earlier adapter preview only.

| Runner | Historical private gameplay | Developer Preview status | Current source build evidence |
| --- | --- | --- | --- |
| LARP City | PASS | Experimental | Current pairing not tested in gameplay |
| Vodka 0.7.2 | PASS | Validated reference | Vise Forge loaded the native add-on from Vehicle Forge's integrated SixNG setup. All 327 stock models and Kestrel were valid, and the maintainer confirmed spawning and driving. |
| Vodka 0.7.7 development | Not tested | Experimental | Patch applicability checked on commit `6a4f304` |

The historical console reference profile identifies LARP City. Existing profile keys and user labels stay valid. A family name alone does not grant startup capabilities. Check the exact host fingerprint, adapter ABI 1, title build 1.0.2.1 and component fingerprints. The recognized stock Vodka executable lacks synchronous notification. Its adapter-enabled variant is part of the same family.

### Local preparation

Use the authorized VISE headers and two prepared native profiles for the local build. Vehicle Forge prepares the required startup XML using the integrated SixNG reader on matching authorized 1.0.2.1 inputs. An authorized indexed SixNG export or loose XML also works. Use a separate game copy for native testing. See [resource preparation](RESOURCES.md).

### Contributor checks

Use a fresh checkout and an empty local configuration. Record the commit, tool versions, passed and skipped tests and the exact offline or native scope. Test missing inputs and an incompatible executable before reporting startup support. Keep generated caches, full logs with local paths, private packages and game inputs out of contributions.

This Developer Preview is source only. The initial reference target is Vodka 0.7.2 with startup ABI 1 on title build 1.0.2.1. Vodka 0.7.7 and LARP City remain experimental and are outside the initial gameplay acceptance scope.

The final gameplay acceptance used the integrated resource reader from Vehicle Forge `f9f1fdb`. The maintainer confirmed Kestrel spawned and was fully drivable in the isolated Vodka session. The earlier freshly built ABI-1 pair verified restart persistence and Kestrel's independent handling key `285556f0`. Live numeric handling readback and comparative driving measurements were outside the final acceptance.

### Independent public-source acceptance

On 17 December 2026, fresh clones of the public default branches were used to build Vehicle Forge (`c0bd59c8320c6d9bf5e4a1e9ffb8a2f7782c1317`), Vise Forge (`ea910d9f232b958f7583a5838d5f65d89fa5f384`) and Vodka 0.7.2 (upstream `eeb86aeed707beb080e1be68b2aec411ac8d9cbd` with the published ABI-1 patch). The fresh binaries used the documented local evaluation procedure and retained fingerprint checks.

- **Resource preparation and installation.** Studio's **Scan and prepare** generated the component catalog input and verified the original 1,590-byte startup XML from authorized title build 1.0.2.1 GameData with an empty resource cache. **Compile and install** built the public Kestrel example and installed it in the new runner profile. No prior Forge binaries, resource exports, caches, runner installation or add-on packages were reused.
- **Native registration and entry.** All **328** unique model hashes passed both native model-validity and vehicle-type queries. This included all **327** stock vehicles and Forge Kestrel (`0xb9b296cd940e3afe`). Vise Forge logged `Spawned & entered Forge Kestrel`, and the maintainer confirmed driving it.
- **Independent handling.** The generated startup catalog contained a separate Kestrel handling record (`0x285556f0`) with `fEngineInertia = 0.30`. The Phoenix record retained `0.165`. This was a serialized catalog check. Live numeric handling readback and comparative driving measurements were outside this test.

The test used a separate game copy and fresh local settings under the existing Windows account. It did not use an OS-isolated account. The maintainer supplied a local save to reach the playable world and performed the driving test manually. Restart persistence after gameplay, other runner versions and other add-on models were outside this run.

### Installation, verification and recovery

Start with the [Windows build](BUILD.md) and [first steps](GETTING_STARTED.md). Keep a separate clean checkout and install directory for each candidate. There is no approved installer. Back up local projects, settings, package library and runner configuration separately before upgrading. Keep prior binaries and their manifests together. Never merge DLL directories across versions.

The offline path covers synthetic fixtures. The existing private reference covers five individual adjustments on Vodka 0.7.2 only, namely mass, braking force, steering lock, engine inertia and suspension raise. No public comparative measurements are certified. Other handling fields, dynamic unloading, complete entity deletion and rendering parity across arbitrary imports remain outside verified coverage.

If a profile is unavailable, compare exact build and component fingerprints and prepare the local profiles again. If the installed list is stale, stop the host and rebuild the session before retrying. Do not copy game inputs out of another developer's cache. To roll back, stop the session and restore the whole prior matched set using the runner backup. Retain user data unless deliberately retiring it.

Contributors can start with an offline test, a keyboard accessibility check or a reproducible synthetic compatibility case. Use [the contribution guide](../CONTRIBUTING.md) and specify whether the result was an offline check or gameplay.
