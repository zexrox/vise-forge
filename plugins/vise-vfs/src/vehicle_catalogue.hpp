#pragma once

// A single session-owned vehicle catalogue. Never enable generic RPF overrides.
// Keep a read lease on the exact bytes that passed validation for this session.
#include "vfs_index.hpp"
#include <Windows.h>
#include <bcrypt.h>
#include <array>
#include <cstring>
#include <filesystem>
#include <memory>
#include <string>

namespace vise_vfs {

class VehicleCatalogue final {
public:
    static constexpr const char* target = "platform:/packs/base/data/vehicles/vehicle_metadata.rpf";
    static constexpr const char* handling = "platform:/data/vehiclehandling.zmt";
    static constexpr const char* compiled = "common:/sdk_addons/vehiclehandling.zmt";
    // 1.0.2.1 global ZMT, never an individual vehicle or a collection ordinal.
    // Bind only the native resource with the complete original identity AND
    // both verified resource descriptors. All other archive entries stay native.
    static constexpr DWORD length = 0x018e0000u + 16u;
    static constexpr std::array<unsigned char,16> header = {
        'R','S','C','8', 3,31,0,0, 0,0,0x8e,1, 3,0,0,0
    };
    static constexpr bool target_asset(uint32_t type, uint32_t key, uint64_t full) noexcept {
        return type == 11u && key == 0x5a9affd1u && full == 0x6c515f365f7bdf08ull;
    }
    static constexpr bool resource(uint32_t system, uint32_t graphics) noexcept {
        return system == length-16u && graphics == 3u;
    }
    const char* stream_path() const noexcept { return active() ? local_.c_str() : nullptr; }
    VehicleCatalogue() = default;
    VehicleCatalogue(const VehicleCatalogue&) = delete;
    VehicleCatalogue& operator=(const VehicleCatalogue&) = delete;

    ~VehicleCatalogue() {
        if (handle_ != INVALID_HANDLE_VALUE) CloseHandle(handle_);
    }

    bool initialize(VfsIndex& map) {
        if (handle_ != INVALID_HANDLE_VALUE) return false;
        const auto expected = environment(L"VISE_FORGE_CATALOGUE_SHA256");
        if (expected.empty() || expected == L"-") return true;
        const std::filesystem::path resources(environment(L"VISE_FORGE_SESSION_RESOURCES"));
        if (expected.size() != 64 || resources.filename() != L"resources.tsv" ||
            !resources.is_absolute() || resources != resources.lexically_normal() ||
            resources.root_name().native().size() != 2u) return false;
        // The readable fiDevice lookup accepts only files below its scan
        // root. Never widen that root to the adapter's other private data.
        if (resources.parent_path().filename() != L"session") return false;
        layer_ = resources.parent_path().parent_path() / L"runtime/mods";
        const auto path = layer_ / L"vehicle_metadata.zmt";
        for (auto part = path.parent_path(); part.has_relative_path(); part = part.parent_path()) {
            const DWORD flags = GetFileAttributesW(part.c_str());
            if (flags == INVALID_FILE_ATTRIBUTES || (flags & FILE_ATTRIBUTE_REPARSE_POINT)) return false;
        }
        handle_ = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                              FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
        BY_HANDLE_FILE_INFORMATION info{};
        if (handle_ == INVALID_HANDLE_VALUE || GetFileType(handle_) != FILE_TYPE_DISK ||
            !GetFileInformationByHandle(handle_, &info) || info.nNumberOfLinks != 1 ||
            (info.dwFileAttributes & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY)) ||
            info.nFileSizeHigh || info.nFileSizeLow != length || !matches(expected)) return false;
        const auto u8 = path.generic_u8string();
        local_.assign(reinterpret_cast<const char*>(u8.data()), u8.size());
        return bind(map);
    }

    bool bind(VfsIndex& map) const {
        if (local_.empty()) return true;
        std::error_code ec;
        if (!std::filesystem::equivalent(layer_, map.mods_root(), ec) || ec) return false;
        // A late-loading host may have read the content declarations already.
        // Its platform lookup must see the same *complete* handling table as
        // the earlier common:/ declaration. This is a second name, not a copy.
        if (map.has_override(compiled, false)) {
            std::string file;
            const auto approved = layer_ / L"common/sdk_addons/vehiclehandling.zmt";
            if (!map.has_override(compiled, false, VfsIndex::Check::readable) ||
                !map.resolve(compiled, file) ||
                std::filesystem::path(std::u8string_view(
                    reinterpret_cast<const char8_t*>(file.data()), file.size())) != approved ||
                !map.insert_override(handling, file) ||
                !map.has_override(handling, false, VfsIndex::Check::readable)) return false;
        }
        return !map.has_override(target, false);
    }
    bool active() const noexcept { return !local_.empty(); }

private:
    static std::wstring environment(const wchar_t* name) {
        const DWORD size = GetEnvironmentVariableW(name, nullptr, 0);
        if (!size) return {};
        std::wstring value(size, L'\0');
        if (GetEnvironmentVariableW(name, value.data(), size) != size-1) return L"!";
        value.resize(size-1);
        return value;
    }

    bool matches(const std::wstring& expected) const {
        struct Hash {
            BCRYPT_ALG_HANDLE alg{};
            BCRYPT_HASH_HANDLE value{};
            ~Hash() {
                if (value) BCryptDestroyHash(value);
                if (alg) BCryptCloseAlgorithmProvider(alg, 0);
            }
        } sha;
        if (BCryptOpenAlgorithmProvider(&sha.alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) < 0 ||
            BCryptCreateHash(sha.alg, &sha.value, nullptr, 0, nullptr, 0, 0) < 0) return false;
        constexpr DWORD chunk = 256 * 1024;
        auto buffer = std::make_unique<UCHAR[]>(chunk);
        for (DWORD remaining = length; remaining;) {
            DWORD read{};
            const DWORD needed = remaining < chunk ? remaining : chunk;
            if (!ReadFile(handle_, buffer.get(), needed, &read, nullptr) || read != needed ||
                BCryptHashData(sha.value, buffer.get(), read, 0) < 0) return false;
            if (remaining == length && std::memcmp(buffer.get(), header.data(), header.size())) return false;
            remaining -= read;
        }
        std::array<UCHAR, 32> digest{};
        if (BCryptFinishHash(sha.value, digest.data(), static_cast<ULONG>(digest.size()), 0) < 0) return false;
        constexpr wchar_t hex[] = L"0123456789abcdef";
        for (size_t i = 0; i < digest.size(); ++i)
            if (hex[digest[i] >> 4] != expected[i*2] || hex[digest[i] & 15] != expected[i*2+1]) return false;
        return true;
    }

    HANDLE handle_{INVALID_HANDLE_VALUE};
    std::filesystem::path layer_;
    std::string local_;
};
} // namespace vise_vfs
