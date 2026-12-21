#include <optional>
#include "phase2_probe.hpp"
#include "provider_session.hpp"
#include <atomic>
#include <thread>
#include "stream_index.hpp"
#include "vfs_config.hpp"
#include "vfs_device_wrapper.hpp"
#include "vfs_index.hpp"

#include <array>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <Windows.h>
#include <share.h>
#endif
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace {

int g_failures = 0;

void check(bool cond, const char* msg) {
    if (!cond) {
        std::fprintf(stderr, "FAIL: %s\n", msg);
        ++g_failures;
    }
}

void test_provider_session() {
    vise_vfs::ProviderSession session;
    std::atomic<int> winners{0};
    std::vector<std::thread> publishers;
    for (int i = 0; i < 8; ++i) {
        publishers.emplace_back([&] {
            if (session.begin_publication()) ++winners;
        });
    }
    for (auto& publisher : publishers) publisher.join();
    check(winners == 1, "only one publisher can start");
    check(!session.acquire(), "prefix setup still pending");
    session.finish_publication(true);
    auto attributes = session.acquire();
    std::weak_ptr<const vise_vfs::ProviderSession::LeaseToken> observer = attributes;
    auto selected = session.acquire();
    check(bool(selected), "select after publication");
    std::thread shutdown([&] { session.stop_acquisitions(); });
    shutdown.join();
    check(!session.acquire(), "reject new users during shutdown");
    check(!session.adapter_drained(), "selected provider before Open still held");
    auto stream = selected;
    selected.reset();
    check(!session.adapter_drained(), "open stream holds provider");
    std::thread close([lease = std::move(stream)]() mutable { lease.reset(); });
    close.join();
    check(!session.wait_for_adapter_drain(std::chrono::milliseconds(1)),
          "attributes still in use after stream closure");
    auto waiter = std::async(std::launch::async, [&] {
        return session.wait_for_adapter_drain(std::chrono::seconds(2));
    });
    attributes.reset();
    check(waiter.get() && session.adapter_drained(), "last attribute reader released");
    check(observer.expired(), "drain prevents reacquisition through a weak lease");
    check(!session.begin_publication(), "no reactivation after shutdown");

    vise_vfs::ProviderSession interrupted;
    check(interrupted.begin_publication(), "start interrupted publication");
    interrupted.stop_acquisitions();
    check(!interrupted.adapter_drained(), "shutdown waits for publication");
    interrupted.finish_publication(true);
    check(interrupted.adapter_drained() && !interrupted.acquire(), "stop wins over publish");

    vise_vfs::ProviderSession failed;
    check(failed.begin_publication(), "start failed publication");
    failed.finish_publication(false);
    check(!failed.acquire() && failed.adapter_drained(), "failed provider stays unavailable");
}

void test_path_normalization() {
    std::string key;

    check(vise_vfs::normalize_vfs_path("common:/data/handling.meta", key) &&
              key == "common:/data/handling.meta",
          "basic common:/ path");

    check(vise_vfs::normalize_vfs_path("COMMON:\\DATA\\Levels\\Americas\\dlclist.xml", key) &&
              key == "common:/data/levels/americas/dlclist.xml",
          "case-insensitive backslash normalization");

    check(vise_vfs::normalize_vfs_path("platform:///data//ui/./loose/map.xml", key) &&
              key == "platform:/data/ui/loose/map.xml",
          "repeated slash and dot segment normalization");

    check(vise_vfs::normalize_vfs_path("g:\\common.rpf", key) &&
              key == "g:/common.rpf",
          "game drive g:/ normalization");

    check(vise_vfs::normalize_vfs_path("dlc_custom_01:/x64/vehicles.rpf", key) &&
              key == "dlc_custom_01:/x64/vehicles.rpf",
          "custom dlc mount normalization");

    // Traversal & malformed rejections
    check(!vise_vfs::normalize_vfs_path("common:/data/../secret.xml", key),
          "reject .. traversal");
    check(!vise_vfs::normalize_vfs_path("common:/..", key),
          "reject root .. traversal");
    check(!vise_vfs::normalize_vfs_path("common:/", key),
          "reject empty subpath");
    check(!vise_vfs::normalize_vfs_path("no_colon/path.xml", key),
          "reject path without mount colon");
    check(!vise_vfs::normalize_vfs_path(":/leading_colon.xml", key),
          "reject empty mount name");
    check(!vise_vfs::normalize_vfs_path("bad mount:/file.xml", key),
          "reject whitespace in mount name");
    check(!vise_vfs::normalize_vfs_path("common:/data/bad:colon.xml", key),
          "reject secondary colon in subpath");
    check(!vise_vfs::normalize_vfs_path(std::string_view("common:/data/a\0b.xml", 19), key),
          "reject embedded NUL byte");
}

void test_config_parser() {
    const vise_vfs::VfsConfig defaults{};
    check(defaults.enabled, "default cfg.enabled == true");
    check(defaults.enable_stream_overrides, "default cfg.enable_stream_overrides == true");
    check(defaults.mods_dir == "mods", "default cfg.mods_dir == mods");
    check(defaults.stream_dir == "mods/stream", "default cfg.stream_dir == mods/stream");

    const char* sample = R"(
# VISE VFS config
[vfs]
enabled = true
enable_stream_overrides = false
mods_dir = "custom_mods"
stream_dir = 'custom_mods/stream_assets'
log_redirects = yes ; verbose
log_first_hits = false
allow_rpf_overrides = 0
max_files = 1024
)";
    const auto cfg = vise_vfs::parse_config_text(sample);
    check(cfg.enabled, "cfg.enabled == true");
    check(!cfg.enable_stream_overrides, "cfg.enable_stream_overrides == false");
    check(cfg.mods_dir == "custom_mods", "cfg.mods_dir parsed with quotes stripped");
    check(cfg.stream_dir == "custom_mods/stream_assets", "cfg.stream_dir parsed with quotes stripped");
    check(cfg.log_redirects, "cfg.log_redirects == true");
    check(!cfg.log_first_hits, "cfg.log_first_hits == false");
    check(!cfg.allow_rpf_overrides, "cfg.allow_rpf_overrides == false");
    check(cfg.max_files == 1024u, "cfg.max_files == 1024");
}

