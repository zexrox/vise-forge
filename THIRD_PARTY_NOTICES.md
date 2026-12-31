# Third-party notices and scope

## Code, data and build inputs

The [Vise Forge MIT license](LICENSE) covers the fork's original additions.
Keep the [VISE MIT license](LICENSE.upstream), [example license](examples/cpp-telemetry-hud/LICENSE),
[credits](CREDITS.md) and the component notices below. The base is
[VISE v0.9.10](https://github.com/letilav0/VISE/tree/331c34c436040ece900668ce9da5e3d89cd6210f).
The fork adds file access, session and menu changes and player packaging.
Its MIT grant applies only to rights held by the respective licensors.

The [seven-file player packager](tools/Package-Forge.py) includes the five x64
programs, two profiles, a manifest and `licenses/`. Keep the whole directory
with the components. The checked-out branch omits the profiles and the
[five pinned headers](tools/native-headers.json). Git history includes the
upstream files. Compiled catalogs, readable profile data and the tracked
SDK must be assessed even when inputs are absent from a source snapshot.

## Native records

* The build profile `1.0.2.1.json` is VISE's build identification, validation,
  capabilities and hook description. The other profile `natives.1.0.2.1.json`
  contains name, hash and relative address for 6,829 handlers. Both match
  VISE's files after line-ending normalization. Neither embeds an executable.
* [reditec/SparkIV](https://github.com/reditec/SparkIV#license) is GPL-3.0-or-later.
  VISE credits its research. No SparkIV implementation is required by the
  [native generator](scripts/sync-vi-natives.py). All 6,829 hash/address pairs
  match [OpenRage's table](https://github.com/ragetools/openrage/blob/5f5c0d5dd4e38c6938434a289377b9694ededafc/assets/gta6_script_names/handlers.tsv).
  Preserve the [OpenRage MIT notice](docs/licenses/OpenRage.txt) and observe
  its [separate data credits](https://github.com/ragetools/openrage/blob/5f5c0d5dd4e38c6938434a289377b9694ededafc/LICENSE-third-party.md).
* VISE [imported](https://github.com/letilav0/VISE/commit/dd2e9677f6d661d430b79e30935560abd9774b1f)
  namespace, naming and confidence information from
  [ragetools/vi-natives](https://github.com/ragetools/vi-natives/tree/1d278b0c233ee26a23860238f3f943b5f5e86275).
  Those historical fields and OpenRage's table reproduce the native profile
  and `vise_natives.hpp` through VISE's generator, including VISE's corrections
  and aliases. Confidence informs editor suggestions in [Luau](sdk/luau/vise.d.luau).
  The release profile omits confidence, signatures, descriptions and research
  narratives. Consult the [sync notes](docs/ragetools-sync.md), generated
  reports and patch history when reviewing source redistribution.
* The rights in the VISE implementation, factual identifiers, the editorial
  selection of tentative names and any rights in a compiled database are
  distinct. No blanket license for the complete name collection was found
  in that snapshot. Confirm the basis for reusing the collection before
  redistribution. The type attribution to modpapi is limited to its contribution.

## Menu and runtime

* Preserve [Kerosene](LICENSE.kerosene), [ViceHook](docs/licenses/vicehook.txt),
  [picture reader notices](plugins/vise-menu/PREVIEW_NOTICES.md) and
  [runtime and catalog notices](docs/licenses/Runtime.txt). These include
  bcpack-rs, silicon-rans, the NativeDB and landmark credits and changes,
  Vice Viewer VI software, menyoo-dx12 and the OpenVI-CE notice.
* VISE's vehicle and landmark headers cite its build observations. The ped
  and wardrobe tables derive from Kerosene. The [ped generator](https://github.com/ACDevkit/Kerosene/blob/61d9170/tools/gen_ped_categories.py)
  uses a name list from [Vice Viewer VI](https://github.com/rpfexplorer/ViceViewerVI#credits).
  [OpenVI-CE (GTA6-StringsDatabase)](https://github.com/OpenVI-CE-Team/GTA6-StringsDatabase)
  reserves rights in its database. Retain its [notice](https://github.com/OpenVI-CE-Team/GTA6-StringsDatabase/blob/main/NOTICE).
  Its [license](https://github.com/OpenVI-CE-Team/GTA6-StringsDatabase/blob/main/LICENSE)
  requires written permission for uses of its protected material beyond
  GitHub's grant. Verify downstream scope for the selected identifiers.
  No original name-list file is packaged. The menu also uses model, weapon,
  object and part identifiers via Kerosene and research from
  [shyncf-source](https://github.com/shyncf-source/gta6-runtime-hashes#licence)
  on POIs and scenarios. Its research credit grants no rights in game texts.
* VISE credits [GTAVMenuBase](https://github.com/ikt32/GTAVMenuBase/blob/master/LICENSE)
  for layout inspiration and [QuicksilverVI](https://github.com/ApolloVulpez/QuicksilverVI)
  for a technique and address discoveries. Treat historical license labels
  as historical. The former currently uses MPL 2.0 and the latter restricts
  redistribution of its software. No release or source files from these two
  projects are supplied as components.
* [Dear ImGui 1.91.6](LICENSE.imgui.txt) embeds the
  [ProggyClean font](docs/licenses/ProggyClean.txt) in the core and menu.
  The build omits optional Luau, developer hosts and diagnostic plugins.
  Example and fixture assets remain in the source history.
* Keep the [C++ standard library notice](docs/licenses/MicrosoftSTL.txt).
  The Microsoft [Windows SDK](https://learn.microsoft.com/en-us/legal/windows-sdk/license)
  and [Visual Studio](https://visualstudio.microsoft.com/license-terms/vs2026-ga-community/)
  have distinct terms for runtime code. Review the [SDK list](https://learn.microsoft.com/en-us/legal/windows-sdk/redist)
  and [Visual Studio list](https://learn.microsoft.com/en-us/visualstudio/releases/vs18/redistribution)
  for the applicable build. The package supplies only linked release output.
  No toolchain or separate runtime package is included.

## Windows archive with engine synthesis

The combined menu plugin includes the GPL-3.0-only Vehicle Forge engine model by Qurt23 and Vehicle Forge contributors. Keep the GPL text in licenses/VehicleForge.txt and the component notices alongside the runtime. The fork's MIT terms continue to cover its MIT sources. The corresponding [build sources](https://github.com/zexrox/vise-forge/releases/download/v0.9.10-forge.19/Vise-Forge-0.9.10-forge.19-source.zip) include the matching engine inputs and instructions. See [pinned upstream inputs](docs/EXTERNAL_NATIVE_INPUTS.md) and the [runtime notice](docs/licenses/Runtime.txt).
