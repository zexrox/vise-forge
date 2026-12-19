# Lighting runtime milestone

## Update an existing checkout

1. Stop the runner and keep the previous working pair intact. Update both source checkouts and rebuild Vise Forge using [the build guide](BUILD.md). Keep your authorized local profiles.
2. Follow the [Vehicle Forge runner build](https://github.com/zexrox/vehicle-forge/blob/main/docs/BUILD.md) with the updated Vise Forge checkout and a fresh output directory. Review the exact host and component hashes. For a supported local build that differs from the reference, use the documented interactive `--local-evaluation` procedure. Never replace a file inside an approved pair or transfer an approval.
3. Select the new runner in Studio. Recompile existing projects for the compiler-side changes, install them in the isolated profile, rebuild startup and restart. Keep the generated session index and resource manifest together.

## Scope

The ABI-1 startup contract and fingerprint policy are unchanged. The ordinary Vodka 0.7.2 ABI-1 runner was tested. Other runners and future donor layouts need separate verification.

The menu applies left and right indicator overrides together and returns control on release. The script tick checks the current session index against the complete resource manifest. Missing, invalid, partial, mismatched and legacy indexes do not authorize sprite changes. Stock catalog entries are excluded.

The runtime resolves live vehicle and lamp ownership per sweep. It changes instance corona size in groups 0 and 1, with no persistent entity pointers or shader interception. It does not drive imported brake-surface intensity. Newly created lights can appear before the next sweep. The control is instance-based and does not rely on LOD-specific model names.

## Known limits

During native tests all nine imports had their active primary and secondary corona sizes cleared. A Phoenix retained normal values alongside an Audi. Recycled slots were observed, but complete add-on model eviction was not demonstrated. Script ownership can prevent removal. Do not retry pending stock spawns in a crowded scene. See [the pre-existing pool fault](https://github.com/zexrox/vise-forge/issues/13) and [the compiler evidence and open criteria](https://github.com/zexrox/vehicle-forge/issues/14).
