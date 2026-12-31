// Read-only inputs for the private Windows mod. Nothing in a receipt can
// choose a filename, executable, DLL search path or plugin.
#pragma once

#include <windows.h>
#include <bcrypt.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <cstring>
#include <iterator>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace vehicle_forge {
namespace fs = std::filesystem;

// Read by VehicleForgeModStatus(). Accepted means the existing core accepted
// bootstrap, not that it has finished title matching or loaded a save.
enum class Status : std::uint32_t {
    pending, accepted, disabled, conflict, layout, component, receipt, host,
    resources, engines, configuration, core, failure
};
inline void expect(bool ok, Status status) {
    if (!ok) throw status;
}

inline bool digest(std::string_view text) noexcept {
    return text.size() == 64 && text.find_first_not_of("0123456789abcdef") == text.npos;
}
struct Receipt {
    std::string host, resources, engines, catalogue, inventory;
    bool direct{};
};
inline Receipt parse(const std::string& bytes) {
    std::string_view rest(bytes);
    const auto next = [&]() {
        const auto end = rest.find('\n');
        expect(end != rest.npos, Status::receipt);
        const auto line = std::string(rest.substr(0,end));
        rest.remove_prefix(end+1);
        return line;
    };
    const auto kind=next();
    expect(kind == "VFSESSION2" || kind == "VFSESSION3-DIRECT", Status::receipt);
    Receipt r{next(),next(),next(),next(),next(),kind=="VFSESSION3-DIRECT"};
    expect(rest.empty() && digest(r.host) && digest(r.resources) && digest(r.inventory) &&
           (r.engines == "-" || digest(r.engines)) &&
           (r.catalogue == "-" ? r.engines == "-" : digest(r.catalogue)), Status::receipt);
    return r;
}

class Sha256 {
    BCRYPT_ALG_HANDLE provider_ = nullptr;
    BCRYPT_HASH_HANDLE hash_ = nullptr;
public:
    Sha256() {
        expect(BCryptOpenAlgorithmProvider(&provider_,BCRYPT_SHA256_ALGORITHM,nullptr,0) >= 0,
               Status::failure);
        if (BCryptCreateHash(provider_,&hash_,nullptr,0,nullptr,0,0) < 0) {
            BCryptCloseAlgorithmProvider(provider_,0);
            throw Status::failure;
        }
    }
    Sha256(const Sha256&) = delete;
    Sha256& operator=(const Sha256&) = delete;
    ~Sha256() {
        BCryptDestroyHash(hash_);
        BCryptCloseAlgorithmProvider(provider_,0);
    }
    void add(unsigned char* bytes, DWORD n) {
        expect(BCryptHashData(hash_,bytes,n,0) >= 0, Status::failure);
    }
    std::string finish() {
        unsigned char bytes[32]{};
        expect(BCryptFinishHash(hash_,bytes,sizeof(bytes),0) >= 0, Status::failure);
        constexpr char hex[] = "0123456789abcdef";
        std::string text;
        for (auto v : bytes) {
            text.push_back(hex[v>>4]);
            text.push_back(hex[v&15]);
        }
        return text;
    }
};

struct Close { void operator()(HANDLE h) const noexcept { CloseHandle(h); } };
using Handle = std::unique_ptr<void,Close>;

class Files {
    std::vector<Handle> locked_;
    HANDLE open(const fs::path& path, Status code, BY_HANDLE_FILE_INFORMATION* out = nullptr) {
        const auto h = CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
                                   FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_SEQUENTIAL_SCAN,nullptr);
        expect(h != INVALID_HANDLE_VALUE,code);
        Handle guard(h);
        BY_HANDLE_FILE_INFORMATION info{};
        expect(GetFileType(h) == FILE_TYPE_DISK && GetFileInformationByHandle(h,&info) &&
               !(info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)),code);
        if (out) *out = info;
        locked_.push_back(std::move(guard));
        return h;
    }
    static std::uint64_t size(HANDLE h, Status code) {
        LARGE_INTEGER length{};
        expect(GetFileSizeEx(h,&length) && length.QuadPart >= 0,code);
        return static_cast<std::uint64_t>(length.QuadPart);
    }
    static std::string contents(HANDLE h, std::uint64_t n, Status code, std::vector<unsigned char>& data) {
        Sha256 hash;
        for (auto remaining = n; remaining;) {
            const auto part = static_cast<DWORD>(std::min<std::uint64_t>(remaining,data.size()));
            DWORD bytes = 0;
            expect(ReadFile(h,data.data(),part,&bytes,nullptr) && bytes == part,code);
            hash.add(data.data(),bytes);
            remaining -= bytes;
        }
        return hash.finish();
    }
