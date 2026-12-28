# Changelog

## v0.9.10-forge.1

- Integrate [VISE v0.9.10](https://github.com/letilav0/VISE/tree/331c34c436040ece900668ce9da5e3d89cd6210f) and keep the synchronized adapter for earlier paired hosts.
- Read the stock document through the game's file device, complete partial reads and reject missing or conflicting required operations. Verified original runners no longer need an XML export.
- Resolve add-ons from the active session index, keep the latest valid entry for each identity and track the handle returned by asynchronous spawning.
- Package four Windows x64 runtime files, two verified title profiles, the source manifest and third-party notices. See [tested configurations](docs/RELEASE.md).

## v0.1.0-dev.1 · Historical developer preview

Adds synchronous startup notification, local resource discovery and add-on vehicle management to the upstream offline plugin host. The menu and build fixture carry the Vise Forge name. Native release validation is pending.

The menu reads the active Vehicle Forge session index first. A missing current index permits a legacy lookup. An empty index stays empty. Added a portable profile-isolation test. See [version scope, installation and recovery](docs/RELEASE.md).
