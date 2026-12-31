#pragma once

#include "../src/natives.hpp"

namespace vise_menu::tests {

// A delete clears the argument, but only the fixture decides when the entity disappears.
struct RemovalHost {
    static constexpr vise::NativeHandle vehicle{0x1122334455667788ULL, 0x99AABBCCDD001122ULL};
    static constexpr uint64_t model = 0xA123456789012345ULL;
    static constexpr uint64_t belongs_to_script = 0x341ECCCD9DD4E67FULL;

    vise_host_api_v1 api{};
    natives::Invoker inv{};
    bool present = true;
    bool owned = true;
    uint64_t actual_model = model;
    int occupied_seat = -2;
    uint64_t fail_call = 0;
    uint64_t short_reply = 0;
    int deletes = 0;
    int takeovers = 0;
    int deferred = 0;
    int unexpected = 0;
    int removed_blip = 0;

    RemovalHost() {
        api.size = sizeof(api);
        api.abi_major = VISE_ABI_MAJOR;
        api.abi_minor = VISE_ABI_MINOR;
        api.ctx = this;
        api.query_capability = capability;
        api.invoke_native = invoke;
        inv.bind(&api);
    }

    static vise_status_t VISE_CALL capability(void*, vise_str_view_t name, int32_t* out) {
        *out = std::string_view(name.data, name.len) == "natives";
        return VISE_OK;
    }

    static vise_status_t VISE_CALL invoke(void* ctx, uint64_t hash, vise_native_ctx_v1* call) {
        auto& self = *static_cast<RemovalHost*>(ctx);
        const auto reject = [&] {
            ++self.unexpected;
            return VISE_ERR_INVALID_ARG;
        };
        if (hash == natives::hash::DELETE_VEHICLE) {
            ++self.deletes;
            if (call->arg_count != 1 || !call->args[0] || call->args[0] % 16) return reject();
            auto* target = reinterpret_cast<natives::AlignedHandle*>(call->args[0]);
            if (target->lo != vehicle.lo || target->hi != vehicle.hi) return reject();
            *target = {};
            return self.fail_call == hash ? VISE_ERR_UNAVAILABLE : VISE_OK;
        }

        if (hash == natives::hash::DOES_BLIP_EXIST) {
            if (call->arg_count != 1 || call->args[0] != 17) return reject();
            call->return_count = 1;
            call->returns[0] = 1;
            return VISE_OK;
        }
        if (hash == natives::hash::REMOVE_BLIP) {
            if (call->arg_count != 1 || !call->args[0]) return reject();
            self.removed_blip = *reinterpret_cast<int32_t*>(call->args[0]);
            return VISE_OK;
        }

        if (hash == natives::hash::GET_PLAYER_PED || hash == natives::hash::PLAYER_PED_ID) {
            call->return_count = 2;
            call->returns[0] = call->returns[1] = 0;
            return VISE_OK;
        }
        if (hash == natives::hash::SET_ENTITY_AS_MISSION_ENTITY ||
            hash == natives::hash::DELETE_ENTITY_DEFERRED) {
            if (call->args[0] != vehicle.lo || call->args[1] != vehicle.hi) return reject();
            if (hash == natives::hash::SET_ENTITY_AS_MISSION_ENTITY) ++self.takeovers;
            else ++self.deferred;
            return VISE_OK;
        }

        const bool seat = hash == natives::hash::GET_PED_IN_VEHICLE_SEAT;
        if (call->arg_count != (seat ? 3u : 2u) ||
            call->args[0] != vehicle.lo || call->args[1] != vehicle.hi) return reject();
        if (self.fail_call == hash) return VISE_ERR_UNAVAILABLE;
        call->return_count = seat ? 2u : 1u;
        if (hash == natives::hash::DOES_ENTITY_EXIST) call->returns[0] = self.present;
        else if (hash == natives::hash::GET_ENTITY_MODEL) call->returns[0] = self.actual_model;
        else if (hash == belongs_to_script) call->returns[0] = self.owned;
        else if (seat) {
            const auto index = static_cast<int32_t>(call->args[2]);
            if (index < -1 || index > 14) return reject();
            call->returns[0] = 0;
            call->returns[1] = index == self.occupied_seat ? 42u : 0u;
        } else return reject();
        if (self.short_reply == hash) --call->return_count;
        return VISE_OK;
    }
};

} // namespace vise_menu::tests
