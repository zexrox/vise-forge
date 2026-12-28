# Session operator guide

## Before launching

Build the core, proxy, plugins and tests from [source](BUILD.md). Keep the original runner intact. For integration use only a reviewed runtime and host pair in an authorized modded game environment. A standalone user can prepare Vise profiles without the editor. Vehicle compilation belongs in the companion application. Keep local resource folders separate from code.

## Check native startup

In Vehicle Forge, open **Settings → Runner profiles and compatibility** and select **Rescan**. Read the [runner diagnostics](https://github.com/zexrox/vehicle-forge/blob/main/docs/RUNNER_PROFILES.md#select-an-existing-installation) for the selected profile. The [initial validated reference](RELEASE.md) is VODKA 0.7.2 with Startup ABI 1 on title build 1.0.2.1. The [current companion compatibility matrix](https://github.com/zexrox/vehicle-forge/blob/main/docs/RUNNER_PROFILES.md#compatibility-matrix) also records VODKA 0.8.1 native gameplay validation, 0.7.7 and 0.8.0 startup and registration checks, and experimental remaining revisions. PascalVODKA and LARP City remain experimental for current pairings.

| What you see | What to do |
| --- | --- |
| **Unknown executable** or startup capability **Unknown** | Select the reviewed host or the exact path approved for your local build. A filename or version alone cannot identify the host. |
| **ABI 0** on a recognized stock runner | The host lacks the synchronous startup callback. Use **Prepare runner** to select or build an adapter-enabled host. Installing plugins alone cannot add this callback. |
| **Unsupported startup adapter version** | The host and adapter must agree on ABI 1. Restore the matched pair or follow the [ABI-1 build and pairing guide](https://github.com/zexrox/vehicle-forge/blob/main/docs/BUILD.md#build-a-local-abi-1-reference-runner). |
| **Detected game title build** shows **Unsupported fingerprint** | Select the authorized 1.0.2.1 original game files and prepare the modded game environment through Runner Setup. If the title is **Not configured**, finish game setup first. |
| **Missing or incompatible components** or a component fingerprint mismatch | Stop the runner. Use **Install / repair Vise Forge** with the complete approved set for this host. A new local build needs its own pairing review. Keep fingerprint checks enabled. |
| **Not authorized for this host** | Select the already approved installation at its verified path, or prepare a local build and review its exact pairing. Moving an executable does not transfer local approval. |
| **Runtime dependency availability** reports missing or incompatible files | Repair the selected runner using its original build output and the companion [runtime repair instructions](https://github.com/zexrox/vehicle-forge/blob/main/docs/BUILD.md#build-a-local-abi-1-reference-runner). |
| **ABI 1** and **Verified exact component set** | Check the title and runtime dependencies too. Once **Native add-on readiness** says **Ready for staging / launch**, launch and check registration in Vehicle Spawner. |

If the host reports a [dispatcher result](../adapters/startup/dispatcher.hpp), check what happened at startup.

- `unavailable` means the core or its `vise_core_notify_phase2_v1` export was missing. Check the loaded core against the approved set.
- Report `wrong_thread`, `duplicate` or `declined` to the adapter maintainer. The host must notify once on the title owner thread [before changeset jobs](FORGE_ARCHITECTURE.md). Never retry a missed notification in the same session.
- `notified` confirms only that the core accepted the callback. Check resource mounting and vehicle registration separately.

## Trace a missing vehicle

1. Confirm the selected host, edition, title fingerprint and startup ABI. Check for missing core, menu, VFS and runtime components. Stop at a digest mismatch.
2. Confirm the selected package library has been rebuilt with the host stopped. The menu opens the process-local VehicleForge/addons.tsv. A custom runner profile may have a separate local application-data root.
3. Reopen the session after changes. The menu reads the list once per session. Never hand-edit the list to force registration.
4. If listed, use Check registration. Both native validity and vehicle classification must succeed. If either fails, inspect the startup result and resource preparation.
5. Test Spawn before Spawn and enter. Confirm driver identity, independent movement, exit, re-entry and restart. Multiple simultaneous entities must have different handles. Never delete an unrelated or occupied vehicle. Verify disappearance separately before reporting cleanup success.

### Installed Add-ons messages

Select the information row in Vehicle Spawner to see the recovery steps. Close the runner before rebuilding startup in Vehicle Forge.

| Message | What to check |
| --- | --- |
| Add-on list missing | Check the selected runner profile. Neither the current list nor the legacy list was found. |
| Cannot read add-on list | Check read access to the path shown in the menu. The legacy folder is used only if the current file is missing. |
| Add-on list empty | The file contains no entries. Install an add-on in the selected profile. An empty current file takes precedence over the legacy list. |
| Invalid add-on list | No entry passed validation. Check the installed packages and rebuild startup. |
| Some add-ons skipped | Valid entries remain available. Check the other packages and rebuild startup. |
| Add-on list out of date | The listed model IDs differ from the staged startup resources. Rebuild startup and restart. |

The menu compares model IDs only when it reads the complete list without errors and the runner supplies a valid, nonempty `VISE_STARTUP_RESOURCES` manifest. Legacy-only IDs skip this comparison. It cannot detect changes that keep the same IDs. A missing warning does not establish registration or freshness.

## Retire a spawned add-on

**Delete last add-on** applies to the most recently tracked add-on. Exit the vehicle and ensure it is empty. The menu rejects deletion if the current script does not own it. A native request may be deferred. Wait for disappearance to be confirmed against the original handle before counting the entity as removed.

If confirmation times out after five seconds, the menu keeps tracking the original vehicle. Select **Delete last add-on** again to retry. If the vehicle is gone, the menu confirms removal without sending another request. If it still exists, the menu checks the model, every seat and script ownership again before retrying.

After a timeout, spawning another add-on first checks that the original vehicle has disappeared. If it is still present or the check fails, the menu keeps the original handle and blocks the new add-on. Spawning a stock vehicle leaves the tracked add-on alone, even with **Delete Previous Spawned Vehicle** enabled.

## Evidence

Report only runner family, version pair, ABI result, action, sanitized error category and reproduction with a synthetic project. Keep raw logs, memory dumps and user paths private. For a profile failure follow [resource setup](RESOURCES.md). For a dispatcher failure follow the [startup API](API.md).
