# Local integration

Start with the offline test host. Use the [profile preparation instructions](BUILD.md) for the full suite. The offline render_preview fixture draws the actual menu using synthetic values.

If Studio blocks launch or the runner starts without add-ons, [check the startup diagnostics](OPERATOR.md#check-native-startup) before reinstalling a vehicle.

For native tests, prepare authorized 1.0.2.1 resources in Vehicle Forge with **Scan and prepare**. Build and pair the host and components using the [Vehicle Forge build guide](https://github.com/zexrox/vehicle-forge/blob/main/docs/BUILD.md#build-a-local-abi-1-reference-runner). Use the reviewed fingerprints or the path-specific local evaluation workflow. Keep fingerprint validation enabled. Use the companion wizard to prepare the modded game environment. Supported compact bindings read unchanged original files directly and redirect the private mutable startup archive. Existing verified isolated copies remain supported. Restart the host after package changes. The companion menu lists the add-ons discovered for that session. Verify registration before spawning, then verify driver entry and movement. Track only entities created by the add-on manager and exit before requesting deletion. The [release notes](RELEASE.md) document the validated Vodka 0.7.2 reference.

[Manage game resources, cache regeneration and standalone Vise Forge profiles](RESOURCES.md)
