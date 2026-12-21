#pragma once

#include "natives.hpp"

#include <cmath>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace vise_menu::scarlett {

struct VehiclePoolSnapshot {
    uintptr_t storage = 0;
    uint32_t stride = 0;
    uint32_t capacity = 0;
    uintptr_t slots = 0;
    uint32_t mask = 0;
    std::vector<uint32_t> states;
    enum class Phase : uint8_t { Waiting, Observed, Retired };
    std::vector<Phase> phases;
};

namespace spawn {

inline bool occupied(uint32_t state, uint32_t mask) noexcept {
    // Occupied slots have all index bits set. Free slots can still contain
    // the last vehicle's type, model and even a plausible-looking handle.
    return (state & mask) == mask;
}

inline bool callable(vise::NativeHandle h) noexcept {
    // An all-ones lane can be an unsettled entity key.
    return h.valid() && uint32_t(h.lo) != UINT32_MAX && uint32_t(h.lo >> 32) != UINT32_MAX &&
           uint32_t(h.hi) != UINT32_MAX && uint32_t(h.hi >> 32) != UINT32_MAX;
}

inline bool finite(vise::Vec3 p) noexcept {
    return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z);
}

inline std::optional<vise::NativeHandle> closest(const natives::Invoker& inv, vise::Vec3 target,
                                                uint64_t model) noexcept {
    constexpr uint64_t get_closest_vehicle = 0xC9BAE7E4AD0BA2FCULL;
    vise::NativeCall call{};
    call.push_vec3(target);
    call.push_f32(30.0f);
    call.push_u64(model);
    call.push_i32(70);
    if (!inv.call_raw(get_closest_vehicle, call) || call.ctx.return_count < 2) return std::nullopt;
    const auto handle = call.return_handle();
    if (handle.valid() && !callable(handle)) return std::nullopt;
    return handle;
}

template<class Pool>
bool same_pool(const VehiclePoolSnapshot& before, const Pool& now) noexcept {
    return before.storage == now.storage && before.stride == now.stride &&
           before.capacity == now.capacity && before.slots == now.slots && before.mask == now.mask;
}

struct Candidate {
    uintptr_t entity{};
    uintptr_t archetype{};
    uint32_t ecs{};
    bool operator==(const Candidate&) const = default;
};

template<class Read>
bool describe(Read read, uintptr_t entity, uint64_t model, Candidate& out) noexcept {
    uint8_t type{};
    uint64_t hash{};
    out.entity = entity;
    return entity >= 0x10000 && entity <= UINTPTR_MAX - 0x100 &&
           read(entity + 0x30, type) && type == 2 &&
           read(entity + 0x20, out.archetype) && out.archetype >= 0x10000 &&
           out.archetype <= UINTPTR_MAX - 0x68 && read(out.archetype + 0x60, hash) &&
           hash == model && read(entity + 0x9c, out.ecs) && (out.ecs & 0x3e0000) == 0x40000;
}

// Only query the game with a published handle. A raw slot, even a fresh one,
// need not have a script handle yet. Recheck identity between native calls.
template<class Stable, class Reject>
bool usable(const natives::Invoker& inv, vise::NativeHandle handle, uint64_t model,
            vise::Vec3 target, bool outside_pool, Stable stable, Reject reject) noexcept {
    if (!stable() || !natives::query_entity_bool(inv, natives::hash::DOES_ENTITY_EXIST, handle).value_or(false))
        return false;
    vise::NativeCall call{};
    call.push_handle(handle);
    if (!stable() || !inv.call_raw(natives::hash::GET_ENTITY_MODEL, call) ||
        !call.ctx.return_count) return false;
    if (call.return_u64() != model) return reject();
    call.reset();
    call.push_handle(handle);
    call.push_bool(true);
    if (!stable() || !inv.call_raw(natives::hash::GET_ENTITY_COORDS, call) || call.ctx.return_count < 2)
        return false;
    const auto p = call.return_vec3();
    if (!finite(p)) return false;
    const auto distance = std::hypot(p.x - target.x, p.y - target.y, p.z - target.z);
    const bool close = distance < 6.f;
    if (distance > 25.f || (outside_pool && !close)) return reject();

    for (int32_t seat = 14; seat >= -1; --seat) {
        call.reset();
        call.push_handle(handle);
        call.push_i32(seat);
        if (!stable() || !inv.call_raw(natives::hash::GET_PED_IN_VEHICLE_SEAT, call) ||
            call.ctx.return_count < 2) return false;
        if (call.return_handle().valid()) return reject();
    }

    // A different script can take ownership during the seat checks.
    constexpr uint64_t is_mission_entity = 0xB24B442EEC7E6F09ULL;
    constexpr uint64_t belongs_to_script = 0x341ECCCD9DD4E67FULL;
    if (!stable()) return false;
    const auto mission = natives::query_entity_bool(inv, is_mission_entity, handle);
    if (!mission) return false;
    // A clear area isn't provenance. Require script ownership for the
    // outside-pool fallback and for placements beyond the close radius.
    if (*mission || outside_pool || !close) {
        if (!stable()) return false;
        const auto ours = natives::query_entity_bool(inv, belongs_to_script, handle);
        if (!ours) return false;
        if (!*ours) return reject();
    }
    return stable();
}

