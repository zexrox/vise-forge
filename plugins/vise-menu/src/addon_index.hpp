#pragma once
#include "natives.hpp"

#include <charconv>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

namespace forge_index {

inline constexpr std::size_t max_packages = 256;

enum class Source { current, legacy };
enum class Status { missing, unreadable, empty, invalid, partial, mismatch, ready };

struct Package {
    std::string id, name;
    uint64_t hash;
};

struct Snapshot {
    Status status;
    std::vector<Package> packages;
    Source source = Source::current;
};

inline bool valid_id(std::string_view id, Source source = Source::current) {
    if (id.empty() || id.size() > 48 ||
        id.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_") != id.npos) return false;
    // Vehicle Forge requires [a-z][a-z0-9_]{1,47}. Preserve the old reader for legacy lists.
    return source == Source::legacy || (id.size() >= 2 && id.front() >= 'a' && id.front() <= 'z');
}

// Validate UTF-8 without depending on the system code page or a Windows-only API.
inline bool valid_name(std::string_view name) {
    if (name.size() > 400 || name.find_first_not_of(' ') == name.npos) return false;
    for (std::size_t i = 0; i < name.size();) {
        const auto first = static_cast<unsigned char>(name[i++]);
        if (first < 0x20 || first == 0x7f) return false;
        if (first < 0x80) continue;
        if (first < 0xc2 || first > 0xf4) return false;
        const unsigned extra = first < 0xe0 ? 1 : first < 0xf0 ? 2 : 3;
        if (name.size() - i < extra) return false;
        // Exclude overlong encodings, UTF-16 surrogates and values above U+10FFFF.
        const auto second = static_cast<unsigned char>(name[i]);
        if ((first == 0xe0 && second < 0xa0) || (first == 0xed && second >= 0xa0) ||
            (first == 0xf0 && second < 0x90) || (first == 0xf4 && second >= 0x90)) return false;
        for (unsigned j = 0; j < extra; ++j) {
            if ((static_cast<unsigned char>(name[i++]) & 0xc0) != 0x80) return false;
        }
    }
    return true;
}

inline bool matches_hash(std::string_view text, size_t digits, uint64_t expected) {
    if (!expected || text.size() != digits ||
        text.find_first_not_of("0123456789abcdef") != text.npos) return false;
    uint64_t value{};
    return std::from_chars(text.data(), text.data() + digits, value, 16).ec == std::errc{} &&
           value == expected;
}

// Vehicle Forge supplies VISE_STARTUP_RESOURCES for the staged session.
// Only compare complete, recognizable sets. File age and legacy paths prove nothing.
inline bool startup_differs(const std::filesystem::path& path, const std::vector<Package>& packages, bool* verified = nullptr) {
    if (verified) *verified = false;
    namespace fs = std::filesystem;
    std::error_code ec;
    // At most five resources per model, each under 100 bytes in the writer's format.
    constexpr auto max_manifest_bytes = max_packages * 5 * 100;
    if (!path.is_absolute() || !fs::is_regular_file(fs::symlink_status(path, ec)) ||
        fs::file_size(path, ec) > max_manifest_bytes || ec) return false;

    std::ifstream input(path, std::ios::binary);
    std::unordered_set<std::string> files, models;
    constexpr std::string_view info = "_vehicleinfostr.zmt";
    std::string line;
    while (std::getline(input, line)) {
        if (line.ends_with('\r')) line.pop_back();
        const auto tab = line.find('\t');
        if (tab == line.npos || tab < 5 || tab > 80) return false;
        const auto file = line.substr(0, tab);
        const auto stem = file.substr(0, tab - 4);
        const auto hex = std::string_view(line).substr(tab + 1);
        // The producer reserves each stem across both fragment and metadata files.
        const bool fragment = file.ends_with(".zft");
        if (!files.insert(file).second || files.contains(stem + (fragment ? ".zmt" : ".zft"))) return false;
        if (fragment) {
            if (!matches_hash(hex, 16, vise_menu::natives::model_hash64(stem))) return false;
        } else if (file.ends_with(info) || file.ends_with("_handlinginfo.zmt")) {
            if (!matches_hash(hex, 8, vise_menu::natives::joaat32(stem))) return false;
            if (file.ends_with(info)) models.insert(file.substr(0, file.size() - info.size()));
        } else {
            return false;
        }
    }
    if (input.bad() || !input.eof() || models.empty()) return false;
    // Consume each resource exactly once, even when one ID looks like another model's tier.
    for (const auto& id : models) {
        if (!valid_id(id) || !files.erase(id + ".zft") || !files.erase(id + "_hi.zft") ||
            !files.erase(id + "_mid.zft") || !files.erase(id + "_vehicleinfostr.zmt")) return false;
        files.erase(id + "_handlinginfo.zmt");
    }
    if (!files.empty()) return false;

    std::unordered_set<std::string> listed;
    for (const auto& package : packages) {
        if (!valid_id(package.id)) return false; // Legacy-only IDs have no current startup equivalent.
        listed.insert(package.id);
    }
    if (verified) *verified = listed == models;
    return listed != models;
}

inline Snapshot load(const std::filesystem::path& local, const std::filesystem::path& resources = {}) {
    namespace fs = std::filesystem;
    if (local.empty()) return {Status::unreadable, {}};
    auto source = Source::current;
    auto path = local / "VehicleForge" / "addons.tsv";
    const auto missing = [](fs::file_status state, std::error_code ec) {
        return state.type() == fs::file_type::not_found &&
               (!ec || ec == std::errc::no_such_file_or_directory);
    };
    std::error_code ec;
    auto state = fs::symlink_status(path, ec);
    // Only absence permits fallback. An empty current index is authoritative.
    if (missing(state, ec)) {
        source = Source::legacy;
        path = local / "VehicleSDKStudio" / "addons.tsv";
        state = fs::symlink_status(path, ec);
        if (missing(state, ec)) return {Status::missing, {}};
    }
    if (ec || !fs::is_regular_file(state)) return {Status::unreadable, {}, source};
    std::ifstream input(path, std::ios::binary);
    if (!input) return {Status::unreadable, {}, source};

    Snapshot result{Status::empty, {}, source};
    bool rejected = false;
    std::string line;
    while (result.packages.size() < max_packages && std::getline(input, line)) {
        if (line.ends_with('\r')) line.pop_back();
        if (line.size() > 48 + 16 + 400 + 2) {
            rejected = true;
            continue;
        }
        std::istringstream row(line);
        std::string id, hex, name;
        if (!std::getline(row, id, '\t') || !std::getline(row, hex, '\t') ||
            !std::getline(row, name) || !valid_id(id, source) || !valid_name(name)) {
            rejected = true;
            continue;
        }
        const auto hash = vise_menu::natives::model_hash64(id);
        if (!matches_hash(hex, 16, hash)) {
            rejected = true;
            continue;
        }
        result.packages.push_back({id, name, hash});
    }
    // Do not compare a capped subset against the entire startup session.
    const bool complete = input.peek() == std::char_traits<char>::eof();
    if (input.bad()) return {Status::unreadable, {}, source};
    if (rejected) {
        result.status = result.packages.empty() ? Status::invalid : Status::partial;
    } else if (complete && startup_differs(resources, result.packages)) {
        result.status = Status::mismatch;
    } else if (!result.packages.empty()) {
        result.status = Status::ready;
    }
    return result;
}

} // namespace forge_index
