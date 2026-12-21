# Add-on session index

Vehicle Forge lists installed vehicles in `addons.tsv`. Vise Forge reads that list to build **Installed Add-ons**. A row describes a menu entry. Only native registration checks can tell whether the game recognizes the model.

## Which file wins

[Vehicle Forge](https://github.com/zexrox/vehicle-forge/blob/main/vehicle_runtime/library.py) validates installed packages and replaces the index with a staged UTF-8 file in the selected profile. Use the [runner process's local data root](https://github.com/zexrox/vehicle-forge/blob/main/vehicle_runtime/reference_host.py). It can differ from the desktop user's default.

1. The [reader](../plugins/vise-menu/src/addon_index.hpp) tries `%LOCALAPPDATA%/VehicleForge/addons.tsv` first. An empty file clears the list even if a legacy index still exists.
2. Only a missing current file allows `%LOCALAPPDATA%/VehicleSDKStudio/addons.tsv`. An unreadable or malformed current file never triggers fallback. The reader requires a regular file and rejects a directory or symlink at the file path. No field in a row supplies a path.
3. The [menu](../plugins/vise-menu/src/trainer.cpp) takes one snapshot on first use. Lighting can read it before the spawner opens. Rebuild startup with the runner closed and restart to pick up changes.

## Row format

Write one record per line with exactly two literal tabs and no header or byte order mark. The reader accepts LF, CRLF and a final record without a line ending.

| Field | Rule |
| --- | --- |
| Model ID | Current IDs match `[a-z][a-z0-9_]{1,47}`. Legacy files also allow one-character IDs and a leading digit or underscore, matching `[a-z0-9_]{1,48}`. |
| Model hash | Exactly 16 lowercase hex digits, including leading zeroes. The value must be nonzero and match the low 64 bits of MurmurHash3 x64 128 with seed 0 over the ID bytes. See [writer](https://github.com/zexrox/vehicle-forge/blob/main/studio/project.py) and [reader](../plugins/vise-menu/src/natives.hpp). |
| Display name | Vehicle Forge normalizes whitespace, adds the manufacturer if needed and keeps up to 100 Unicode code points. The reader accepts up to 400 UTF-8 bytes, rejects empty or all-space names and excludes ASCII controls and DEL. |

These synthetic rows show a multibyte name and a hash with a leading zero. Each `\t` below represents one tab.

~~~text
demo_car\ta08c47f194b094ce\tExample Coupé
demo_delivery_van_18\t0a7231da7fee86ff\tExample Van
~~~

Vehicle Forge rejects duplicate model hashes when discovering installed packages. The reader keeps valid rows in file order, including repeats. Two rows for `demo_car` with different labels show the vehicle twice and consume two slots. The startup comparison counts that ID once.

## Reading the result

The reader stops at **256 valid rows**. Invalid rows before the limit are skipped. For example, dropping the leading zero from the second hash above leaves only the first entry and produces `partial`. See [operator messages](OPERATOR.md#installed-add-ons-messages) for recovery.

| Result | Meaning |
| --- | --- |
| `missing` | Neither file exists. |
| `unreadable` | The reader cannot use the local root or selected file. A read error discards any rows already collected. |
| `invalid` | Every row failed validation. |
| `partial` | The reader kept valid rows and skipped at least one invalid row. |
| `mismatch` | The complete, error-free list and a usable startup manifest contain different sets of model IDs. Even an empty index can disagree with a nonempty manifest. |
| `empty` | The file contains no rows and the reader found no mismatch. |
| `ready` | The reader kept at least one row and found no errors or mismatch. The comparison may have been skipped. |

`VISE_STARTUP_RESOURCES` names a separate manifest. Comparison requires an absolute path to a regular file of at most 128,000 bytes and a nonempty set of current IDs with complete resource names and verified filename-derived identity hashes. This comparison checks the manifest, not resource payload bytes. Each ID needs base, `_hi` and `_mid` fragments and `_vehicleinfostr` metadata. `_handlinginfo` is optional. Duplicate filenames, conflicting stems, missing or extra resources prevent comparison. A legacy-only ID also prevents comparison.

Exactly 256 valid rows at EOF can still prove a mismatch. If bytes remain after the limit, the reader skips the comparison. Matching IDs alone cannot establish that the underlying resources are current.

## Compatible changes

Keep the three fields and their meanings stable. Appending a fourth column puts a tab in the name and invalidates the row. Keep optional metadata outside this file. For a schema change, agree on versioning, fallback and rollback with [Vehicle Forge](https://github.com/zexrox/vehicle-forge/blob/main/docs/API.md) first. Test the current and proposed readers against synthetic output before changing the writer.

The [portable tests](../plugins/vise-menu/tests/portable_logic_tests.cpp) include the two fixed examples above. After a [Release build](BUILD.md), run `ctest --test-dir build -C Release -R vise.offline.menu_portable_unit --no-tests=error --output-on-failure`.

### Independent companion check

Vehicle Forge `f0aaebe` produced an index through the current `library.refresh` from three synthetic installed packages in a selected custom workspace. The actual Vise Forge reader accepted all three rows in writer order, including both fixed examples and a 400-byte UTF-8 name. The package metadata and digests were checked by the companion library. The default AppData index was absent, confirming that the runner session's local data root is the interchange boundary. The portable suite also passed the missing, invalid, repeated-ID, complete-limit and capped-prefix checks. This is offline interoperability evidence; native registry and model unloading remain separately scoped.
