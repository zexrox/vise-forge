#pragma once

#include "natives.hpp"

namespace vise_menu {

struct TrackedAddon {
    vise::NativeHandle handle{};
    uint64_t model{};

    TrackedAddon() = default;
    TrackedAddon(vise::NativeHandle h, uint64_t hash) : handle(h), model(hash) {}

    enum class Result {
        NoMatch, Occupied, NotOwned, Busy, Unavailable, Requested, Pending, TimedOut, Confirmed
    };

    bool pending() const noexcept { return deadline > 0.0; }
    bool unresolved() const noexcept { return pending() || timed_out; }

    Result request(const natives::Invoker& inv, double now, bool spawning) {
        if (pending() || spawning) return Result::Busy;
        if (!handle.valid() || !model) return Result::NoMatch;

        const auto present = natives::query_entity_bool(inv, natives::hash::DOES_ENTITY_EXIST, handle);
        if (!present.has_value()) return Result::Unavailable;
        if (!*present) return timed_out ? confirm() : Result::NoMatch;
        vise::NativeCall model_call{};
        model_call.push_handle(handle);
        if (!inv.call_raw(natives::hash::GET_ENTITY_MODEL, model_call) || !model_call.ctx.return_count)
            return Result::Unavailable;
        if (model_call.return_u64() != model) return Result::NoMatch;

        for (int seat = -1; seat <= 14; ++seat) {
            vise::NativeCall call{};
            call.push_handle(handle);
            call.push_i32(seat);
            if (!inv.call_raw(natives::hash::GET_PED_IN_VEHICLE_SEAT, call) ||
                call.ctx.return_count < 2u) return Result::Unavailable;
            if (call.return_handle().valid()) return Result::Occupied;
        }

        // Never take ownership to satisfy a removal request.
        constexpr uint64_t belongs_to_script = 0x341ECCCD9DD4E67FULL;
        const auto owned = natives::query_entity_bool(inv, belongs_to_script, handle);
        if (!owned.has_value()) return Result::Unavailable;
        if (!*owned) return Result::NotOwned;

        // The native can clear its input before destruction. Pass a copy.
        if (!natives::delete_vehicle_safe(inv, handle)) return Result::Unavailable;
        deadline = now + 5.0;
        timed_out = false;
        return Result::Requested;
    }

    Result poll(const natives::Invoker& inv, double now) {
        if (!unresolved()) return Result::NoMatch;
        const auto present = natives::query_entity_bool(inv, natives::hash::DOES_ENTITY_EXIST, handle);
        if (present.has_value() && !*present) return confirm();
        if (now < deadline) return Result::Pending;
        deadline = 0.0;
        timed_out = true;
        return Result::TimedOut;
    }

private:
    double deadline{};
    bool timed_out{};

    Result confirm() {
        *this = {};
        return Result::Confirmed;
    }
};

} // namespace vise_menu
