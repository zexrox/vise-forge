#pragma once

#include "natives.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <optional>

namespace vise_menu::addon_spawn {

// Use the streamed model box rather than the previous car's elevation.
// The first choice is the normal menu position. Search either side of it,
// one candidate per existing spawn poll. Never move a parked vehicle.
struct Footprint {
    float width, length, lift;
};

inline std::optional<Footprint> footprint(vise::Vec3 lo, vise::Vec3 hi) noexcept {
    const float w = hi.x - lo.x;
    const float l = hi.y - lo.y;
    if (!(w > 0 && l > 0 && hi.z > lo.z) || !std::isfinite(lo.z) ||
        !std::isfinite(hi.z) || !std::isfinite(w) || !std::isfinite(l) ||
        std::abs(lo.z) > 30.f ||
        std::hypot(std::max(std::abs(lo.x), std::abs(hi.x)),
                   std::max(std::abs(lo.y), std::abs(hi.y))) > 30.f)
        return std::nullopt;
    return Footprint{w, l, std::max(0.f, -lo.z)};
}

inline constexpr std::array<int, 5> lanes{0, 1, -1, 2, -2};

template <typename Ground, typename Clear>
std::optional<vise::Vec3> sample(vise::Vec3 preferred, float heading,
                                 Footprint box, std::size_t index,
                                 Ground ground, Clear clear) noexcept {
    if (index >= lanes.size() || !std::isfinite(heading)) return std::nullopt;
    const float dx = std::cos(heading);
    const float dy = std::sin(heading);
    const float margin = 0.6f;
    const float separation = 0.5f * std::hypot(box.width, box.length) + margin;
    const float step = lanes[index] * std::max(box.width + margin, separation + 0.1f);
    const float x = preferred.x + dx * step;
    const float y = preferred.y + dy * step;
    if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(preferred.z))
        return std::nullopt;

    // Reject unloaded ground, another storey, steep banks and abrupt
    // transitions under either end of the chassis. Preserve the heading.
    const auto middle = ground(vise::Vec3{x, y, preferred.z + 1.f});
    if (!middle || !std::isfinite(*middle) ||
        *middle > preferred.z || *middle < preferred.z - 5.f) return std::nullopt;
    float high = *middle;
    for (const float end : {-0.4f, 0.4f}) {
        const float reach = end * box.length;
        const auto z = ground(vise::Vec3{x - dy * reach, y + dx * reach, preferred.z + 1.f});
        if (!z || !std::isfinite(*z) || std::abs(*middle - *z) > 0.35f * std::abs(reach))
            return std::nullopt;
        high = std::max(high, *z);
    }

    vise::Vec3 point{x, y, high + box.lift + 0.12f};
    if (!clear(point, separation)) return std::nullopt;
    return point;
}

inline std::optional<vise::Vec3> landing(const natives::Invoker& inv, uint64_t model,
                                         vise::Vec3 preferred, float heading, std::size_t index,
                                         vise::NativeHandle previous = {}) noexcept {
    natives::AlignedVec3 lo{}, hi{};
    inv.call<void>(natives::hash::GET_MODEL_DIMENSIONS, model, &lo, &hi);
    auto box = footprint(lo.to_vec3(), hi.to_vec3());
    if (!box) return std::nullopt;
    // A freshly created vehicle may not yet be in the traffic query.
    std::optional<vise::Vec3> last;
    if (previous.valid() && inv.call<bool>(natives::hash::DOES_ENTITY_EXIST, previous))
        last = inv.call<vise::Vec3>(natives::hash::GET_ENTITY_COORDS, previous, true);
    return sample(preferred, heading, *box, index,
        [&](vise::Vec3 probe) -> std::optional<float> {
            natives::AlignedVec3 normal{};
            float z{};
            if (!inv.call<bool>(natives::hash::GET_GROUND_Z_AND_NORMAL, probe, &z, &normal) ||
                !std::isfinite(normal.z) || normal.z < 0.85f) return std::nullopt;
            return z;
        },
        [&](vise::Vec3 point, float radius) {
            if (last && std::hypot(last->x - point.x, last->y - point.y) < radius &&
                std::abs(last->z - point.z) < radius) return false;
            vise::NativeCall call{};
            natives::Invoker::push_arg(call, point);
            call.push_f32(radius);
            call.push_u64(0); // any nearby model
            call.push_i32(71);
            return inv.call_raw(natives::hash::GET_CLOSEST_VEHICLE, call) &&
                   call.ctx.return_count >= 2 && !call.return_handle().valid();
        });
}

} // namespace vise_menu::addon_spawn
