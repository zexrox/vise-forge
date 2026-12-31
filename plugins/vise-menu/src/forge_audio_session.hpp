// Optional Vehicle Forge engine session. A parameter file alone never grants
// authority to attach a voice to a game vehicle.
#pragma once

#include "addon_session.hpp"
#include "live_voice.hpp"
#include "vehicle_catalog.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

#include <windows.h>
#include <bcrypt.h>

namespace vise_menu::sound {
struct Recipe {
    std::string id;
    vf_engine::Preset preset{};
};
using Recipes = std::map<std::uint64_t, Recipe>;
using Bytes = std::span<const unsigned char>;
constexpr std::size_t header_size = 16, id_size = 48;
constexpr std::size_t record_size = 8 + id_size + sizeof(vf_engine::Preset) + 4;
constexpr std::size_t limit = header_size + forge_index::max_packages * record_size;
static_assert(record_size == 1388 && std::endian::native == std::endian::little);

inline void require(bool ok, const char* message) {
    if (!ok) throw std::invalid_argument(message);
}

template<class T> T get(Bytes bytes) {
    T value{};
    static_assert(std::is_trivially_copyable_v<T>);
    require(bytes.size() >= sizeof(T), "truncated engine parameters");
    std::memcpy(&value, bytes.data(), sizeof(T));
    return value;
}

inline std::uint32_t crc32(Bytes bytes) noexcept {
    std::uint32_t crc = 0xffffffffu;
    for (const auto b : bytes) {
        crc ^= b;
        for (int bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ ((crc & 1u) ? 0xedb88320u : 0u);
    }
    return ~crc;
}

inline std::wstring sha256(Bytes bytes) {
    BCRYPT_ALG_HANDLE provider = nullptr;
    require(bytes.size() <= limit &&
            BCryptOpenAlgorithmProvider(&provider, BCRYPT_SHA256_ALGORITHM, nullptr, 0) >= 0,
            "cannot open SHA-256 provider");
    unsigned char hash[32]{};
    const auto status = BCryptHash(provider, nullptr, 0, const_cast<PUCHAR>(bytes.data()),
                                   static_cast<ULONG>(bytes.size()), hash, sizeof(hash));
    BCryptCloseAlgorithmProvider(provider, 0);
    require(status >= 0, "cannot verify engine parameters");
    constexpr wchar_t hex[] = L"0123456789abcdef";
    std::wstring result;
    for (unsigned char b : hash) {
        result.push_back(hex[b >> 4]);
        result.push_back(hex[b & 15]);
    }
    return result;
}

inline Recipes parse(Bytes bytes, std::wstring_view digest, const std::vector<forge_index::Package>& packages) {
    require(bytes.size() >= header_size && bytes.size() <= limit &&
            std::memcmp(bytes.data(), "VFES01\r\n", 8) == 0, "wrong engine parameter format");
    const auto count = get<std::uint32_t>(bytes.subspan(8));
    require(count && count <= packages.size() && count <= forge_index::max_packages &&
            get<std::uint32_t>(bytes.subspan(12)) == record_size &&
            header_size + record_size * count == bytes.size(), "wrong engine session size");
    require(digest.size() == 64 && sha256(bytes) == digest, "engine session digest mismatch");

    Recipes result;
    for (std::size_t i = 0; i < count; ++i) {
        const auto row = bytes.subspan(header_size + i * record_size, record_size);
        require(crc32(row.first(record_size - 4)) == get<std::uint32_t>(row.last(4)),
                "engine record checksum mismatch");
        const auto key = get<std::uint64_t>(row);
        const auto field = row.subspan(8, id_size);
        const auto end = std::find(field.begin(), field.end(), 0);
        const std::string id(field.begin(), end);
        require(std::all_of(end, field.end(), [](auto c) { return !c; }) &&
                forge_index::valid_id(id) && key && vise_menu::natives::model_hash64(id) == key &&
                !find_catalog_vehicle_by_hash(key) && (result.empty() || key > result.rbegin()->first),
                "invalid or duplicate engine owner");
        require(std::count_if(packages.begin(), packages.end(), [&](const auto& pkg) {
                    return pkg.id == id || pkg.hash == key;
                }) == 1 && std::any_of(packages.begin(), packages.end(), [&](const auto& pkg) {
                    return pkg.id == id && pkg.hash == key;
                }), "engine owner absent from verified add-ons");
        const auto preset = get<vf_engine::Preset>(row.subspan(8 + id_size));
        require(vf_engine::valid(preset), "engine parameters out of range");
        result.emplace(key, Recipe{id, preset});
    }
    return result;
}

inline Recipes load(const std::filesystem::path& local, const std::filesystem::path& resources,
                    std::wstring_view digest) {
    namespace fs = std::filesystem;
    require(local.is_absolute() && resources.is_absolute(), "engine session path missing");
    const auto index = forge_index::load(local, resources);
    bool verified = false;
    require(index.status == forge_index::Status::ready && index.source == forge_index::Source::current &&
            !forge_index::startup_differs(resources, index.packages, &verified) && verified,
            "engine session is stale or unverified");
    const auto path = resources.parent_path() / L"engines.bin";
    const auto attributes = GetFileAttributesW(path.c_str());
    require(attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_REPARSE_POINT) &&
            fs::is_regular_file(fs::symlink_status(path)), "engine session file missing");
    const auto length = fs::file_size(path);
    require(length >= header_size && length <= limit, "engine session file size invalid");
    std::vector<unsigned char> data(static_cast<std::size_t>(length));
    std::ifstream input(path, std::ios::binary);
    require(input.read(reinterpret_cast<char*>(data.data()), static_cast<std::streamsize>(length)) &&
            input.peek() == std::char_traits<char>::eof() && !input.bad(), "cannot read engine session");
    return parse(data, digest, index.packages);
}

inline std::wstring environment(const wchar_t* name) {
    const auto length = GetEnvironmentVariableW(name, nullptr, 0);
    if (!length) return {};
    std::wstring text(length, 0);
    const auto copied = GetEnvironmentVariableW(name, text.data(), length);
    require(copied + 1 == length, "engine session environment changed");
    text.resize(copied);
    return text;
}
} // namespace vise_menu::sound
