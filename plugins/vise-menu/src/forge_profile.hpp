// This path is only for the verified add-on index. User settings have their
// own per-installation location outside the mods tree in forge_preferences.hpp.
#pragma once

#include <filesystem>
#include <string>
#include <windows.h>

namespace forge_index {
inline std::filesystem::path profile_root(const std::filesystem::path& resources) {
    namespace fs = std::filesystem;
    const auto variable = [](const wchar_t* name) {
        const auto n = GetEnvironmentVariableW(name, nullptr, 0);
        if (!n) return fs::path{};
        std::wstring value(n,0);
        if (GetEnvironmentVariableW(name,value.data(),n)+1 != n) return fs::path{};
        value.resize(n-1);
        return fs::path(value);
    };
    constexpr auto* key = L"VISE_FORGE_PROFILE_ROOT";
    if (!GetEnvironmentVariableW(key,nullptr,0)) return variable(L"LOCALAPPDATA");
    const auto root = variable(key);
    if (!root.is_absolute() || root / L"VehicleForge/session/resources.tsv" != resources) return {};
    std::error_code ec;
    // A missing managed index must not select an unrelated legacy installation.
    if (!fs::is_regular_file(fs::symlink_status(root / L"VehicleForge/addons.tsv",ec)) || ec) return {};
    return root;
}
} // namespace forge_index
