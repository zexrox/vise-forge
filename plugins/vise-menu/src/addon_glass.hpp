#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <span>

namespace vise_menu::glass {
enum class Request { Lower, Raise, Break };
struct Pane {
    int32_t index;
    const char* label;
    bool rolls;
};
// Script slots are not skeleton indices. Only movable side panes have
// layout-defined regulators. Keep the centre/auxiliary slots out of the UI.
inline constexpr std::array<Pane, 6> panes{{
    {0, "Front Left", true}, {1, "Front Right", true},
    {2, "Rear Left", true}, {3, "Rear Right", true},
    {6, "Windscreen", false}, {7, "Rear Windscreen", false},
}};
inline bool installed(std::span<const uint64_t> models, uint64_t model) noexcept {
    return model && std::find(models.begin(), models.end(), model) != models.end();
}
inline bool allowed(std::span<const uint64_t> models, uint64_t model, int32_t slot, Request request) noexcept {
    if (!installed(models, model)) return false;
    for (auto pane : panes) {
        if (pane.index == slot) return request == Request::Break ||
            (pane.rolls && (request == Request::Lower || request == Request::Raise));
    }
    return false;
}
} // namespace vise_menu::glass