void test_stock_fallback() {
    namespace fs = std::filesystem;
    using namespace vise_vfs;
    const auto root = fs::temp_directory_path() /
        ("vise-fallback-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    if (!fs::create_directory(root)) { check(false, "create private fallback fixture"); return; }
    const auto mods = root / "mods";
    const auto file = mods / "common" / "sample.meta";
    const auto original = root / "stock.meta";
    std::ofstream(original) << "stock";
    VfsIndex index;
    FiDeviceObject stock{}, loose{};
    const char* name = "COMMON:/sample.meta";
    auto expect = [&](bool redirect, const char* scenario) {
        unsigned calls = 0;
        const auto before = index.counters().redirect_hits;
        auto* device = select_device(index, &loose, name, 1, [&](const char* path, uint8_t mode) {
            ++calls;
            check(path == name && mode == 1, "preserve stock filename and mode");
            return &stock;
        });
        check(device == (redirect ? &loose : &stock) && calls == (redirect ? 0u : 1u), scenario);
        check(index.counters().redirect_hits == before + redirect, "count only selected overrides");
        std::string local, bytes;
        if (device == &loose) check(index.resolve(name, local), "resolve chosen override");
        const auto selected = device == &stock ? original : fs::path(std::u8string_view(
            reinterpret_cast<const char8_t*>(local.data()), local.size()));
        std::ifstream(selected) >> bytes;
        check(bytes == (redirect ? "override" : "stock"), "read expected bytes on selected route");
    };

    check(!index.scan(mods).root_exists, "missing override directory");
    expect(false, "missing root selects stock");
    std::ofstream(mods) << "not a directory";
    check(!index.scan(mods).root_exists, "reject file as mods directory");
    expect(false, "invalid root selects stock");
    fs::remove(mods);
    fs::create_directories(file.parent_path());
    std::ofstream(file) << "override";
    check(index.scan(mods).file_count == 1, "install one loose override");
    expect(true, "select readable override");
    fs::remove(file);
    expect(false, "removed override selects stock before rescan");
    auto* write = select_device(index, &loose, name, 0,
                                [&](const char*, uint8_t) { return &stock; });
    check(write == &loose, "do not redirect writes to stock on a read failure");
    fs::create_directory(file);
    expect(false, "directory replacing file selects stock");
    fs::remove(file);
    std::ofstream(file) << "override";
#ifdef _WIN32
    auto* locked = _wfsopen(file.c_str(), L"rb", _SH_DENYRW);
    check(locked != nullptr, "hold an exclusive read lock on override");
    if (locked) {
        expect(false, "unopenable override selects stock");
        std::fclose(locked);
    }
#endif
    expect(true, "restored file recovers without a rescan");
#ifdef _WIN32
    // Use an actual sharing violation, without changing permissions. Both
    // scanners encounter a directory they cannot enumerate under the root.
    const auto blocked = mods / "zlocked";
    fs::create_directory(blocked);
    std::ofstream(blocked / "second.zft") << "second";
    StreamIndex stream;
    check(index.scan(mods).file_count == 2 && stream.scan(mods).file_count == 2,
          "both indexes start populated");
    check(stream.bind_entry(0, 1, 7, 123, 456, true), "bind before interrupted scan");
    const auto generation = stream.generation();
    HANDLE held = CreateFileW(blocked.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING,
                              FILE_FLAG_BACKUP_SEMANTICS, nullptr);
    check(held != INVALID_HANDLE_VALUE, "lock fixture subdirectory");
    if (held != INVALID_HANDLE_VALUE) {
        const auto partial = index.scan(mods);
        const auto interrupted = stream.scan(mods);
        CloseHandle(held);
        check(partial.scan_failed && !partial.file_count && !partial.mount_count &&
                  !partial.total_bytes && !index.has_active_overrides(),
              "failed walk discards loose files and mounts");
        expect(false, "stock selected after interrupted scan");
        check(interrupted.scan_failed && !interrupted.file_count && !interrupted.total_bytes &&
                  !stream.has_bound_entries() && !stream.lookup_by_hash32(7, 123) &&
                  !stream.lookup_by_hash64(7, 456) && stream.generation() != generation,
              "failed walk discards stream entries and invalidates old bindings");
        check(index.scan(mods).file_count == 2 && stream.scan(mods).file_count == 2 &&
                  !index.stats().scan_failed && !stream.stats().scan_failed,
              "both indexes recover after the subdirectory is accessible");
        expect(true, "override restored on successful rescan");
    }
#endif
    fs::remove_all(mods);
    const auto empty = index.scan(mods);
    check(!empty.file_count && !empty.mount_count && !index.has_active_overrides(),
          "failed rescan clears all stale mount entries");
    expect(false, "missing package stays on stock after rescan");
    fs::remove_all(root);
}

void test_directory_scan_and_hot_rescan() {
    const auto tmp = std::filesystem::temp_directory_path() / "vise_vfs_unit_mods_test";
    std::error_code ec;
    std::filesystem::remove_all(tmp, ec);

    std::filesystem::create_directories(tmp / "common" / "data" / "levels" / "americas", ec);
    std::filesystem::create_directories(tmp / "platform" / "data", ec);
    std::filesystem::create_directories(tmp / "g", ec);

    {
        std::ofstream(tmp / "README.txt") << "ignored root file\n";
        std::ofstream(tmp / "common" / "data" / "handling.meta") << "<CHandlingDataMgr/>";
        std::ofstream(tmp / "common" / "data" / "levels" / "americas" / "dlclist.xml") << "<SMandatoryPacksData/>";
        std::ofstream(tmp / "platform" / "data" / "events.ymt") << "ymt";
        std::ofstream(tmp / "g" / "common.rpf") << "rpf9";
    }

    vise_vfs::VfsIndex index;
    auto stats = index.scan(tmp, 1024u, true);
    check(stats.root_exists, "scan found root");
    check(stats.file_count == 4u, "scan indexed 4 loose overrides (ignoring root README.txt)");
    check(stats.mount_count == 3u, "scan discovered 3 mounts (common, g, platform)");

    std::string resolved;
    check(index.has_override("COMMON:\\DATA\\HANDLING.META"), "has_override matches case-insensitively");
    check(index.resolve("common:/data/handling.meta", resolved) &&
              resolved.find("handling.meta") != std::string::npos,
          "resolve returns local disk path");
    check(!index.has_override("common:/data/unmodded_stock.meta"),
          "non-overridden path returns false");
    check(index.has_override("g:/common.rpf"), "g:/ rpf override indexed when enabled");

    // Toggle off -> lookups return false without losing index
    index.set_enabled(false);
    check(!index.has_override("common:/data/handling.meta"), "disabled VFS returns false");
    index.set_enabled(true);
    check(index.has_override("common:/data/handling.meta"), "re-enabled VFS returns true");

    // Disable RPF overrides + hot-rescan
    stats = index.scan(tmp, 1024u, false);
    check(stats.file_count == 3u && stats.skipped_rpf_files == 1u,
          "hot-rescan skips .rpf when allow_rpf_overrides=false");
    check(!index.has_override("g:/common.rpf"), "rpf override removed after rescan");

    // Counters check
    const auto cnt = index.counters();
    check(cnt.lookups_total >= 4u && cnt.redirect_hits >= 3u,
          "lookup and hit counters incremented");

    std::filesystem::remove_all(tmp, ec);
}

// Mock fiDeviceLocal backend for testing all 81 slots + path rewriting
struct MockLocalRecorder {
    std::string last_open_path;
    std::string last_bulk_path;
    std::string last_attr_path;
    std::string last_size_path;
    std::string last_rename_from;
    std::string last_rename_to;
    std::string last_log_vfs;
    std::string last_log_local;
    uint64_t handle_read_calls = 0u;
    uint64_t fix_rel_calls = 0u;
    int redirect_log_calls = 0;
};

MockLocalRecorder g_mock{};

uint64_t mock_open_ex(vise_vfs::FiDeviceObject*, const char* path, uint8_t, uint32_t, uint32_t) {
    g_mock.last_open_path = path ? path : "";
    return 0x1234u;
}

uint64_t mock_open_bulk(vise_vfs::FiDeviceObject*, const char* path, uint64_t* out_ptr) {
    g_mock.last_bulk_path = path ? path : "";
    if (out_ptr != nullptr) {
        *out_ptr = 0u;
    }
    return 0x5678u;
}

int32_t mock_read(vise_vfs::FiDeviceObject*, uint64_t handle, void*, int32_t count) {
    ++g_mock.handle_read_calls;
    return (handle == 0x1234u) ? count : -1;
}

uint8_t mock_rename(vise_vfs::FiDeviceObject*, const char* from, const char* to) {
    g_mock.last_rename_from = from ? from : "";
    g_mock.last_rename_to = to ? to : "";
    return 1u;
}

uint64_t mock_get_file_size(vise_vfs::FiDeviceObject*, const char* path) {
    g_mock.last_size_path = path ? path : "";
    return 4096u;
}

uint32_t mock_get_attributes(vise_vfs::FiDeviceObject*, const char* path) {
    g_mock.last_attr_path = path ? path : "";
    return 0x20u; // FILE_ATTRIBUTE_ARCHIVE
}

const char* mock_fix_relative_name(vise_vfs::FiDeviceObject*, char* dest, int32_t dest_size, const char* src) {
    ++g_mock.fix_rel_calls;
    if (dest != nullptr && dest_size > 0 && src != nullptr) {
        std::snprintf(dest, static_cast<std::size_t>(dest_size), "NATIVE:%s", src);
    }
    return dest;
}

const char* mock_debug_name(vise_vfs::FiDeviceObject*) {
    return "Local";
}

uint64_t mock_stub_slot(vise_vfs::FiDeviceObject*) {
    return 0u;
}

void mock_redirect_log(const char* vfs, const char* local, void*) {
    g_mock.last_log_vfs = vfs ? vfs : "";
    g_mock.last_log_local = local ? local : "";
    ++g_mock.redirect_log_calls;
}

void test_loose_device_vtable_routing() {
    g_mock = {};

    std::array<void*, vise_vfs::kFiDeviceVtableSlotCount> local_vt{};
    local_vt.fill(reinterpret_cast<void*>(&mock_stub_slot));
    local_vt[vise_vfs::fi_slot::kOpenEx]        = reinterpret_cast<void*>(&mock_open_ex);
    local_vt[vise_vfs::fi_slot::kOpenBulk]      = reinterpret_cast<void*>(&mock_open_bulk);
    local_vt[vise_vfs::fi_slot::kRead]          = reinterpret_cast<void*>(&mock_read);
    local_vt[vise_vfs::fi_slot::kRename]        = reinterpret_cast<void*>(&mock_rename);
    local_vt[vise_vfs::fi_slot::kGetFileSize]   = reinterpret_cast<void*>(&mock_get_file_size);
    local_vt[vise_vfs::fi_slot::kFixRelativeName] = reinterpret_cast<void*>(&mock_fix_relative_name);
    local_vt[vise_vfs::fi_slot::kGetAttributes]   = reinterpret_cast<void*>(&mock_get_attributes);
    local_vt[vise_vfs::fi_slot::kGetDebugName]    = reinterpret_cast<void*>(&mock_debug_name);

    vise_vfs::FiDeviceObject mock_local{local_vt.data()};

    vise_vfs::VfsIndex index;
    check(index.insert_override("common:/data/handling.meta", "F:/mods/common/data/handling.meta"),
          "insert synthetic override 1");
    check(index.insert_override("common:/data/handling.bak", "F:/mods/common/data/handling.bak"),
          "insert synthetic override 2");

    vise_vfs::LooseFileDevice loose;
    check(loose.bind(&mock_local, &index, &mock_redirect_log, nullptr),
          "LooseFileDevice::bind succeeded");

    auto* dev = loose.as_device();
    check(dev != nullptr && dev->vtable != nullptr, "wrapped device has valid vtable");

    // Debug name returns "ViseVfs"
    using DebugNameFn = const char* (*)(vise_vfs::FiDeviceObject*);
    auto get_name = reinterpret_cast<DebugNameFn>(dev->vtable[vise_vfs::fi_slot::kGetDebugName]);
    check(std::strcmp(get_name(dev), "ViseVfs") == 0, "GetDebugName returns ViseVfs");

    // GetAttributes rewrites path
    using GetAttrFn = uint32_t (*)(vise_vfs::FiDeviceObject*, const char*);
    auto get_attr = reinterpret_cast<GetAttrFn>(dev->vtable[vise_vfs::fi_slot::kGetAttributes]);
    check(get_attr(dev, "COMMON:\\data\\handling.meta") == 0x20u &&
              g_mock.last_attr_path == "F:/mods/common/data/handling.meta",
          "GetAttributes rewrote VFS path to local override");

    // OpenEx rewrites path + invokes redirect logger
    using OpenExFn = uint64_t (*)(vise_vfs::FiDeviceObject*, const char*, uint8_t, uint32_t, uint32_t);
    auto open_ex = reinterpret_cast<OpenExFn>(dev->vtable[vise_vfs::fi_slot::kOpenEx]);
    const uint64_t handle = open_ex(dev, "common:/data/handling.meta", 1u, 3u, 0x80u);
    check(handle == 0x1234u &&
              g_mock.last_open_path == "F:/mods/common/data/handling.meta" &&
              g_mock.redirect_log_calls == 1 &&
              g_mock.last_log_vfs == "common:/data/handling.meta",
          "OpenEx rewrote path and fired redirect log callback");

    // Handle-based Read inherits mock_read directly!
    using ReadFn = int32_t (*)(vise_vfs::FiDeviceObject*, uint64_t, void*, int32_t);
    auto read_fn = reinterpret_cast<ReadFn>(dev->vtable[vise_vfs::fi_slot::kRead]);
    check(dev->vtable[vise_vfs::fi_slot::kRead] == local_vt[vise_vfs::fi_slot::kRead] &&
              read_fn(dev, handle, nullptr, 512) == 512 &&
              g_mock.handle_read_calls == 1u,
          "Read slot inherited verbatim from fiDeviceLocal");

    // OpenBulk rewrites path
    using OpenBulkFn = uint64_t (*)(vise_vfs::FiDeviceObject*, const char*, uint64_t*);
    auto open_bulk = reinterpret_cast<OpenBulkFn>(dev->vtable[vise_vfs::fi_slot::kOpenBulk]);
    uint64_t ptr = 99u;
    check(open_bulk(dev, "common:/data/handling.meta", &ptr) == 0x5678u &&
              ptr == 0u &&
              g_mock.last_bulk_path == "F:/mods/common/data/handling.meta",
          "OpenBulk rewrote path cleanly");

    // Rename rewrites both source and destination paths
    using RenameFn = uint8_t (*)(vise_vfs::FiDeviceObject*, const char*, const char*);
    auto rename_fn = reinterpret_cast<RenameFn>(dev->vtable[vise_vfs::fi_slot::kRename]);
    check(rename_fn(dev, "common:/data/handling.meta", "common:/data/handling.bak") == 1u &&
              g_mock.last_rename_from == "F:/mods/common/data/handling.meta" &&
              g_mock.last_rename_to == "F:/mods/common/data/handling.bak",
          "Rename rewrote both paths");

    // FixRelativeName copies resolved local path into caller buffer
    using FixRelFn = const char* (*)(vise_vfs::FiDeviceObject*, char*, int32_t, const char*);
    auto fix_rel = reinterpret_cast<FixRelFn>(dev->vtable[vise_vfs::fi_slot::kFixRelativeName]);
    char dest[128]{};
    const char* fixed = fix_rel(dev, dest, static_cast<int32_t>(sizeof(dest)), "common:/data/handling.meta");
    check(fixed == dest && std::strcmp(dest, "F:/mods/common/data/handling.meta") == 0 &&
              g_mock.fix_rel_calls == 0u,
          "FixRelativeName wrote resolved local path directly for overridden file");
    const char* passthrough = fix_rel(dev, dest, static_cast<int32_t>(sizeof(dest)), "common:/data/unmodded.meta");
    check(passthrough == dest && std::strcmp(dest, "NATIVE:common:/data/unmodded.meta") == 0 &&
              g_mock.fix_rel_calls == 1u,
          "FixRelativeName delegates non-overridden path to native fiDeviceLocal");

    // GetFileSize rewrites path and passes through non-overridden path unchanged
    using GetSizeFn = uint64_t (*)(vise_vfs::FiDeviceObject*, const char*);
    auto get_size = reinterpret_cast<GetSizeFn>(dev->vtable[vise_vfs::fi_slot::kGetFileSize]);
    check(get_size(dev, "common:/data/handling.meta") == 4096u &&
              g_mock.last_size_path == "F:/mods/common/data/handling.meta",
          "GetFileSize rewrote overridden path");
    check(get_size(dev, "F:/raw/local.bin") == 4096u &&
              g_mock.last_size_path == "F:/raw/local.bin",
          "GetFileSize passed non-overridden local path through untouched");

    check(index.counters().device_calls_rewritten >= 6u,
          "device rewrite counter tracked all path rewrites");

    loose.unbind();
}

void test_stream_index_scan_and_lookup() {
    // Path parser & ignored file checks
    std::string stem;
    std::string ext;
    check(vise_vfs::parse_stream_relative_path(std::filesystem::path("vehicles") / "Banshee.ZFT", stem, ext) &&
              stem == "banshee" && ext == "zft",
          "parse_stream_relative_path lowercases stem and ext without dot");
    check(vise_vfs::parse_stream_relative_path(std::filesystem::path("props.hi.ZDR"), stem, ext) &&
              stem == "props.hi" && ext == "zdr",
          "parse_stream_relative_path handles multi-dot stems");
    check(!vise_vfs::parse_stream_relative_path(std::filesystem::path("..") / "escape.zft", stem, ext),
          "parse_stream_relative_path rejects .. traversal");
    check(!vise_vfs::parse_stream_relative_path(std::filesystem::path("vehicles") / ".." / "bad.zft", stem, ext),
          "parse_stream_relative_path rejects nested .. traversal");
    check(!vise_vfs::parse_stream_relative_path(std::filesystem::path(".hidden"), stem, ext),
          "parse_stream_relative_path rejects empty stem");
    check(!vise_vfs::parse_stream_relative_path(std::filesystem::path("README"), stem, ext),
          "parse_stream_relative_path rejects extensionless file");
    check(vise_vfs::is_ignored_stream_file("README", "txt"), "ignores README.txt");
    check(vise_vfs::is_ignored_stream_file("notes", ".MD"), "ignores .md");
    check(vise_vfs::is_ignored_stream_file("settings", "ini"), "ignores .ini");
    check(vise_vfs::is_ignored_stream_file("README", ""), "ignores extensionless README");
    check(!vise_vfs::is_ignored_stream_file("banshee", "zft"), "does not ignore .zft");

    // Recursive scan of a temporary mods/stream/ directory
    const auto tmp = std::filesystem::temp_directory_path() / "vise_vfs_unit_stream_test";
    const auto external_target = std::filesystem::temp_directory_path() / "vise_vfs_unit_stream_ext.zft";
    std::error_code ec;
    std::filesystem::remove_all(tmp, ec);
    std::filesystem::remove(external_target, ec);

    std::filesystem::create_directories(tmp / "vehicles", ec);
    std::filesystem::create_directories(tmp / "weapons" / "rifles", ec);

    {
        std::ofstream(tmp / "README.txt") << "Layer 2 stream folder readme\n";
        std::ofstream(tmp / "README") << "extensionless readme\n";
        std::ofstream(tmp / "vehicles" / "notes.md") << "# ignored markdown\n";
        std::ofstream(tmp / "vehicles" / "overrides.ini") << "[ignored]\n";
        std::ofstream(tmp / "vehicles" / "Banshee.ZFT") << "RSC8_BANSHEE";
        std::ofstream(tmp / "vehicles" / "banshee.ztd") << "RSC8_BANSHEE_TEX";
        std::ofstream(tmp / "weapons" / "rifles" / "w_ar_carbine.zdr") << "RSC8_CARBINE";
        std::ofstream(external_target) << "EXTERNAL_SYMLINK_TARGET";
    }

    // Attempt symlink creation (may be unprivileged on Windows; verify if supported)
    std::error_code sym_ec;
    std::filesystem::create_symlink(external_target, tmp / "vehicles" / "linked_car.zft", sym_ec);
    const bool symlink_created = !sym_ec;

    vise_vfs::StreamIndex index;
    const auto stats = index.scan(tmp, 1024u);
    check(stats.root_exists, "stream scan found root");
    check(stats.file_count == 3u, "stream scan indexed 3 streaming assets (ignoring README/md/ini)");
    check(stats.skipped_ignored == 4u, "stream scan counted 4 ignored files");
    if (symlink_created) {
        check(stats.skipped_symlinks == 1u, "stream scan rejected symlink for safety");
    }

    // Reject traversal, ignored extensions, and overlong paths in add_entry
    check(!index.add_entry("C:/mods/stream/../escape.zft", "escape", "zft"),
          "StreamIndex::add_entry rejects .. traversal");
    check(!index.add_entry("C:/mods/stream/README.txt", "README", "txt"),
          "StreamIndex::add_entry rejects ignored README.txt");
    check(!index.add_entry(std::string(vise_vfs::kStreamMaxPathBytes + 5u, 'a'), "long", "zft"),
          "StreamIndex::add_entry rejects overlong path");

    // Bind entries and verify O(1) lookup by (typeId, hash32) and (typeId, hash64)
    const auto entries = index.snapshot_entries();
    check(entries.size() == 3u, "snapshot_entries returned 3 entries");

    std::size_t idx_zft = entries.size();
    std::size_t idx_ztd = entries.size();
    std::size_t idx_zdr = entries.size();
    for (std::size_t i = 0u; i < entries.size(); ++i) {
        if (entries[i].stem == "banshee" && entries[i].ext == "zft") {
            idx_zft = i;
        } else if (entries[i].stem == "banshee" && entries[i].ext == "ztd") {
            idx_ztd = i;
        } else if (entries[i].stem == "w_ar_carbine" && entries[i].ext == "zdr") {
            idx_zdr = i;
        }
    }
    check(idx_zft < entries.size() && idx_ztd < entries.size() && idx_zdr < entries.size(),
          "parsed lowercase stems and extensions for all 3 scanned stream files");

    check(index.bind_entry(idx_zft, 10u, 7u, 0x11223344u, 0xAAAABBBBCCCCDDDDULL, true),
          "bind_entry succeeded for banshee.zft");
    check(index.bind_entry(idx_ztd, 11u, 8u, 0x55667788u, 0ULL, true),
          "bind_entry succeeded for banshee.ztd (hash32-only)");
    check(index.bind_entry(idx_zdr, 12u, 9u, 0u, 0x123456789ABCDEF0ULL, false),
          "bind_entry succeeded for w_ar_carbine.zdr (hash64-only)");
    check(index.has_bound_entries(), "has_bound_entries is true after binding");

    uint16_t raw_idx = vise_vfs::kInvalidRawEntryIndex;
    std::size_t entry_idx = 999u;
    check(index.lookup_by_hash32(7u, 0x11223344u, &raw_idx, &entry_idx) &&
              raw_idx == 10u && entry_idx == idx_zft,
          "lookup_by_hash32 matches (typeId=7, hash32)");
    check(!index.lookup_by_hash32(8u, 0x11223344u, &raw_idx, &entry_idx),
          "lookup_by_hash32 rejects mismatched typeId");

    check(index.lookup_by_hash64(7u, 0xAAAABBBBCCCCDDDDULL, &raw_idx, &entry_idx) &&
              raw_idx == 10u && entry_idx == idx_zft,
          "lookup_by_hash64 matches (typeId=7, hash64)");
    check(index.lookup_by_hash64(9u, 0x123456789ABCDEF0ULL, &raw_idx, &entry_idx) &&
              raw_idx == 12u && entry_idx == idx_zdr,
          "lookup_by_hash64 matches hash64-only entry");

    // Combined lookup_override: prefers hash64, falls back to hash32
    std::string matched_path;
    check(index.lookup_override(8u, 0x55667788u, 0xDEADBEEFCAFEBABEULL, &raw_idx, &entry_idx, &matched_path) &&
              raw_idx == 11u && entry_idx == idx_ztd && matched_path.find("banshee.ztd") != std::string::npos,
          "lookup_override falls back to hash32 when hash64 misses");

    // Disabled index suppresses all lookups cleanly
    index.set_enabled(false);
    check(!index.lookup_by_hash32(7u, 0x11223344u), "disabled StreamIndex suppresses lookup_by_hash32");
    check(!index.lookup_by_hash64(7u, 0xAAAABBBBCCCCDDDDULL), "disabled StreamIndex suppresses lookup_by_hash64");
    check(!index.lookup_override(7u, 0x11223344u, 0xAAAABBBBCCCCDDDDULL), "disabled StreamIndex suppresses lookup_override");
    index.set_enabled(true);

    std::filesystem::remove_all(tmp, ec);
    std::filesystem::remove(external_target, ec);
}

class MockStreamBackend final : public vise_vfs::IStreamBackend {
public:
    struct RawBindSpec {
        uint16_t raw_idx = vise_vfs::kInvalidRawEntryIndex;
        vise_vfs::StreamAssetMeta meta{};
    };

    struct ExistingSlotSpec {
        bool module_ready = true;
        uint32_t local_idx = vise_vfs::kInvalidLocalSlot;
        uint32_t str_index = vise_vfs::kInvalidStrIndex;
        bool loaded = false;
    };

    struct ReplaceCall {
        uint32_t str_index = 0u;
        uint32_t raw_handle = 0u;
        bool is_resource = false;
    };

    std::unordered_map<std::string, RawBindSpec> raw_files{};
    std::unordered_map<uint32_t, vise_vfs::StreamAssetMeta> rpf_assets{};
    std::unordered_map<uint64_t, ExistingSlotSpec> existing_slots{};

    std::vector<uint32_t> registered_handles{};
    std::vector<ReplaceCall> replace_calls{};
    uint32_t next_str_index = 5000u;
    bool fail_next_register = false;
    const vise_vfs::StreamIndex* observe_mount = nullptr;

    static uint64_t slot_key(uint32_t type_id, uint32_t hash32) noexcept {
        return (static_cast<uint64_t>(type_id) << 32u) | static_cast<uint64_t>(hash32);
    }

    uint16_t bind_raw_file(const char* local_utf8_path,
                           vise_vfs::StreamAssetMeta& out_meta) override {
        const auto it = raw_files.find(local_utf8_path ? local_utf8_path : "");
        if (it == raw_files.end()) {
            out_meta = {};
            return vise_vfs::kInvalidRawEntryIndex;
        }
        out_meta = it->second.meta;
        return it->second.raw_idx;
    }

    bool query_collection_asset(uint32_t handle,
                                vise_vfs::StreamAssetMeta& out_meta) override {
        const auto it = rpf_assets.find(handle);
        if (it == rpf_assets.end()) {
            out_meta = {};
            return false;
        }
        out_meta = it->second;
        return true;
    }

    bool call_register_streaming_file(uint32_t handle,
                                      uint32_t& out_str_index) override {
        registered_handles.push_back(handle);
        if (observe_mount) {
            const auto during = observe_mount->state_counts();
            check(during.registering == 1 && !during.intercepted_at_mount && !during.bound_to_raw,
                  "pending registration is neither successful nor ready for tick sync");
        }
        if (fail_next_register) {
            fail_next_register = false;
            out_str_index = vise_vfs::kInvalidStrIndex;
            return false;
        }
        out_str_index = next_str_index++;
        return true;
    }

    bool find_existing_slot(uint32_t file_type_id,
                            uint32_t hash32,
                            uint64_t /*hash64*/,
                            uint32_t& out_local_idx,
                            uint32_t& out_str_index) override {
        const auto it = existing_slots.find(slot_key(file_type_id, hash32));
        if (it == existing_slots.end()) {
            out_local_idx = vise_vfs::kInvalidLocalSlot;
            out_str_index = vise_vfs::kInvalidStrIndex;
            return true; // module ready, slot miss -> brand-new add-on
        }
        if (!it->second.module_ready) {
            return false; // module not initialized yet -> keep BoundToRaw
        }
        out_local_idx = it->second.local_idx;
        out_str_index = it->second.str_index;
        return true;
    }

    bool is_loaded(uint32_t str_index) override {
        for (const auto& [k, spec] : existing_slots) {
            (void)k;
            if (spec.str_index == str_index) {
                return spec.loaded;
            }
        }
        return false;
    }

    void replace_object_handle(uint32_t str_index,
                               uint32_t raw_handle,
                               bool is_resource) override {
        replace_calls.push_back(ReplaceCall{str_index, raw_handle, is_resource});
    }
};

void mock_stream_log_collector(vise_vfs::StreamEventKind kind,
                               const char* /*asset_path*/,
                               const char* /*detail*/,
                               void* user) {
    auto* events = static_cast<std::vector<vise_vfs::StreamEventKind>*>(user);
    if (events != nullptr) {
        events->push_back(kind);
    }
}

void test_stream_router_scenarios() {
    vise_vfs::StreamIndex index;
    MockStreamBackend backend;
    std::vector<vise_vfs::StreamEventKind> events;

    // 5 synthetic entries covering every Layer 2 outcome:
    //   0: boot-time RPF mount intercept
    //   1: brand-new add-on registration (FindSlotFromHashKey miss)
    //   2: safe late replacement (existing slot && !IsLoaded)
    //   3: safe SkippedLoaded (existing slot && IsLoaded)
    //   4: unknown file failing RawStreamer::GetEntryIndex
    std::size_t idx_mount = 0u;
    std::size_t idx_addon = 0u;
    std::size_t idx_late = 0u;
    std::size_t idx_loaded = 0u;
    std::size_t idx_bad = 0u;

    check(index.add_entry("F:/mods/stream/mount_car.zft", "mount_car", "zft", 2048u, &idx_mount),
          "add mount_car.zft");
    check(index.add_entry("F:/mods/stream/addon_car.zft", "addon_car", "zft", 4096u, &idx_addon),
          "add addon_car.zft");
    check(index.add_entry("F:/mods/stream/late_tex.ztd", "late_tex", "ztd", 1024u, &idx_late),
          "add late_tex.ztd");
    check(index.add_entry("F:/mods/stream/resident_ped.zdd", "resident_ped", "zdd", 8192u, &idx_loaded),
          "add resident_ped.zdd");
    check(index.add_entry("F:/mods/stream/unknown.foo", "unknown", "foo", 64u, &idx_bad),
          "add unknown.foo");

    backend.raw_files["F:/mods/stream/mount_car.zft"]    = {101u, {7u, 0x1001u, 0xA001ULL, true}};
    backend.raw_files["F:/mods/stream/addon_car.zft"]    = {102u, {7u, 0x2002u, 0xA002ULL, true}};
    backend.raw_files["F:/mods/stream/late_tex.ztd"]     = {103u, {8u, 0x3003u, 0xA003ULL, true}};
    backend.raw_files["F:/mods/stream/resident_ped.zdd"] = {104u, {9u, 0x4004u, 0xA004ULL, false}};
    // unknown.foo intentionally omitted from raw_files -> returns kInvalidRawEntryIndex

    // RPF handles (collectionId != 0)
    constexpr uint32_t kRpfMountCarHandle = (3u << 16u) | 42u;
    constexpr uint32_t kRpfUnmoddedHandle = (3u << 16u) | 99u;
    backend.rpf_assets[kRpfMountCarHandle] = {7u, 0x1001u, 0xA001ULL, true};
    backend.rpf_assets[kRpfUnmoddedHandle] = {7u, 0x9999u, 0xF999ULL, true};

    // Existing slot setup for sync_pending():
    // - addon_car initially module_ready=false to test retry, then flipped to true (miss -> RegisterAddon)
    backend.existing_slots[MockStreamBackend::slot_key(7u, 0x2002u)] = {
        false, vise_vfs::kInvalidLocalSlot, vise_vfs::kInvalidStrIndex, false};
    // - late_tex exists in module 8, str_index=777, NOT loaded -> ReplaceLate
    backend.existing_slots[MockStreamBackend::slot_key(8u, 0x3003u)] = {true, 55u, 777u, false};
    // - resident_ped exists in module 9, str_index=888, ALREADY loaded -> SkipLoaded
    backend.existing_slots[MockStreamBackend::slot_key(9u, 0x4004u)] = {true, 66u, 888u, true};

    vise_vfs::StreamRouter router(&index, &backend, &mock_stream_log_collector, &events);

    // Step 1: bind_pending()
    std::size_t bind_failures = 0u;
    const std::size_t bound = router.bind_pending(&bind_failures);
    check(bound == 4u && bind_failures == 1u,
          "bind_pending bound 4 valid entries and recorded 1 failure");

    vise_vfs::StreamEntry e{};
    check(index.get_entry(idx_bad, e) && e.state == vise_vfs::StreamEntryState::Failed,
          "unknown.foo marked Failed on bind failure");

    // Step 2: (a) Boot-time RPF handle swap to RawStreamer collection 0
    uint32_t mount_str_idx = vise_vfs::kInvalidStrIndex;
    check(router.on_register_streaming_file(kRpfMountCarHandle, mount_str_idx) &&
              mount_str_idx == 5000u &&
              backend.registered_handles.size() == 1u &&
              backend.registered_handles.back() == 101u,
          "(a) boot-time mount intercept swapped RPF handle to RawStreamer collection 0 (rawIdx=101)");
    check(index.get_entry(idx_mount, e) &&
              e.state == vise_vfs::StreamEntryState::InterceptedAtMount &&
              e.str_index == 5000u,
          "mount_car.zft transitioned to InterceptedAtMount with assigned str_index");

    // Non-overridden RPF handle passes through unchanged
    uint32_t unmodded_str_idx = vise_vfs::kInvalidStrIndex;
    check(router.on_register_streaming_file(kRpfUnmoddedHandle, unmodded_str_idx) &&
              backend.registered_handles.back() == kRpfUnmoddedHandle,
          "non-overridden RPF handle passed through untouched");

    // Collection-0 handle passes through untouched
    uint32_t raw_pass_str_idx = vise_vfs::kInvalidStrIndex;
    check(router.on_register_streaming_file(250u, raw_pass_str_idx) &&
              backend.registered_handles.back() == 250u,
          "collection 0 RawStreamer handle passed through untouched");

    // Step 3: First sync_pending() -> late_tex replaced, resident_ped skipped, addon_car deferred (module not ready)
    const auto sync1 = router.sync_pending();
    check(sync1.addons_registered == 0u &&
              sync1.late_replacements == 1u &&
              sync1.skipped_loaded == 1u &&
              sync1.failures == 0u,
          "first sync_pending executed 1 late replacement, 1 SkippedLoaded, deferred not-ready addon");

    // Verify (c) Safe late replacement
    check(backend.replace_calls.size() == 1u &&
              backend.replace_calls[0].str_index == 777u &&
              backend.replace_calls[0].raw_handle == 103u &&
              backend.replace_calls[0].is_resource,
          "(c) late replacement called replace_object_handle with rawIdx=103 and is_resource=true");
    check(index.get_entry(idx_late, e) &&
              e.state == vise_vfs::StreamEntryState::ReplacedLate &&
              e.str_index == 777u,
          "late_tex.ztd marked ReplacedLate");

    // Verify (d) Safe SkippedLoaded (never mutated!)
    check(index.get_entry(idx_loaded, e) &&
              e.state == vise_vfs::StreamEntryState::SkippedLoaded &&
              e.str_index == 888u,
          "(d) resident_ped.zdd marked SkippedLoaded without mutating loaded slot");
    check(backend.replace_calls.size() == 1u,
          "replace_object_handle NOT called for already-loaded asset");

    // addon_car should still be BoundToRaw waiting for module init
    check(index.get_entry(idx_addon, e) && e.state == vise_vfs::StreamEntryState::BoundToRaw,
          "addon_car.zft remained BoundToRaw while module was not ready");

    // Step 4: Module becomes ready -> second sync_pending() registers brand-new add-on
    backend.existing_slots.erase(MockStreamBackend::slot_key(7u, 0x2002u));
    const auto sync2 = router.sync_pending();
    check(sync2.addons_registered == 1u &&
              sync2.late_replacements == 0u &&
              sync2.skipped_loaded == 0u &&
              sync2.failures == 0u,
          "(b) second sync_pending registered brand-new add-on when FindSlotFromHashKey missed");
    check(backend.registered_handles.back() == 102u,
          "add-on registration invoked original RegisterStreamingFile with rawIdx=102");
    check(index.get_entry(idx_addon, e) &&
              e.state == vise_vfs::StreamEntryState::RegisteredAddon &&
              e.str_index != vise_vfs::kInvalidStrIndex,
          "addon_car.zft transitioned to RegisteredAddon with assigned str_index");

    // Verify counters & state counts
    const auto cnt = index.counters();
    check(cnt.register_calls_seen == 3u &&
              cnt.mount_intercepts == 1u &&
              cnt.addons_registered == 1u &&
              cnt.late_replacements == 1u &&
              cnt.skipped_loaded == 1u &&
              cnt.bind_failures == 1u,
          "StreamCounters accurately tracked all Layer 2 events");

    const auto sc = index.state_counts();
    check(sc.total == 5u &&
              sc.pending == 0u &&
              sc.bound_to_raw == 0u &&
              sc.intercepted_at_mount == 1u &&
              sc.registered_addon == 1u &&
              sc.replaced_late == 1u &&
              sc.skipped_loaded == 1u &&
              sc.failed == 1u &&
              sc.active_bound() == 4u,
          "StreamStateCounts reflects final states of all 5 entries");
    check(events.size() >= 8u, "StreamLogFn received lifecycle events");
}

void test_layer1_excludes_stream_and_layer2_rsc8_safety() {
    const auto tmp = std::filesystem::temp_directory_path() / "vise_vfs_layer_isolation_test";
    std::error_code ec;
    std::filesystem::remove_all(tmp, ec);

    // Populate both Layer 1 mounts and nested Layer 2 mods/stream/ subfolders
    std::filesystem::create_directories(tmp / "common" / "data", ec);
    std::filesystem::create_directories(tmp / "platform" / "levels", ec);
    std::filesystem::create_directories(tmp / "stream" / "vehicles" / "super", ec);
    std::filesystem::create_directories(tmp / "stream" / "weapons" / "rifles" / "hd", ec);

    auto write_rsc8 = [](const std::filesystem::path& p, const char* tag) {
        std::ofstream out(p, std::ios::binary);
        const std::array<uint8_t, 16u> hdr = {
            0x52u, 0x53u, 0x43u, 0x38u, // "RSC8" (kRsc8Magic)
            0x01u, 0x00u, 0x00u, 0x00u,
            0x00u, 0x10u, 0x00u, 0x00u,
            0x00u, 0x00u, 0x00u, 0x00u,
        };
        out.write(reinterpret_cast<const char*>(hdr.data()), static_cast<std::streamsize>(hdr.size()));
        out << tag;
    };

    {
        std::ofstream(tmp / "common" / "data" / "handling.meta") << "<CHandlingDataMgr/>";
        std::ofstream(tmp / "platform" / "levels" / "zone.ymap") << "<CMapData/>";
        // Valid RSC8 assets inside mods/stream/ (top-level + deeply nested subfolders)
        write_rsc8(tmp / "stream" / "top_prop.zdr", "TOP_PROP");
        write_rsc8(tmp / "stream" / "vehicles" / "super" / "tempesta.zft", "TEMPESTA_FRAG");
        write_rsc8(tmp / "stream" / "weapons" / "rifles" / "hd" / "duke556.ztd", "DUKE_TEX");
        // Ignored documentation & config files inside mods/stream/
        std::ofstream(tmp / "stream" / "README.txt") << "docs\n";
        std::ofstream(tmp / "stream" / "vehicles" / "super" / "install.md") << "# install\n";
        std::ofstream(tmp / "stream" / "weapons" / "rifles" / "hd" / "pack.ini") << "[pack]\n";
    }

    // Layer 1 VfsIndex MUST strictly exclude mods/stream/* (including all nested subfolders!)
    vise_vfs::VfsIndex l1;
    const auto l1_stats = l1.scan(tmp, 1024u, true);
    check(l1_stats.root_exists, "Layer 1 scan found mods root");
    check(l1_stats.file_count == 2u, "Layer 1 indexed only the 2 non-stream loose overrides");
    check(l1_stats.mount_count == 2u, "Layer 1 discovered only common & platform mounts (never stream)");
    for (const auto& m : l1_stats.mounts) {
        check(m != "stream", "Layer 1 mount list never includes stream");
    }
    check(l1.has_override("common:/data/handling.meta"), "Layer 1 indexed common:/data/handling.meta");
    check(l1.has_override("platform:/levels/zone.ymap"), "Layer 1 indexed platform:/levels/zone.ymap");
    check(!l1.has_override("stream:/top_prop.zdr"), "Layer 1 excluded mods/stream/top_prop.zdr");
    check(!l1.has_override("stream:/vehicles/super/tempesta.zft"),
          "Layer 1 excluded nested mods/stream/vehicles/super/tempesta.zft");
    check(!l1.has_override("stream:/weapons/rifles/hd/duke556.ztd"),
          "Layer 1 excluded deeply nested mods/stream/weapons/rifles/hd/duke556.ztd");

    // Also verify case-insensitive STREAM directory exclusion in Layer 1
    const auto tmp_upper = std::filesystem::temp_directory_path() / "vise_vfs_layer1_upper_stream";
    std::filesystem::remove_all(tmp_upper, ec);
    std::filesystem::create_directories(tmp_upper / "STREAM" / "nested", ec);
    write_rsc8(tmp_upper / "STREAM" / "nested" / "upper_car.zft", "UPPER");
    vise_vfs::VfsIndex l1_upper;
    const auto upper_stats = l1_upper.scan(tmp_upper, 1024u, true);
    check(upper_stats.file_count == 0u && upper_stats.mount_count == 0u,
          "Layer 1 excludes uppercase mods/STREAM/* recursively");
    std::filesystem::remove_all(tmp_upper, ec);

    // Layer 2 StreamIndex accepts all 3 valid RSC8 assets and ignores .txt/.md/.ini
    vise_vfs::StreamIndex l2;
    const auto l2_stats = l2.scan(tmp / "stream", 1024u);
    check(l2_stats.root_exists, "Layer 2 scan found mods/stream root");
    check(l2_stats.file_count == 3u, "Layer 2 indexed all 3 valid RSC8 assets");
    check(l2_stats.skipped_ignored == 3u, "Layer 2 ignored .txt, .md, and .ini files");

    const auto entries = l2.snapshot_entries();
    check(entries.size() == 3u, "Layer 2 snapshot holds 3 RSC8 assets");
    for (const auto& e : entries) {
        std::ifstream in(std::filesystem::path(e.local_utf8_path), std::ios::binary);
        uint32_t magic = 0u;
        in.read(reinterpret_cast<char*>(&magic), sizeof(magic));
        check(magic == vise_vfs::kRsc8Magic, "scanned Layer 2 asset has valid RSC8 magic");
    }

    // Layer 2 rejects .. traversal (forward & backslash) and >250B paths cleanly
    std::string stem;
    std::string ext;
    check(!vise_vfs::parse_stream_relative_path(std::filesystem::path("a") / ".." / "b.zft", stem, ext),
          "parse_stream_relative_path rejects nested .. traversal");
    check(!l2.add_entry("F:/mods/stream/sub/../evil.zft", "evil", "zft"),
          "StreamIndex::add_entry rejects forward-slash .. traversal");
    check(!l2.add_entry("F:\\mods\\stream\\sub\\..\\evil.zft", "evil", "zft"),
          "StreamIndex::add_entry rejects backslash .. traversal");
    check(!l2.add_entry("F:/mods/stream/notes.txt", "notes", "txt"),
          "StreamIndex::add_entry rejects .txt");
    check(!l2.add_entry("F:/mods/stream/readme.md", "readme", "md"),
          "StreamIndex::add_entry rejects .md");
    check(!l2.add_entry("F:/mods/stream/config.ini", "config", "ini"),
          "StreamIndex::add_entry rejects .ini");

    const std::string exact_250 = std::string("F:/") + std::string(vise_vfs::kStreamMaxPathBytes - 7u, 'a') + ".zft";
    const std::string over_251  = std::string("F:/") + std::string(vise_vfs::kStreamMaxPathBytes - 6u, 'a') + ".zft";
    check(exact_250.size() == vise_vfs::kStreamMaxPathBytes, "exact_250 path length == 250B");
    check(over_251.size() == vise_vfs::kStreamMaxPathBytes + 1u, "over_251 path length == 251B");
    check(l2.add_entry(exact_250, "exact250", "zft", 64u),
          "StreamIndex::add_entry accepts 250-byte path");
    check(!l2.add_entry(over_251, "over251", "zft", 64u),
          "StreamIndex::add_entry rejects 251-byte path (>250B cap)");

    // Menu live status formatting checks (Layer 1 & Layer 2 crisp <= 80 char labels)
    {
        vise_vfs::VfsCounters cnt{};
        cnt.redirect_hits = 17u;
        const std::string s1_active = vise_vfs::format_layer1_menu_status(l1_stats, cnt, true, false, true);
        check(s1_active.size() <= 80u &&
                  s1_active.find("active") != std::string::npos &&
                  s1_active.find("2 files") != std::string::npos &&
                  s1_active.find("2 mounts") != std::string::npos &&
                  s1_active.find("17 hits") != std::string::npos,
              "Layer 1 active menu status formats hook, files, mounts, and hits crisply");

        const std::string s1_off = vise_vfs::format_layer1_menu_status(l1_stats, cnt, false, false, false);
        check(s1_off.size() <= 80u &&
                  s1_off.find("OFF") != std::string::npos &&
                  s1_off.find("deferred") != std::string::npos,
              "Layer 1 disabled/deferred menu status formats crisply");

        vise_vfs::StreamStateCounts sc{};
        sc.total = 3u;
        sc.bound_to_raw = 1u;
        sc.intercepted_at_mount = 1u;
        sc.failed = 1u;
        const std::string s2_active = vise_vfs::format_layer2_menu_status(l2_stats, sc, true, false, true);
        check(s2_active.size() <= 80u &&
                  s2_active.find("active") != std::string::npos &&
                  s2_active.find("2 bound") != std::string::npos &&
                  s2_active.find("1 failed") != std::string::npos,
              "Layer 2 active menu status formats hook, bound, and failed counts crisply");

        const std::string s2_fail = vise_vfs::format_layer2_menu_status(l2_stats, sc, false, true, true);
        check(s2_fail.size() <= 80u && s2_fail.find("failed") != std::string::npos,
              "Layer 2 failed hook menu status formats crisply");
    }

    std::filesystem::remove_all(tmp, ec);
}


void test_security_and_reliability_hardening() {
    // 1. Mount traversal rejection ('.' and '..') & UTF-8 multibyte preservation
    std::string key;
    check(!vise_vfs::normalize_vfs_path("..:/secret.xml", key), "reject '..' mount name");
    check(!vise_vfs::normalize_vfs_path(".:/file.xml", key), "reject '.' mount name");
    check(vise_vfs::normalize_vfs_path("COMMON:/Data/caf\xC3\xA9/MOD.xml", key) &&
              key == "common:/data/caf\xC3\xA9/mod.xml",
          "preserve UTF-8 multibyte sequences while ASCII-lowercasing");

    // 2. VfsIndex::insert_override validates local_utf8_path
    vise_vfs::VfsIndex vfs_idx;
    check(!vfs_idx.insert_override("common:/data/a.meta", "F:/mods/../escape.meta"),
          "insert_override rejects '..' traversal in local path");
    check(!vfs_idx.insert_override("common:/data/a.meta", std::string("F:/mods/bad\npath.meta")),
          "insert_override rejects control chars in local path");

    // 3. Config parser: UTF-8 BOM, [vfs] section scoping, quoted #/; preservation, whitespace rejection
    const std::string bom_cfg =
        std::string("\xEF\xBB\xBF") +
        "[other]\n"
        "enabled = false\n"
        "max_files = 16\n"
        "[VFS]\n"
        "enabled = true\n"
        "mods_dir = \"mods #1;v2\" # inline comment\n"
        "stream_dir = '   '\n"
        "max_files = 2048\n";
    const auto cfg = vise_vfs::parse_config_text(bom_cfg);
    check(cfg.enabled, "config respects [VFS] section and ignores [other]");
    check(cfg.mods_dir == "mods #1;v2", "config preserves # and ; inside quoted value");
    check(cfg.stream_dir == "mods/stream", "config rejects whitespace-only quoted stream_dir");
    check(cfg.max_files == 2048u, "config parses max_files inside [VFS] after BOM");

}

void test_stream_registration_recovery() {
    vise_vfs::StreamIndex sidx;
    std::size_t e0 = 0u;
    check(sidx.add_entry("F:/mods/stream/car.zft", "car", "zft", 512u, &e0), "add car.zft");
    check(!sidx.bind_entry(e0, 1u, 7u, 0u, 0ULL, true), "bind_entry rejects all-zero hashes");
    check(!sidx.has_bound_entries(), "bound_count stays 0 after rejected bind");

    check(sidx.bind_entry(e0, 1u, 7u, 0x1111u, 0xAAAAULL, true), "bind_entry initial hashes");
    check(sidx.bind_entry(e0, 2u, 7u, 0x2222u, 0xBBBBULL, true), "rebind entry to new hashes");
    check(!sidx.lookup_by_hash32(7u, 0x1111u), "rebind erased stale hash32 key");
    check(!sidx.lookup_by_hash64(7u, 0xAAAAULL), "rebind erased stale hash64 key");
    uint16_t raw_out = vise_vfs::kInvalidRawEntryIndex;
    check(sidx.lookup_by_hash32(7u, 0x2222u, &raw_out) && raw_out == 2u, "rebind indexed new hash32");

    MockStreamBackend fail_backend;
    constexpr uint32_t kRpfHandle = (4u << 16u) | 7u;
    fail_backend.rpf_assets[kRpfHandle] = {7u, 0x2222u, 0xBBBBULL, true};
    fail_backend.fail_next_register = true;
    fail_backend.observe_mount = &sidx;
    vise_vfs::StreamRouter fail_router(&sidx, &fail_backend);
    uint32_t failed_str_idx = 0u;
    check(!fail_router.on_register_streaming_file(kRpfHandle, failed_str_idx),
          "on_register_streaming_file propagates backend failure");
    fail_backend.observe_mount = nullptr;
    vise_vfs::StreamEntry se{};
    check(sidx.get_entry(e0, se) && se.state == vise_vfs::StreamEntryState::Failed,
          "failed mount intercept marks entry Failed instead of InterceptedAtMount");
    check(sidx.counters().mount_intercepts == 0u,
          "failed mount intercept does not increment mount_intercepts");
    check(!sidx.has_bound_entries() && !sidx.lookup_by_hash32(7u, 0x2222u) &&
              !sidx.lookup_by_hash64(7u, 0xBBBBULL),
          "failed override leaves neither hash bound");
    check(fail_router.on_register_streaming_file(kRpfHandle, failed_str_idx) &&
              fail_backend.registered_handles == std::vector<uint32_t>{2u, kRpfHandle},
          "next request uses stock once after a failed override");

    check(sidx.bind_entry(e0, 3u, 7u, 0x2222u, 0xBBBBULL, true), "rebind repaired stream");
    fail_backend.next_str_index = vise_vfs::kInvalidStrIndex;
    check(!fail_router.on_register_streaming_file(kRpfHandle, failed_str_idx) &&
              failed_str_idx == vise_vfs::kInvalidStrIndex && !sidx.has_bound_entries() &&
              sidx.counters().mount_intercepts == 0u,
          "no assigned index cannot count as a successful intercept");

    check(sidx.bind_entry(e0, 4u, 7u, 0x2222u, 0xBBBBULL, true), "rebind for add-on registration");
    fail_backend.next_str_index = vise_vfs::kInvalidStrIndex;
    const auto invalid = fail_router.sync_pending();
    check(invalid.failures == 1 && !invalid.addons_registered && !sidx.has_bound_entries(),
          "invalid add-on registration leaves no partial binding");

    check(sidx.bind_entry(e0, 5u, 7u, 0x2222u, 0xBBBBULL, true), "rebind after invalid index");
    fail_backend.next_str_index = 0;
    check(fail_router.on_register_streaming_file(kRpfHandle, failed_str_idx) &&
              failed_str_idx == 0 && fail_backend.registered_handles.back() == 5u &&
              sidx.counters().mount_intercepts == 1u,
          "repaired mapping can intercept again and index zero is valid");

    // A late failure must not remove a hash now owned by a different entry.
    std::size_t other = 0;
    check(sidx.add_entry("F:/mods/stream/other.zft", "other", "zft", 512u, &other) &&
              sidx.bind_entry(other, 6u, 7u, 0x2222u, 0xCCCCULL, true), "bind overlapping hash32");
    const auto generation = sidx.generation();
    check(!sidx.begin_mount(generation, e0, 4u) && sidx.begin_mount(generation, e0, 5u) &&
              !sidx.begin_mount(generation, e0, 5u),
          "reject stale or duplicate registrations");
    check(!sidx.bind_entry(e0, 9u, 7u, 0x3333u, 0xDDDDULL, true),
          "a pending mount holds its binding");
    check(!sidx.finish_mount(generation, e0, vise_vfs::kInvalidStrIndex) &&
              !sidx.finish_mount(generation, e0, vise_vfs::kInvalidStrIndex),
          "duplicate failure is harmless");
    check(sidx.has_bound_entries() && sidx.lookup_by_hash32(7u, 0x2222u, &raw_out) && raw_out == 6u &&
              !sidx.lookup_by_hash64(7u, 0xBBBBULL) && sidx.lookup_by_hash64(7u, 0xCCCCULL),
          "failed entry releases only its own keys");
    // An invalid raw index hides stale map entries until the slot is reused.
    check(sidx.bind_entry(e0, 9u, 7u, 0x3333u, 0xDDDDULL, true) &&
              !sidx.lookup_by_hash64(7u, 0xBBBBULL) &&
              sidx.lookup_by_hash64(7u, 0xDDDDULL, &raw_out) && raw_out == 9u &&
              sidx.lookup_by_hash32(7u, 0x2222u, &raw_out) && raw_out == 6u,
          "slot reuse cannot resurrect a failed hash");
    sidx.mark_entry_state(e0, vise_vfs::StreamEntryState::Failed);
    check(sidx.begin_mount(generation, other, 6u) &&
              !sidx.finish_mount(generation + 1, other, vise_vfs::kInvalidStrIndex) &&
              sidx.lookup_by_hash64(7u, 0xCCCCULL), "stale completion cannot invalidate another scan");
    sidx.mark_entry_state(other, vise_vfs::StreamEntryState::Failed);
    check(!sidx.has_bound_entries(), "last failure drains bound count exactly once");
    check(sidx.bind_entry(other, 10u, 7u, 0x4444u, 0xEEEEULL, true) &&
              !sidx.lookup_by_hash32(7u, 0x2222u) && !sidx.lookup_by_hash64(7u, 0xCCCCULL),
          "rebinding after failure leaves both previous keys retired");
}

} // namespace

