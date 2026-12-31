// Private settings for the verified Vehicle Forge mods-folder adapter.
// Keep these user files out of the verified runtime, its inventory and the launcher.
#pragma once

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <bcrypt.h>
#ifdef _MSC_VER
#pragma comment(lib, "bcrypt.lib")
#endif

#include <atomic>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace forge_preferences {
namespace fs = std::filesystem;
namespace detail {

struct File {
    HANDLE value;
    explicit File(HANDLE h) noexcept : value(h) {}
    File(const File&) = delete;
    File& operator=(const File&) = delete;
    ~File() { if (value != INVALID_HANDLE_VALUE) CloseHandle(value); }
};

inline fs::path variable(const wchar_t* name) {
    const auto count = GetEnvironmentVariableW(name, nullptr, 0);
    if (count < 2 || count > 32768) return {};
    std::wstring value(count, 0);
    if (GetEnvironmentVariableW(name, value.data(), count) + 1 != count) return {};
    value.pop_back();
    return value;
}

inline bool local(const fs::path& path) {
    const auto& text = path.native();
    if (text.size() < 3 || text[1] != L':' || text[2] != L'\\' ||
        text.find(L':', 2) != text.npos || !path.is_absolute()) return false;
    const auto drive = GetDriveTypeW(path.root_path().c_str());
    if (drive != DRIVE_FIXED && drive != DRIVE_REMOVABLE && drive != DRIVE_RAMDISK) return false;
    for (const auto& part : path.relative_path()) {
        if (part.empty() || part.native().back() == L'.' || part.native().back() == L' ') return false;
    }
    return true;
}

inline bool folder(const fs::path& path) {
    const auto flags = GetFileAttributesW(path.c_str());
    return flags != INVALID_FILE_ATTRIBUTES && (flags & FILE_ATTRIBUTE_DIRECTORY) &&
           !(flags & FILE_ATTRIBUTE_REPARSE_POINT);
}

inline bool ordinary_tree(const fs::path& path) {
    if (!local(path)) return false;
    auto parent = path.root_path();
    for (const auto& part : path.relative_path()) {
        parent /= part;
        if (!folder(parent)) return false;
    }
    return true;
}

inline bool same(const fs::path& a, const fs::path& b) {
    return CompareStringOrdinal(fs::path(a).make_preferred().c_str(), -1,
                                fs::path(b).make_preferred().c_str(), -1, TRUE) == CSTR_EQUAL;
}

inline std::wstring installation_id(const fs::path& mods) {
    File handle(CreateFileW(mods.c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE,
                            nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT,
                            nullptr));
    if (handle.value == INVALID_HANDLE_VALUE) return {};
    const auto count = GetFinalPathNameByHandleW(handle.value, nullptr, 0, FILE_NAME_NORMALIZED);
    if (count < 2 || count > 32768) return {};
    std::wstring path(count, 0);
    if (GetFinalPathNameByHandleW(handle.value, path.data(), count, FILE_NAME_NORMALIZED) + 1 != count)
        return {};
    path.pop_back();
    unsigned char hash[32]{};
    if (BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, reinterpret_cast<PUCHAR>(path.data()),
                   static_cast<ULONG>(path.size() * sizeof(wchar_t)), hash, sizeof(hash)) < 0) return {};
    constexpr wchar_t hex[] = L"0123456789abcdef";
    std::wstring key;
    key.reserve(64);
    for (const auto byte : hash) {
        key += hex[byte >> 4];
        key += hex[byte & 15];
    }
    return key;
}

} // namespace detail