template<class Read, class Resolve, class PoolStable>
int acquire(const natives::Invoker& inv, VehiclePoolSnapshot& before, std::span<const uint32_t> after,
            uint64_t model, vise::Vec3 target, bool addon_area_clear, vise::NativeHandle& out,
            Read read, Resolve resolve, PoolStable pool_stable) noexcept {
    out = {};
    const auto n = before.capacity;
    if (!model || !finite(target) || !inv.ready() || !n || n > 16384 || before.stride != 0x100 ||
        before.mask != 0x1ffff || before.storage < 0x10000 || before.slots < 0x10000 ||
        before.storage > UINTPTR_MAX - n * before.stride || before.slots > UINTPTR_MAX - n * 4 ||
        before.states.size() != n || before.phases.size() != n || after.size() != n ||
        !pool_stable()) return -1;

    Candidate candidate{};
    size_t index = n;
    for (size_t i = 0; i < n; ++i) {
        if (occupied(before.states[i], before.mask)) continue; // existing or recycled
        using Phase = VehiclePoolSnapshot::Phase;
        auto& phase = before.phases[i];
        if (phase == Phase::Retired) continue;
        // The #13 release changed generation 6 to 7. Reject a generation
        // change even on the first poll: a whole lifetime may have elapsed.
        if ((after[i] ^ before.states[i]) & ~before.mask) {
            phase = Phase::Retired;
            continue;
        }
        if (!occupied(after[i], before.mask)) {
            if (phase == Phase::Observed) phase = Phase::Retired;
            continue;
        }
        phase = Phase::Observed;
        Candidate current{};
        if (!describe(read, before.storage + i * before.stride, model, current) ||
            (current.ecs & before.mask) != i) continue;
        if (index != n) return 2;
        index = i;
        candidate = current;
    }

    if (index == n && !addon_area_clear) return 0;
    const auto published = closest(inv, target, model);
    if (!published || !published->valid()) return 0;
    const auto handle = *published;
    if (index == n) {
        // The original add-on fallback can see vehicles outside this pool.
        // Never let it bypass a rejected, incomplete or recycled pool slot.
        const auto address = resolve(handle);
        if ((address >= before.storage && address < before.storage + n * before.stride) ||
            !describe(read, address, model, candidate)) return 0;
    }
    auto slot_stable = [&] {
        if (index == n) return true;
        uint32_t state{};
        if (!read(before.slots + index * 4, state)) return false;
        if (state == after[index]) return true;
        before.phases[index] = VehiclePoolSnapshot::Phase::Retired;
        return false;
    };
    auto stable = [&] {
        Candidate live{};
        return pool_stable() && slot_stable() && resolve(handle) == candidate.entity &&
               describe(read, candidate.entity, model, live) && live == candidate && slot_stable();
    };
    // A vehicle known to be unrelated must not become our spawn just
    // because its occupants or owner leave on a later poll. Missing
    // replies are retriable, so only definitive rejections retire a slot.
    auto reject = [&] {
        if (index != n) before.phases[index] = VehiclePoolSnapshot::Phase::Retired;
        return false;
    };
    if (!usable(inv, handle, model, target, index == n, stable, reject)) return 0;
    out = handle;
    return 1;
}

} // namespace spawn
} // namespace vise_menu::scarlett
