# Startup and ownership

## Original hosts and mods loaders

See [the runtime contract](FORGE_RUNTIME.md). Studio chooses either the dedicated mod entry or the managed proxy. A ready receipt binds one installation to its generated resources. The current spawner waits for the task result. PR #21 hardens the older acquisition helper without adding another pool walk to that path.

## Optional legacy dispatcher

The host retains the core and constructs one dispatcher on its title owner thread. Invoke before_changeset_jobs once after the filesystem is available and before submitting changeset work. The dispatcher checks the thread and resolves vise_core_notify_phase2_v1. A declined or absent callback cannot be retried on another thread. Ordinary plugin initialization remains separate.

The VFS publishes native providers through verified host lifecycle operations. Resolver selection, open streams and cleanup have separate lifetime requirements. Never infer quiescence from callback removal. The menu consumes local package metadata and coordinates model requests with the native runtime. Keep adapter-specific code outside plugin interfaces. Consult [compatibility.json](../compatibility.json) before changing versioned contracts.

## Trust boundaries

![Ownership across components](../assets/branding/architecture.svg)

A project can contain untrusted names, URIs and material data. Only explicitly authorized source assets belong in an exchange. Package indexes, title fingerprints and generated native outputs stay in the local profile. Neither a matching filename nor an installed menu grants title access.

![One session from host checks to retirement](../assets/branding/lifecycle.svg)

Use an isolated host with no active game session when changing a package. Resolve profile and adapter versions before startup. A synchronous callback supplies ordering only within its documented window. It does not prove that native readers have stopped. An acquired provider may outlive lookup, and a stream may outlive its opener. Stop new operations and await native completion before releasing the owning module. If these conditions cannot be established, leave startup unavailable.

The session index is read once by the menu. Registration depends separately on successful native resource processing. Test missing packages, rejected hosts and restart after removal. Capture model validity, distinct entity handles and measured motion separately. An additional spawn does not prove the old handle was destroyed.
## Session inventory in forge.2

Original runners may receive VISE_FORGE_SESSION_RESOURCES pointing to the verified
resources.tsv for this launch. The menu compares it with the current package
list before exposing window controls. It checks the occupied vehicle again
on the script thread and excludes stock catalogue models. This manifest never
announces a startup callback. Only a legacy VISE_STARTUP_RESOURCES session
can engage the existing sprite correction.

T3ddyGrahams contributed recovery of interrupted VFS operations and bounded
read caching for the existing light correction (PRs 20 and 22). The stock
spawn investigation in PR 21 concerned the earlier pool discovery path.
This version continues to use the entity handle returned by the native task.

For local diagnosis only, VEHICLE_SDK_ROAD_INSPECTION together with
VISE_FORGE_TRACE_METADATA enables the existing virtual path log. It includes
REL metadata names, excludes waveform containers outside tuning paths
and records no file contents. Both flags are absent in ordinary Studio launches.
