# Game Data & Resources

Vehicle Forge and Vise Forge use local, authorized inputs. Neither repository supplies a game, a component catalog, an original changeset or machine-specific profiles. Selecting a folder does not grant permission to use its contents. Use a dedicated folder you control. Do not select an untrusted share.

## Vehicle Forge

Use **Local setup → Game Data & Resources** or **Settings → Game Data & Resources**. The Vehicle Forge menu also opens the manager directly. Skip setup to work offline.

1. Choose **Choose game data folder** and select the authorized directory for your build. In Settings use **Browse** or **Scan and prepare**. Studio identifies the supported executable by its hash. It never runs executables during discovery. An unambiguous selection triggers preparation automatically. Select the compatible runner on the next wizard page.
2. Keep the matching packs.rpf and levels.rpf next to the executable. Studio verifies the known archive streams, reconstructs the three reference fragments and vehicle information and reads the stock identity index. Independent handling additionally requires the corresponding data.rpf.
3. Read the result before compiling. **Partial setup** means the stock references are available but the native startup inputs are incomplete. Offline editing still works. A partial scan leaves an existing complete selection in place. Do not treat a cache entry as proof of native registration.
4. Only use **Advanced** to resolve ambiguity, choose files available outside the scanned folder or select separate Vise Forge mappings. **Prepare from selected files** checks the full selection. **Save and activate** changes profiles without generating missing files. Keep the editor idle and close the game before switching. Removing a profile never deletes source files or installations.

### What the selected folder must expose

| Input | Origin and use | Supported preparation |
| --- | --- | --- |
| Vehicle references | Build-specific sections in levels.rpf and packs.rpf supply fragments, skeletons, wheels, shader information and the stock index. | The local stream reader checks each decoded length and hash. No prior model exports are needed. |
| Component catalog input | Vehicle Forge uses the original PSIN component pools and LSCH schema. | Studio verifies and extracts the clear 458752-byte prefix from the supported levels.rpf. An authorized byte-exact prefix or full original PSO also works. |
| Original vehicle changeset | common:/changesets/ccs_core_vehicle_nonrpf.meta contains seven stock declarations. | Supply the verified 1590-byte read-only export from common.rpf or the matching 1594-byte SDK baseline. |

Exposed files can be anywhere under the selected folder. Matching uses the actual bytes. If your authorized provider already supplies an ordinary unencrypted ZIP, Studio also recognizes stored and deflated entries there. You do not need to create a ZIP. It reads only candidates of known sizes, never extracts archive paths and never opens encrypted members. Limits are 64 MiB per ZIP, 4096 entries and a 32 MiB read budget for candidate entries per ZIP. Nested archives are unsupported. Verified inputs are cached in GameData/VerifiedInputs outside the checkout.

**If you only have native archives:** the supported `levels.rpf` can supply the catalog prefix. On the verified 1.0.2.1 build, Vehicle Forge's integrated SixNG reader prepares the original changeset from the matching local title and `common.rpf` after the developer confirms authorization. Vehicle Forge also accepts authorized indexed SixNG output and verified loose XML through its resource settings. See the [Vehicle Forge resource guide](https://github.com/zexrox/vehicle-forge/blob/main/docs/RESOURCES.md) for the exact build, output and fingerprint requirements.

Offline features include editing GLB/glTF projects, materials, component assignments and supported handling settings, validating source structure and exchanging source packages. Without a prepared index a source check cannot certify stock collisions. Native compilation, installation, startup assembly, spawning and handling measurements require the relevant verified inputs and a compatible isolated host. A successful build alone does not prove gameplay.

## Shared local format

The resource selector lives in GameData/profiles-v1.json under the active Vehicle Forge workspace. The default workspace is %LOCALAPPDATA%/VehicleForge. When workspace-v1.json selects a custom workspace, Vise Forge resolves that location before reading its resource profile. An unavailable custom workspace requires recovery in Studio or an explicit -Source; the stale default selector is not used. The UTF-8 object has integer schema 1, active (a profile name or an empty string) and profiles (a dictionary keyed by name). Each profile has build set to 1.0.2.1, and directory, title, catalog, changeset and vise. Each path is an absolute local path or an empty string. The build field identifies the target contract. It does not certify the selected executable. Cache indexes live in GameData/reference-*.json and reconstructed data lives in References under the active workspace. The legacy reference-v1.json is used until the first named configuration is saved. Neither profiles nor caches belong in Git, a source exchange or a binary distribution.

## Vise Forge

Vise Forge consumes only the active build and vise folder. It does not load other game paths or launch anything from this document. It checks both the build profile 1.0.2.1.json and the native mapping natives.1.0.2.1.json against pinned hashes. The ordinary core still reads the existing relative profiles directory inside the isolated host. Neither runner ABI nor startup order changes.

From a Vise Forge checkout on Windows use PowerShell 7. Use a trusted upstream checkout as described in the Vise Forge build guide or select the two authorized files directly. The explicit source has priority over the shared active profile, then the standalone local cache. No Studio installation is required.

~~~powershell
# Standalone setup with a folder containing the two original files
./tools/Prepare-Profiles.ps1 -Source $ProfileDirectory
# Or use the active Studio selection
./tools/Prepare-Profiles.ps1
# Test using the verified cache
./tools/Build.ps1
# Optional, with the authorized isolated runner stopped and its core already installed
./tools/Prepare-Profiles.ps1 -RunnerRoot $IsolatedRunnerDirectory
~~~

The local test cache is %LOCALAPPDATA%/ViseForge/profiles. It also contains the repository's public schema.json for the offline loader tests. The runner command copies only the two verified profiles into its profiles folder and refuses conflicting files. It does not install an adapter or change the runner executable. To override a shared selection for this operation add -Source with your explicit profile folder. Do not point the command at your original installation. Close all sessions and investigate mismatches before trying again. An offline build with no configured profiles uses the portable subset only.

## Runner compatibility

See the companion [runner compatibility matrix](https://github.com/zexrox/vehicle-forge/blob/main/docs/RUNNER_PROFILES.md#compatibility-matrix) for the current VODKA versions and experimental PascalVODKA and LARP City support. Historical native acceptance is recorded in the [release notes](RELEASE.md).
