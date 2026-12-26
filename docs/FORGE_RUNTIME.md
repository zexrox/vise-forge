# Original-runner integration

Base [VISE v0.9.10](https://github.com/letilav0/VISE/tree/331c34c436040ece900668ce9da5e3d89cd6210f). The older fork originated at 764aece. The release tag is the second integration parent. The import retains upstream declarations, VFS, streaming registration, asynchronous spawn task, menus, filters, refresh, hazard handling and compatibility code. Vehicle Forge pre-stages new identities with the original 327 records intact. No binary patch, runner compiler or mandatory startup dispatcher is involved.

A regular device open requires the corresponding sequential read. The earlier XML path passed an extra offset to a different device operation. The reader now uses the normal size, sequential read and close contract already used by the game UI reader. It checks callbacks, bounds and progress, finishes partial reads and stages the whole document before making it available. A failed read or a required operation that is missing, conflicting or skipped cannot produce a reported patch success. Existing derived bytes are compared before reuse. No stock document is supplied with either project.

The menu keeps the latest valid row per ID in display order. It retains current versus legacy index diagnostics, startup-manifest comparison, script ownership, occupant checks, deferred confirmation, timeout retry and the fork's conditional lighting path. The guarded legacy lighting adjustment requires an explicit verified startup manifest. ABI 0 supplies none. The new asynchronous task returns the created handle directly, replacing the older proximity heuristic. The optional ABI-1 dispatcher retains its own synthetic host suite.

## Reproduce the local Windows build

Start with a clean checkout, Python 3.12, Git, CMake 3.24 or newer, Visual Studio with Desktop C++ and Windows SDK, and authorized inputs described in [Build](BUILD.md). The reference configuration uses CMake 4.3.1, Visual Studio 18 2026 x64 and the pinned ImGui dependency. Select an empty output directory. `$Profiles` holds the verified two CRLF JSON inputs and this checkout's profile schema.

~~~powershell
python tools/Prepare-NativeHeaders.py $AuthorizedViseCheckout
./tools/Build.ps1 -CheckOnly -Source $Profiles
cmake -S . -B build -A x64 "-DVISE_PROFILE_INPUT:PATH=$Profiles" -DVISE_BUILD_PLUGINS=ON -DVISE_BUILD_CORE=ON -DVISE_BUILD_HOSTS=ON -DVISE_BUILD_ADAPTERS=ON -DVISE_BUILD_LUAU_PLUGIN=OFF -DVISE_BUILD_MENU_PLUGIN=ON -DVISE_BUILD_VFS_PLUGIN=ON -DVISE_BUILD_MNK_PLUGIN=ON -DBUILD_TESTING=ON -DVISE_ENABLE_IMGUI_OVERLAY=ON
cmake --build build --config Release --parallel 5
ctest --test-dir build -C Release --no-tests=error --output-on-failure
python tools/Package-Forge.py build $Profiles $Output
~~~

Packaging accepts only four x64 runtime products and two pinned profiles. It includes notices and a source manifest, writes a sidecar with archive length and SHA-256, and performs no upload. ZIP metadata is deterministic for the same inputs. A new compiler build can change binary hashes. Record those hashes and verify the exact archive against the client pins before testing. Diagnostic modules, development hosts and game data stay out.

## Evidence and limits

A local reader-only LMB trial applied four operations with one car. Both original runners then applied all 19 operations against stock data, mounted the handling resource and registered 30 unique streaming resources. Both six-car runs were confirmed playable and exited cleanly. The private checks cover both wheel modes and the two additional donor fixtures. No public download, alternate title, extra plugin mix or blanket redistribution right is implied. Review [third-party inputs](../THIRD_PARTY_NOTICES.md) before any publication.
