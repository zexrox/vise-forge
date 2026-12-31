# Changelog

## v0.9.10-forge.19 · Windows x64

### Added
- A mods-loader entry point, a sealed session inventory and an adapter check for supported direct title layouts.
- Per-session window controls and optional engine synthesis derived from Vehicle Forge vehicle data.

### Changed
- The VFS can bind a single verified vehicle catalogue at mount time. The separate proxy startup path remains available.
- Profile-local configuration keeps menu preferences separate from unrelated sessions.

### Improved
- The spawner uses the handle from its asynchronous creation task. Placement considers the streamed model footprint and rejects occupied positions.
- Handle acquisition in the older pool helper now rechecks slot identity and pool stability (PR #21, issue #13).

### Fixed
- Interrupted stream discovery can recover. Failed overrides fall back to stock when the original request is still safe to issue (PR #20, issue #6).
- The menu test suite isolates player-supplied names from localization checks.

### Performance
- Reuse checked ranges within one light scan and revalidate ownership before a write (PR #22, issue #15). Frame times still depend on the scene.

### Compatibility
- Two pinned profiles target title 1.0.2.1. Use the complete runtime with the matching Studio. A recognized runner can still fail registration.
- The optional Startup ABI 1 adapter remains separate from original-runner support.

### Experimental features
- Pane behavior, synthesized audio and emitter control depend on available vehicle channels. Use the original game sound when comparing engine behavior.

### Known limitations
- Repeated spawn stability, teardown, lighting parity and the Vodka Continued registration report (#24) still need targeted native evidence. No general map or multiplayer registration contract is provided.

## v0.9.10-forge.1

- Integrate [VISE v0.9.10](https://github.com/letilav0/VISE/tree/331c34c436040ece900668ce9da5e3d89cd6210f) and keep the synchronized adapter for earlier paired hosts.
- Read the stock document through the game's file device, complete partial reads and reject missing or conflicting required operations. Verified original runners no longer need an XML export.
- Resolve add-ons from the active session index, keep the latest valid entry for each identity and track the handle returned by asynchronous spawning.
- Package four Windows x64 runtime files, two verified title profiles, the source manifest and third-party notices. See [tested configurations](docs/RELEASE.md).

## v0.1.0-dev.1 · Historical developer preview

Adds synchronous startup notification, local resource discovery and add-on vehicle management to the upstream offline plugin host. The menu and build fixture carry the Vise Forge name. Native release validation is pending.

The menu reads the active Vehicle Forge session index first. A missing current index permits a legacy lookup. An empty index stays empty. Added a portable profile-isolation test. See [version scope, installation and recovery](docs/RELEASE.md).