public:
    // Guard directories against a concurrent rename during the asynchronous
    // bootstrap. Only our private tree is opened, never sibling mods.
    void directory(const fs::path& path) {
        const auto h = CreateFileW(path.c_str(),FILE_READ_ATTRIBUTES,FILE_SHARE_READ | FILE_SHARE_WRITE,
            nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_BACKUP_SEMANTICS,nullptr);
        expect(h != INVALID_HANDLE_VALUE,Status::layout);
        Handle guard(h);
        BY_HANDLE_FILE_INFORMATION info{};
        expect(GetFileInformationByHandle(h,&info) &&
               (info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) &&
               !(info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT),Status::layout);
        locked_.push_back(std::move(guard));
    }

    std::string small(const fs::path& path, Status code) {
        const auto h = open(path,code);
        const auto n = size(h,code);
        expect(n > 0 && n <= 1024,code);
        std::string text(static_cast<std::size_t>(n),0);
        DWORD got = 0;
        expect(ReadFile(h,text.data(),static_cast<DWORD>(n),&got,nullptr) && got == n,code);
        return text;
    }

    std::uint64_t check(const fs::path& path, std::string_view expected, Status code,
                        std::uint64_t max_size = 512ull << 20) {
        const auto h = open(path,code);
        const auto n = size(h,code);
        expect(n <= max_size,code);
        std::vector<unsigned char> data(64*1024);
        expect(contents(h,n,code,data) == expected,code);
        return n;
    }

    std::string session_digest(const fs::path& folder);
};

inline bool missing(const fs::path& path) {
    if (GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES) return false;
    return GetLastError() == ERROR_FILE_NOT_FOUND;
}

inline bool allowed(const fs::path& relative, bool folder) {
    const auto dir = relative.parent_path();
    const auto name = relative.filename();
    if (folder) {
        return relative == L"plugins" || relative == L"plugins/locales" || relative == L"profiles" ||
               relative == L"mods" || relative == L"mods/.vise_cache" || relative == L"mods/common" ||
               relative == L"mods/common/sdk_addons" || relative == L"mods/patches" ||
               relative == L"mods/patches/vehicle-forge" || relative == L"mods/stream" ||
               relative == L"mods/stream/addon" || relative == L"mods/audio" ||
               relative == L"mods/audio/config";
    }
    if (dir.empty())
        return name == L"vise_core.dll" || name == L"vise-vfs.ini" || name == L"vise.log" ||
               name == L"vise-vfs-paths.txt";
    if (dir == L"plugins")
        return name == L"vise-vfs.asi" || name == L"vise-menu.asi";
    if (dir == L"profiles")
        return name == L"1.0.2.1.json" || name == L"natives.1.0.2.1.json";
    if (dir == L"plugins/locales")
        return name.extension() == L".json" || name == L"README.txt";
    if (dir == L"mods/common/sdk_addons" || dir == L"mods/stream/addon")
        return name.extension() == L".zft" || name.extension() == L".zmt" ||
               (dir == L"mods/common/sdk_addons" && name == L"vehiclehandling");
    if (dir == L"mods/.vise_cache") return name.extension() == L".meta";
    return relative == L"mods/vehicle_metadata.zmt" ||
           relative == L"mods/patches/vehicle-forge/vehicles.vpatch.json" ||
           relative == L"mods/audio/config/game.dat581.rel";
}

