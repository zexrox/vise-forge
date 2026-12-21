#include <vise_startup_vfs.h>
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>

#include <vise/offline_core.hpp>
#include <vise.hpp>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string_view>

namespace {

struct SmokeLogState {
    int saw_scan = 0;
    int saw_stream_scan = 0;
    int saw_defer = 0;
    int saw_stream_defer = 0;
    int saw_unload = 0;
    int saw_interrupted_scan = 0;
};

void smoke_log(void* ctx, vise_log_level_t /*level*/, vise_str_view_t message) noexcept {
    auto* st = static_cast<SmokeLogState*>(ctx);
    const std::string_view text = message.data ? vise::view(message) : std::string_view{};
    if (text.find("[vise-vfs] initial scan") != std::string_view::npos) {
        ++st->saw_scan;
    }
    if (text.find("[vise-vfs] initial stream scan") != std::string_view::npos) {
        ++st->saw_stream_scan;
    }
    if (text.find("[vise-vfs] deferring fiDevice hook") != std::string_view::npos ||
        text.find("[vise-vfs] standby: 0 loose overrides") != std::string_view::npos) {
        ++st->saw_defer;
    }
    if (text.find("[vise-vfs] deferring stream hook") != std::string_view::npos ||
        text.find("[vise-vfs] standby: 0 stream assets") != std::string_view::npos) {
        ++st->saw_stream_defer;
    }
    if (text.find("[vise-vfs] unloaded cleanly") != std::string_view::npos) {
        ++st->saw_unload;
    }
    if (text.find("discarded loose overrides") != std::string_view::npos) {
        ++st->saw_interrupted_scan;
    }
    if (!text.empty()) {
        std::fwrite(text.data(), 1, text.size(), stdout);
        std::fputc('\n', stdout);
    }
}

int fail(const char* reason) {
    std::fprintf(stderr, "vise_vfs_offline_smoke FAIL: %s\n", reason);
    return 1;
}

namespace fs = std::filesystem;

// Fail after both scans but before the runtime can be published.
vise_status_t VISE_CALL reject_tick(void* ctx, vise_tick_fn, void*, vise_handle_t*) {
    ++*static_cast<unsigned*>(ctx);
    return VISE_ERR_UNAVAILABLE;
}

int run(HMODULE mod, const fs::path& root) {

    auto entry = reinterpret_cast<vise_plugin_entry_fn>(
        GetProcAddress(mod, "vise_plugin_init"));
    auto shutdown = reinterpret_cast<vise_plugin_shutdown_fn>(
        GetProcAddress(mod, "vise_plugin_shutdown"));
    if (entry == nullptr || shutdown == nullptr) {
        return fail("missing vise_plugin_init or vise_plugin_shutdown export");
    }

    auto ready = reinterpret_cast<vise_vfs_filesystem_ready_fn>(
        GetProcAddress(mod, "vise_vfs_on_filesystem_ready_v1"));
    auto query = reinterpret_cast<vise_vfs_startup_query_fn>(
        GetProcAddress(mod, VISE_VFS_STARTUP_QUERY_V1));
    if (vise_vfs_discover_startup_v1(nullptr) ||
        vise_vfs_discover_startup_v1(query) != ready) {
        return fail("startup ABI discovery or legacy compatibility");
    }
    if (!ready || ready() != VISE_VFS_NO_RUNTIME) {
        return fail("early notification before plugin startup");
    }

    const auto mods = root / "mods";
    const auto file = mods / "common" / "sample.meta";
    fs::create_directories(file.parent_path());
    if (!(std::ofstream(file) << "override")) return fail("create override fixture");
    unsigned rejected = 0;
    vise_host_api_v1 host{};
    host.size = sizeof(host);
    host.abi_major = VISE_ABI_MAJOR;
    host.abi_minor = VISE_ABI_MINOR;
    host.ctx = &rejected;
    host.register_tick = &reject_tick;
    vise_plugin_info_v1 info{};
    const auto interrupted = entry(&host, &info);
    if (interrupted != VISE_ERR_UNAVAILABLE || rejected != 1 || ready() != VISE_VFS_NO_RUNTIME) {
        shutdown(&host);
        return fail("interrupted startup published a runtime or hid the tick error");
    }

    // Retry in the same loaded module. The offline host has no game device.
    // A valid mapping must report unavailable rather than active or empty.
    SmokeLogState logs{};
    {
        vise::offline::Core core(&smoke_log, &logs, false);
        vise::offline::Core::Plugin session(core);

        if (session.start(entry, shutdown) != VISE_OK) {
            return fail("plugin start returned non-OK status");
        }
        if (session.info() == nullptr || vise::view(session.info()->name) != "vise-vfs") {
            session.stop();
            return fail("unexpected plugin metadata name");
        }

        const auto result = ready();
        if (result != VISE_VFS_UNAVAILABLE || ready() != result) {
            session.stop();
            return fail("unexpected offline filesystem ready result");
        }
        for (int i = 0; i < 65; ++i) {
            if (core.dispatch(1.0 / 60.0) != VISE_OK) {
                session.stop();
                return fail("core.dispatch failed during offline tick");
            }
            if (session.faulted()) {
                session.stop();
                return fail("plugin faulted during offline tick");
            }
        }

        session.stop();
        if (ready() != VISE_VFS_NO_RUNTIME) return fail("notification after shutdown");
    }

    if (logs.saw_scan != 1) {
        return fail("expected initial scan log");
    }
    if (logs.saw_stream_scan != 1) {
        return fail("expected initial stream scan log");
    }
    if (logs.saw_defer != 1) {
        return fail("expected deferred hook log in offline host");
    }
    if (logs.saw_stream_defer != 1) {
        return fail("expected deferred stream hook log in offline host");
    }
    if (logs.saw_unload != 1) {
        return fail("expected clean shutdown log");
    }

    // Neither a missing root nor a regular file in its place may retain the
    // last session's mapping. A repaired root must be scanned again.
    vise::offline::Core core(&smoke_log, &logs, false);
    vise::offline::Core::Plugin session(core);
    const auto restart = [&](vise_vfs_startup_result expected) {
        if (session.start(entry, shutdown) != VISE_OK) return false;
        const bool ok = ready() == expected && ready() == expected &&
                        core.dispatch(1.0 / 60.0) == VISE_OK && !session.faulted();
        session.stop();
        return ok && ready() == VISE_VFS_NO_RUNTIME;
    };
    fs::remove_all(mods);
    if (!restart(VISE_VFS_NO_OVERRIDES)) return fail("missing mods root");
    if (!(std::ofstream(mods) << "invalid")) return fail("create invalid root");
    if (!restart(VISE_VFS_NO_OVERRIDES)) return fail("invalid mods root");
    fs::remove(mods);
    fs::create_directories(file.parent_path());
    if (!(std::ofstream(file) << "restored")) return fail("repair override");
    HANDLE held = CreateFileW(file.parent_path().c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING,
                              FILE_FLAG_BACKUP_SEMANTICS, nullptr);
    if (held == INVALID_HANDLE_VALUE) return fail("lock fixture directory");
    const bool interrupted_scan = restart(VISE_VFS_UNAVAILABLE);
    CloseHandle(held);
    if (!interrupted_scan || logs.saw_interrupted_scan != 1) return fail("interrupted scan status");
    if (!restart(VISE_VFS_UNAVAILABLE)) return fail("retry after repair");
    if (logs.saw_unload != 5 || logs.saw_interrupted_scan != 1) return fail("shutdown or rescan after repair");
    return 0;
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 2 || !argv[1][0]) return fail("missing path to vise-vfs.asi");
    // The plugin scans relative to its module. Never modify the supplied build tree.
    const auto root = fs::temp_directory_path() /
        ("vise-vfs-smoke-" + std::to_string(GetCurrentProcessId()) + "-" + std::to_string(GetTickCount64()));
    if (!fs::create_directory(root)) return fail("create private plugin directory");
    const auto plugin = root / "vise-vfs.asi";
    fs::copy_file(argv[1], plugin);
    HMODULE mod = LoadLibraryW(plugin.c_str());
    const int status = mod ? run(mod, root) : fail("load private vise-vfs.asi");
    if (mod && !FreeLibrary(mod)) return fail("unload private vise-vfs.asi");
    fs::remove_all(root);
    if (!status) std::puts("vise_vfs_offline_smoke PASS");
    return status;
}
