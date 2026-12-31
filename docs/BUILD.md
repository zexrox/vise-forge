# Windows build

For the Windows runtime with the engine module, follow [the complete release configuration](FORGE_RUNTIME.md#reproduce-the-local-windows-build). The standalone commands below also cover development hosts.

Use CMake and CTest 3.24 or later, Visual Studio with MSVC C++20 and the Windows SDK on x64. Run from the repository root.

## Check the inputs first

~~~powershell
./tools/Build.ps1 -CheckOnly
./tools/Build.ps1 -CheckOnly -Source $ProfileDirectory
~~~

Use the second command for a specific local profile directory. Both commands report setup problems together and exit before configuring CMake or populating the profile cache. A normal build runs the same checks automatically. The tool checks look for the CMake and CTest versions, an installed x64 compiler and Windows SDK files. CMake still selects and tests the actual toolchain.

| Scope | Inputs |
|---|---|
| Public setup checks | Run `./tools/Test-Profiles.ps1` and `./tools/Test-BuildInputs.ps1` with PowerShell on Windows. They use temporary fixtures and need no external headers or profiles. |
| Portable build and tests | Build tools and all five [verified external headers](EXTERNAL_NATIVE_INPUTS.md). The standalone startup dispatcher has its own CMake project and can run without those headers. |
| Full offline suite | Portable inputs plus both verified 1.0.2.1 profile files. A passing build gives no gameplay or runner compatibility guarantee. |

Profile selection uses `-Source`, then the active Vehicle Forge resource profile in its selected workspace, then the Vise Forge cache. If a custom workspace is unavailable, reconnect it or explicitly select the verified profile directory with `-Source`. Relative source paths in this command start at the repository root. With no configured profiles the portable subset runs. Fix incomplete or conflicting profiles before building. The checker leaves existing files in place. Redact local paths before sharing diagnostics.

The checker works offline. A first CMake configure can still need access to the pinned ImGui dependency.

## Build and test

~~~powershell
./tools/Build.ps1
~~~

The offline build includes the core, test hosts, menu, VFS and input plugins. For the complete suite use the following with a local directory containing authorized, unchanged 1.0.2.1.json and natives.1.0.2.1.json inputs matching the fingerprints in tools/Prepare-Profiles.ps1.

~~~powershell
./tools/Build.ps1 -Source $ProfileDirectory
~~~

The helper checks the file contents and refuses conflicting destinations. Keep both local profiles out of Git. The five tests requiring them cover the profile directory, native map, ABI regression and code locator. A successful offline build alone cannot certify a host or registration path.


Prepare the [five local native inputs](EXTERNAL_NATIVE_INPUTS.md) before running CMake. The source ZIP carries no copy of those headers.

See the [offline Vehicle Spawner benchmark](ADDON_BENCHMARK.md) for synthetic list sizes, timing and peak memory measurements.

## Reproduce the local profiles

Use Python 3.12, PowerShell and a trusted, authorized local Git checkout of [VISE](https://github.com/letilav0/VISE) containing commit 331c34c436040ece900668ce9da5e3d89cd6210f.

~~~powershell
python tools/import_profiles.py $LocalViseCheckout
./tools/Build.ps1
~~~

The importer reads the two Git blobs, normalizes Windows line endings and verifies both pinned SHA-256 digests before copying. The checkout needs no runner, game exports or previous Forge installation. Keep these files local. Reproduction does not authorize redistribution.

The build profile supplies code locations and version-specific bindings. The natives file supplies script native mappings. Without them the portable subset omits vise.core.reliability, vise.offline.core.profiles, vise.offline.core.natives, vise.offline.core.native_abi_regression and vise.offline.core.code_locator. The full offline suite still requires separate gameplay validation.

## Companion Cargo build on Windows

If Cargo hits a Git checkout path-length error while building the companion encoder or runner, set `$env:CARGO_HOME = 'E:\ForgeCargo'` in the same PowerShell session before retrying. Use a short path on a writable local drive. See the [Vehicle Forge Windows build guide](https://github.com/zexrox/vehicle-forge/blob/main/docs/BUILD.md#windows-path-length-workaround) for the encoder command.

## Check the Vehicle Forge Runtime ABI

Build Vehicle Forge Runtime against this checkout's sdk/include. Copy the exact Release vehicle_runtime.asi into the plugins subfolder of an empty test directory. Then run the Release smoke executable from the Vise Forge build against that copy.

~~~powershell
 & ./build/hosts/test-host/Release/vise_offline_smoke.exe vehicle_runtime $IsolatedRuntimePath
~~~

Use the path to the copied ASI for IsolatedRuntimePath. The test uses the VISE offline core to check incompatible ABI rejection, initialization, shutdown and second initialization. The ordinary adapter boot test checks the compiled core and XInput proxy separately. Neither test launches a title.

See [Game Data & Resources](RESOURCES.md) for per-user storage and validated deployment. Keep all private inputs and generated profile files outside Git.