inline std::vector<std::string> inventory(const fs::path& runtime, Files& verified) {
    std::vector<std::string> names{"addons.tsv"};
    verified.directory(runtime);
    for (const auto& entry : fs::recursive_directory_iterator(runtime)) {
        const auto attrs = GetFileAttributesW(entry.path().c_str());
        const bool folder = (attrs & FILE_ATTRIBUTE_DIRECTORY) != 0;
        const auto relative = entry.path().lexically_relative(runtime);
        expect(attrs != INVALID_FILE_ATTRIBUTES && !(attrs & FILE_ATTRIBUTE_REPARSE_POINT) &&
               allowed(relative,folder),Status::layout);
        if (folder) {
            verified.directory(entry.path());
        } else if (*relative.begin() == L"mods" && relative.parent_path() != L"mods/.vise_cache") {
            const auto path = relative.generic_wstring();
            expect(std::all_of(path.begin(),path.end(),[](wchar_t c) { return c >= 32 && c <= 126; }),
                   Status::layout);
            names.push_back("runtime/" + relative.generic_string());
        }
    }
    std::sort(names.begin(), names.end());
    return names;
}

// Only the two alias forms generated by Vehicle Forge are interchangeable.
// The common name sorts first. Each alias must also occur in this inventory.
inline std::string stream_alias(const std::string& path) {
    constexpr std::string_view prefix = "runtime/mods/common/sdk_addons/";
    const auto handling = "runtime/mods/common/sdk_addons/vehiclehandling";
    if (path == handling) return path + ".zmt";
    expect(path.starts_with(prefix) && path != std::string(handling) + ".zmt" &&
           (path.ends_with(".zft") || path.ends_with(".zmt")),Status::layout);
    return "runtime/mods/stream/addon/" + path.substr(prefix.size());
}

inline bool same_file(HANDLE first, HANDLE second) noexcept {
    FILE_ID_INFO a{}, b{};
    return GetFileInformationByHandleEx(first,FileIdInfo,&a,sizeof(a)) &&
           GetFileInformationByHandleEx(second,FileIdInfo,&b,sizeof(b)) &&
           a.VolumeSerialNumber == b.VolumeSerialNumber &&
           std::any_of(std::begin(a.FileId.Identifier),std::end(a.FileId.Identifier),
                       [](auto byte) { return byte != 0; }) &&
           std::memcmp(&a.FileId,&b.FileId,sizeof(a.FileId)) == 0;
}

inline std::string Files::session_digest(const fs::path& folder) {
    const auto names = inventory(folder / L"runtime",*this);
    std::map<std::string,std::string> aliases;
    std::vector<unsigned char> data(256*1024);
    Sha256 total;
    for (const auto& name : names) {
        std::string value;
        if (auto match = aliases.find(name); match != aliases.end()) {
            value = std::move(match->second);
            aliases.erase(match);
        } else {
            BY_HANDLE_FILE_INFORMATION info{};
            const auto file = open(folder / name,Status::resources,&info);
            std::string alias;
            if (info.nNumberOfLinks != 1) {
                expect(info.nNumberOfLinks == 2,Status::layout);
                alias = stream_alias(name);
                expect(std::binary_search(names.begin(),names.end(),alias),Status::layout);
                const auto paired = open(folder / alias,Status::resources,&info);
                expect(info.nNumberOfLinks == 2 && same_file(file,paired),Status::layout);
            }
            // Both names are now held read-only. Independent copies are always hashed separately.
            value = contents(file,size(file,Status::resources),Status::resources,data);
            if (!alias.empty()) aliases.emplace(alias,value);
        }
        auto row = name + '\t' + value + '\n';
        total.add(reinterpret_cast<unsigned char*>(row.data()),static_cast<DWORD>(row.size()));
    }
    expect(aliases.empty(),Status::layout);
    return total.finish();
}

inline constexpr std::string_view vfs_configuration =
    "[vfs]\nenabled=true\nenable_stream_overrides=true\n"
    "log_redirects=true\nlog_first_hits=true\nallow_rpf_overrides=false\n"
    "enable_xml_patches=true\n";
} // namespace vehicle_forge