void test_phase2_probe() {
    using namespace vise_vfs;
    struct Directory {
        std::filesystem::path file;
        int closes = 0;
        bool selected = true;
        ProbeResult fault = ProbeResult::passed;
        ProviderSession* stop_on_read = nullptr;
        Directory* select(std::string_view path) noexcept {
            return selected && path == "visetest:/probe.bin" ? this : nullptr;
        }
        Directory* provider() noexcept { return this; }
        bool regular(Directory*, const char*) noexcept {
            std::error_code ec;
            return std::filesystem::is_regular_file(file, ec);
        }
        std::optional<FILE*> open(Directory*, const char*) noexcept {
            if (fault == ProbeResult::open) return {};
#ifdef _WIN32
            FILE* handle = nullptr;
            if (_wfopen_s(&handle, file.c_str(), L"rb")) return {};
#else
            auto* handle = std::fopen(file.c_str(), "rb");
            if (!handle) return {};
#endif
            return handle;
        }
        int read(Directory*, FILE* handle, char* dst, size_t) noexcept {
            if (fault == ProbeResult::read) return -1;
            if (stop_on_read) {
                stop_on_read->stop_acquisitions();
                check(!stop_on_read->acquire() && !stop_on_read->adapter_drained(),
                      "shutdown refuses new reads but keeps the active reader");
            }
            auto n = std::fread(dst, 1, 3, handle);
            return std::ferror(handle) ? -1 : static_cast<int>(n);
        }
        bool close(Directory*, FILE* handle) noexcept {
            ++closes;
            if (stop_on_read) check(!stop_on_read->adapter_drained(), "lease held through close");
            return std::fclose(handle) == 0 && fault != ProbeResult::close;
        }
    };
    auto root = std::filesystem::temp_directory_path() /
        ("vise-test-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    if (!std::filesystem::create_directory(root)) { check(false, "private directory"); return; }
    Directory backend{root / "probe.bin"};
    std::string bytes("VISE\0probe", 10);
    std::ofstream(backend.file, std::ios::binary).write(bytes.data(), 10);
    ProviderSession session;
    check(session.begin_publication(), "fixture publication");
    session.finish_publication(true);
    using Probe = Phase2Probe<Directory>;
    Probe probe{session, backend, bytes};
    Probe::dispatch(&probe, 1);
    check(probe.result == ProbeResult::pending, "ignore other phases");
    Probe::dispatch(&probe, 2);
    Probe::dispatch(&probe, 2);
    check(probe.result == ProbeResult::passed && backend.closes == 1, "one exact read across short chunks");
    Probe mismatch{session, backend, "VISE"};
    Probe::dispatch(&mismatch, 2);
    check(mismatch.result == ProbeResult::content && backend.closes == 2, "reject trailing data and close");
    backend.selected = false;
    Probe missing{session, backend, bytes};
    Probe::dispatch(&missing, 2);
    check(missing.result == ProbeResult::selection && backend.closes == 2, "reject missing provider");
    backend.selected = true;
    for (const auto fault : {ProbeResult::open, ProbeResult::read, ProbeResult::close}) {
        const int before = backend.closes;
        backend.fault = fault;
        check(probe.published_control() == fault, "surface the failed operation");
        check(backend.closes == before + (fault != ProbeResult::open), "close only opened streams once");
    }
    backend.fault = ProbeResult::passed;
    backend.stop_on_read = &session;
    check(probe.published_control() == ProbeResult::passed && backend.closes == 5,
          "finish the outstanding short reads and close once during shutdown");
    check(session.adapter_drained() && probe.published_control() == ProbeResult::unavailable,
          "adapter drains after close and stays unavailable");
    std::filesystem::remove(backend.file);
    std::filesystem::remove(root);
}
int main() {
    test_phase2_probe();
    test_provider_session();
    test_path_normalization();
    test_config_parser();
    test_stock_fallback();
    test_directory_scan_and_hot_rescan();
    test_loose_device_vtable_routing();
    test_stream_index_scan_and_lookup();
    test_stream_router_scenarios();
    test_layer1_excludes_stream_and_layer2_rsc8_safety();
    test_security_and_reliability_hardening();
    test_stream_registration_recovery();

    if (g_failures != 0) {
        std::fprintf(stderr, "vise_vfs_tests FAILED (%d failure(s))\n", g_failures);
        return 1;
    }
    std::puts("vise_vfs_tests PASS");
    return 0;
}
