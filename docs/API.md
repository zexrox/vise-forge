# Startup API v1

The public C declaration lives in [vise_startup_vfs.h](../sdk/include/vise_startup_vfs.h). Include the companion vise.h and use VISE_CALL. Never copy a function pointer across module lifetimes.

1. Query an already initialized module by VISE_VFS_STARTUP_QUERY_V1. Keep the module loaded for all calls.
2. Pass the query to vise_vfs_discover_startup_v1. A null result indicates no compatible table. The helper validates the size and version.
3. Invoke filesystem_ready only if the host owns a verified filesystem barrier after device initialization and before startup readers. Calling from the main thread alone does not meet the contract. Do not invoke under loader lock.
4. Keep normal initialization available when the host cannot supply this barrier. Ensure acquired references and callbacks have completed before unloading.

| Result | Interpretation |
|---|---|
| VISE_VFS_NO_RUNTIME | Runtime unavailable |
| VISE_VFS_NO_OVERRIDES | No overrides requested |
| VISE_VFS_ACTIVE | Provider active |
| VISE_VFS_UNAVAILABLE | Startup installation unavailable |

This optional interface and the host dispatcher have different responsibilities. A successful notification does not prove installation, model registration or gameplay. See [integration](FORGE_ARCHITECTURE.md) and [profile preparation](BUILD.md).

## Read-only capability probe

Compile this C++ snippet with the public SDK include directory. It only inspects an already resolved query supplied by a trusted module owner.

~~~cpp
#include <vise_startup_vfs.h>
bool has_ready_callback(vise_vfs_startup_query_fn query) {
    return vise_vfs_discover_startup_v1(query) != nullptr;
}
~~~

Do not invoke the result from a render callback. The dispatcher must retain the plugin until notification and all native operations have finished.

## Session index · internal

The [add-on session index](SESSION_INDEX.md) defines the UTF-8 `addons.tsv` exchange between Vehicle Forge and the menu, including path precedence, validation, duplicate handling and compatible changes. Never treat the list as executable input or a substitute for native registry queries.
