# Third-party review

Preserve the [upstream MIT notice](LICENSE.upstream) and the [telemetry example license](examples/cpp-telemetry-hud/LICENSE). Original additions use [MIT](LICENSE). Native map inputs remain external pending upstream data-rights review. Verify the origin and licenses of each optional SDK, runtime dependency and generated binding before redistribution.

The default menu build uses Dear ImGui 1.91.6 under its [MIT license](LICENSE.imgui.txt). CMake verifies the archive SHA-256 before compiling. Preserve this license with linked binaries. Optional Luau is disabled in this build.

## Catalog and native mapping sources

The headers plugins/vise-menu/src/ped_catalog_data.hpp and
plugins/vise-menu/src/wardrobe_catalog_data.hpp identify ACDevkit/Kerosene as
their upstream source. Preserve the [Kerosene MIT notice](LICENSE.kerosene).
That notice covers the applicable upstream contribution. See the upstream
third-party credits for data maintained under separate terms.

The generator comment in sdk/include/vise_natives.hpp credits
[ragetools/vi-natives](https://rage.tools/#/gta6/natives) and reditec
(SparkIV / OpenRage). Vise Forge does not have the exact licensed input
snapshot for that generated table. The same attribution appears in the upstream profile at
profiles/natives.1.0.2.1.json. The Vise Forge release branch uses the verified
files only as external local inputs. This is a scope decision for the release
branch. The recorded attribution establishes a third-party source. The review
found no specific license conflict or takedown for these files. GitHub's fork
feature for public upstream content is covered by its
[Terms of Service, section D.5](https://docs.github.com/en/site-policy/github-terms/github-terms-of-service#5-license-grant-to-other-users).
That grant concerns use within GitHub. Separate redistribution of the mappings
or binaries needs its own rights basis. Build-specific observations and native
inspection code have separate provenance from the imported names.

The explosion-tag and small object compatibility headers are kept under the VISE upstream MIT notice. They describe numeric enum and engine-interface observations along with VISE lookup code. The externally supplied ped catalog used by the object helper keeps its separate Kerosene attribution. The broader vehicle and landmark catalogs remain local build inputs alongside the generated native mapping, ped and wardrobe headers.

## 0.9.10 integration

The upstream parent is 331c34c436040ece900668ce9da5e3d89cd6210f. Keep both project MIT notices, the [ViceHook notice](docs/licenses/vicehook.txt), the Kerosene notice and the ImGui license from the actual configured dependency. Luau and optional test plugins are excluded from the six-component candidate. Do not equate public availability with permission to redistribute data or generated bindings. The five materialized headers and two game profiles remain outside the checked-out source tree. The upstream parent contains historical blobs and the local candidate includes the two profiles and compiled code. Review those rights and third-party material throughout the reachable history before publishing either the branch or a binary.