// A missing file in an existing private directory is valid for a first save.
// A redirect, directory or linked file is never a preferences file.
inline bool safe_file(const fs::path& path) noexcept {
    try {
        if (!detail::local(path) || path.filename().empty() || !detail::ordinary_tree(path.parent_path()))
            return false;
        detail::File handle(CreateFileW(path.c_str(), FILE_READ_ATTRIBUTES,
            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
            FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
        if (handle.value == INVALID_HANDLE_VALUE) return GetLastError() == ERROR_FILE_NOT_FOUND;
        BY_HANDLE_FILE_INFORMATION info{};
        return GetFileType(handle.value) == FILE_TYPE_DISK &&
               GetFileInformationByHandle(handle.value, &info) && info.nNumberOfLinks == 1 &&
               !(info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT));
    } catch (...) {
        return false;
    }
}

inline bool active() noexcept {
    SetLastError(ERROR_SUCCESS);
    return GetEnvironmentVariableW(L"VISE_FORGE_PROFILE_ROOT", nullptr, 0) != 0 ||
           GetLastError() != ERROR_ENVVAR_NOT_FOUND;
}

// nullopt preserves all non-adapter locations. An engaged empty path forbids
// persistence if the adapter's own private directory cannot be verified.
inline std::optional<fs::path> directory(const fs::path& runtime) noexcept {
    if (!active()) return std::nullopt;
    try {
        const auto mods = detail::variable(L"VISE_FORGE_PROFILE_ROOT");
        const auto resources = detail::variable(L"VISE_FORGE_SESSION_RESOURCES");
        const auto local = detail::variable(L"LOCALAPPDATA");
        const auto install = mods.parent_path();
        if (!detail::same(mods.filename(), L"mods") || install == mods || install == mods.root_path() ||
            !detail::same(runtime, mods / L"VehicleForge/runtime") ||
            !detail::same(resources, mods / L"VehicleForge/session/resources.tsv") ||
            !detail::ordinary_tree(runtime) || !detail::ordinary_tree(local) ||
            !safe_file(resources) || !fs::is_regular_file(resources)) return fs::path{};
        const auto id = detail::installation_id(mods);
        if (id.empty()) return fs::path{};
        const auto root = local / L"VehicleForge/RunnerPreferences";
        const auto dest = root / id;
        for (auto current = dest; current != current.root_path(); current = current.parent_path()) {
            // Also reject an alternate spelling (e.g. the short DOS name).
            if (detail::same(current, install) ||
                (detail::folder(current) && fs::equivalent(current, install))) return fs::path{};
        }
        for (const auto& path : {root.parent_path(), root, dest}) {
            if (!CreateDirectoryW(path.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS)
                return fs::path{};
            if (!detail::folder(path)) return fs::path{};
        }
        return dest;
    } catch (...) {
        return fs::path{};
    }
}

// Empty means unavailable. Never turn it into a relative write in the
// runner's working directory by appending a filename unconditionally.
inline fs::path child(const fs::path& base, const fs::path& name) {
    if (base.empty() || !name.has_filename() || name.has_parent_path() ||
        name == L"." || name == L"..") return {};
    return base / name;
}

inline std::optional<fs::path> ini(const fs::path& runtime) {
    const auto base = directory(runtime);
    if (!base) return std::nullopt;
    return child(*base, L"vise.ini");
}

// Both the pause menu and trainer can update the reminder. Only read an
// ordinary, single-link file through the same handle we checked.
inline constexpr DWORD max_ini_bytes = 256u * 1024u;
inline bool read_ini(const fs::path& path, std::string& text) noexcept {
    text.clear();
    try {
        if (!safe_file(path)) return false;
        detail::File file(CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE,
                                    nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
        if (file.value == INVALID_HANDLE_VALUE) return GetLastError() == ERROR_FILE_NOT_FOUND;
        BY_HANDLE_FILE_INFORMATION info{};
        if (GetFileType(file.value) != FILE_TYPE_DISK || !GetFileInformationByHandle(file.value, &info) ||
            info.nNumberOfLinks != 1 || (info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) ||
            info.nFileSizeHigh || info.nFileSizeLow > max_ini_bytes) return false;
        std::string data(info.nFileSizeLow, '\0');
        DWORD read{};
        if (!ReadFile(file.value, data.data(), info.nFileSizeLow, &read, nullptr) ||
            read != info.nFileSizeLow || data.find('\0') != data.npos) return false;
        text.swap(data);
        return true;
    } catch (...) {
        return false;
    }
}

// A stale temp file must never be opened for truncation, even after a crash.
inline bool write_text(const fs::path& target, std::string_view text) noexcept {
    try {
        if (text.size() > MAXDWORD || !safe_file(target)) return false;
        detail::File parent(CreateFileW(target.parent_path().c_str(), FILE_READ_ATTRIBUTES,
            FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
            FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
        if (parent.value == INVALID_HANDLE_VALUE || !safe_file(target)) return false;
        static std::atomic<unsigned long> serial{};
        for (int attempt = 0; attempt < 16; ++attempt) {
            // Keep the staging name shorter than a menu settings file. A
            // long profile directory can leave very few Win32 path characters.
            const auto tmp = target.parent_path() /
                (L"vf." + std::to_wstring(GetCurrentProcessId()) + L"." +
                 std::to_wstring(serial.fetch_add(1, std::memory_order_relaxed)) + L".tmp");
            bool complete = false;
            {
                detail::File out(CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                                            FILE_ATTRIBUTE_NORMAL, nullptr));
                if (out.value == INVALID_HANDLE_VALUE) {
                    if (GetLastError() == ERROR_FILE_EXISTS) continue;
                    return false;
                }
                DWORD written{};
                complete = WriteFile(out.value, text.data(), static_cast<DWORD>(text.size()),
                                     &written, nullptr) && written == text.size() && FlushFileBuffers(out.value);
            }
            if (complete && safe_file(tmp) && safe_file(target) &&
                MoveFileExW(tmp.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
                return true;
            DeleteFileW(tmp.c_str());
            return false;
        }
    } catch (...) {}
    return false;
}
inline bool write_ini(const fs::path& path, std::string_view text) noexcept {
    return text.size() <= max_ini_bytes && text.find('\0') == text.npos && write_text(path, text);
}
} // namespace forge_preferences
#endif
