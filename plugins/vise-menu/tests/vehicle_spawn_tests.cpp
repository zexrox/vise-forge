#include "vehicle_spawn.hpp"

#include <array>
#include <bit>
#include <cstdio>
#include <limits>
#include <type_traits>

namespace {
using namespace vise_menu;
using namespace vise_menu::scarlett;
namespace hash = natives::hash;
int failures = 0;
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #expr); ++failures; } } while (false)

constexpr uint64_t closest = 0xC9BAE7E4AD0BA2FCULL;
constexpr uint64_t mission_query = 0xB24B442EEC7E6F09ULL;
constexpr uint64_t owned = 0x341ECCCD9DD4E67FULL;
constexpr uint64_t phoenix = 0x1234567890abcdefULL;
constexpr uint64_t deviant = phoenix + 1;
constexpr vise::Vec3 target{40, -15, 3};
constexpr size_t slot = 363;
constexpr uint32_t active = 0xdffff;
constexpr uint32_t released = 0xe0012;

// The real acquisition code reads through a synthetic address space. The
// native host rejects malformed calls and counts any use after stream-out.
struct Fixture {
    static constexpr uintptr_t storage = 0x100000, states = 0x200000, archetype = 0x300000;
    static constexpr uintptr_t vehicle = storage + slot * 0x100;
    static constexpr uint32_t count = 365;
    VehiclePoolSnapshot before{storage, 0x100, count, states, 0x1ffff, {}, {}};
    std::array<uint32_t, count> now{};
    vise_host_api_v1 api{};
    natives::Invoker inv;
    vise::NativeHandle published{42, 17}, result{};
    vise::Vec3 pos = target;
    uintptr_t resolved = vehicle;
    uint64_t raw_model = phoenix, script_model = phoenix, fail = 0, short_reply = 0;
    uint32_t ecs = 0x40000 + slot;
    uint8_t type = 2;
    bool present = true, is_mission = false, ours = false, moved = false, readable = true;
    int passenger = -2, calls = 0, handles = 0, seats = 0, reads = 0;
    int release_after = -1, recycle_after = -1, changed_after = -1;
    bool stale = false, takeover = false;

    Fixture() {
        before.states.resize(count, 0xc0012);
        before.phases.resize(count);
        now.fill(0xc0012);
        now[slot] = active;
        api.size = sizeof(api);
        api.abi_major = VISE_ABI_MAJOR;
        api.abi_minor = VISE_ABI_MINOR;
        api.ctx = this;
        api.query_capability = capability;
        api.invoke_native = invoke;
        inv.bind(&api);
    }

    static vise_status_t VISE_CALL capability(void*, vise_str_view_t, int32_t* available) {
        *available = 1;
        return VISE_OK;
    }

    static vise_status_t VISE_CALL invoke(void* ctx, uint64_t op, vise_native_ctx_v1* c) {
        auto& f = *static_cast<Fixture*>(ctx);
        ++f.calls;
        if (op == f.fail) return VISE_ERR_UNAVAILABLE;
        if (op == closest) {
            CHECK(c->arg_count == 5 && c->args[2] == std::bit_cast<uint32_t>(30.f) &&
                  c->args[3] == phoenix && c->args[4] == 70);
            c->return_count = 2;
            c->returns[0] = f.published.lo;
            c->returns[1] = f.published.hi;
        } else {
            ++f.handles;
            CHECK(!f.stale && c->args[0] == f.published.lo && c->args[1] == f.published.hi);
            CHECK(c->arg_count == (op == hash::GET_PED_IN_VEHICLE_SEAT || op == hash::GET_ENTITY_COORDS ? 3u : 2u));
            c->return_count = 1;
            if (op == hash::DOES_ENTITY_EXIST) c->returns[0] = f.present;
            else if (op == hash::GET_ENTITY_MODEL) c->returns[0] = f.script_model;
            else if (op == mission_query) c->returns[0] = f.is_mission;
            else if (op == owned) c->returns[0] = f.ours;
            else if (op == hash::GET_ENTITY_COORDS) {
                vise::NativeCall packed{};
                packed.push_vec3(f.pos);
                c->return_count = 2;
                c->returns[0] = packed.ctx.args[0];
                c->returns[1] = packed.ctx.args[1];
            } else if (op == hash::GET_PED_IN_VEHICLE_SEAT) {
                ++f.seats;
                if (f.takeover && f.seats == 16) {
                    f.is_mission = true;
                    f.ours = false;
                }
                c->return_count = 2;
                c->returns[0] = 0;
                c->returns[1] = static_cast<int32_t>(c->args[2]) == f.passenger ? 123 : 0;
            } else {
                CHECK(false);
                return VISE_ERR_INVALID_ARG;
            }
        }
        if (op == f.short_reply) --c->return_count;
        if (f.calls == f.release_after) { f.now[slot] = released; f.stale = true; }
        if (f.calls == f.recycle_after) { f.now[slot] = 0xfffff; f.stale = true; }
        if (f.calls == f.changed_after) { f.ecs ^= 0x400000; f.stale = true; }
        return VISE_OK;
    }

    bool read(uintptr_t address, auto& value) {
        ++reads;
        if (!readable) return false;
        using T = std::remove_reference_t<decltype(value)>;
        if constexpr (sizeof(T) == 1) {
            if ((address & 255) != 0x30) return false;
            value = type;
        } else if constexpr (sizeof(T) == 4) {
            if (address >= states && address < states + count * 4) value = now[(address - states) / 4];
            else if ((address & 255) == 0x9c)
                value = address == vehicle + 0x9c ? ecs : 0x40000 + uint32_t((address - storage) / 256);
            else return false;
        } else {
            if (address == archetype + 0x60) value = raw_model;
            else if ((address & 255) == 0x20) value = archetype;
            else return false;
        }
        return true;
    }

    int poll(bool addon = false) {
        const auto copy = now;
        result = {1234, 4567};
        const int status = spawn::acquire(inv, before, copy, phoenix, target, addon, result,
            [&](uintptr_t a, auto& v) { return read(a, v); },
            [&](vise::NativeHandle h) { CHECK(spawn::callable(h)); return resolved; },
            [&] { return !moved; });
        if (status == 1) CHECK(result.lo == published.lo && result.hi == published.hi);
        else CHECK(!result.valid());
        return status;
    }
};

void test_transition_and_publication() {
    CHECK(spawn::occupied(active, 0x1ffff));
    CHECK(!spawn::occupied(released, 0x1ffff));
    Fixture layout;
    auto moved = layout.before;
    CHECK(spawn::same_pool(layout.before, moved));
    ++moved.slots;
    CHECK(!spawn::same_pool(layout.before, moved));
    moved = layout.before;
    ++moved.stride;
    CHECK(!spawn::same_pool(layout.before, moved));
    moved = layout.before;
    --moved.capacity;
    CHECK(!spawn::same_pool(layout.before, moved));
    Fixture old;
    old.before.states[slot] = active;
    old.now[slot] = released;
    CHECK(old.poll() == 0 && old.reads == 0 && old.calls == 0);
    old.now[slot] = 0xfffff;
    CHECK(old.poll() == 0 && old.calls == 0);

    Fixture stock;
    stock.published = {};
    CHECK(stock.poll() == 0 && stock.handles == 0);
    stock.published = {42, 17};
    CHECK(stock.poll() == 1 && stock.seats == 16);
    Fixture clone;
    clone.before.states[slot-1] = clone.now[slot-1] = active;
    clone.resolved -= 256;
    CHECK(clone.poll() == 0 && clone.handles == 0);
    clone.resolved += 256;
    CHECK(clone.poll() == 1);
    Fixture duplicate;
    duplicate.now[slot+1] = active;
    CHECK(duplicate.poll() == 2 && duplicate.calls == 0);
    Fixture retry;
    retry.raw_model = deviant;
    CHECK(retry.poll() == 0 && retry.calls == 0);
    retry.now[slot] = released;
    CHECK(retry.poll() == 0);
    retry.raw_model = phoenix;
    retry.now[slot] = 0xfffff;
    CHECK(retry.poll() == 0 && retry.calls == 0);

    Fixture between_polls;
    between_polls.now[slot] = 0xfffff;
    CHECK(between_polls.poll() == 0 && !between_polls.calls);

    Fixture unseen;
    unseen.now[slot] = released;
    CHECK(unseen.poll() == 0);
    unseen.now[slot] = 0xfffff;
    CHECK(unseen.poll() == 0 && unseen.calls == 0);

    Fixture observed;
    observed.published = {};
    CHECK(observed.poll() == 0);
    observed.now[slot] = observed.before.states[slot];
    CHECK(observed.poll() == 0);
    observed.now[slot] = active;
    observed.published = {42, 17};
    CHECK(observed.poll() == 0 && !observed.handles);
    Fixture recycled;
    recycled.published = {};
    CHECK(recycled.poll() == 0);
    recycled.published = {42, 17};
    recycled.now[slot] = 0xfffff;
    CHECK(recycled.poll() == 0 && recycled.handles == 0);
    recycled.now[slot] = active;
    CHECK(recycled.poll() == 0 && recycled.handles == 0);

    Fixture settling;
    settling.readable = false;
    CHECK(settling.poll(true) == 0 && !settling.handles);
    settling.readable = true;
    CHECK(settling.poll(true) == 1);

    Fixture addon;
    addon.now[slot] = addon.before.states[slot];
    CHECK(addon.poll(true) == 0 && addon.handles == 0);
    addon.resolved = Fixture::storage + Fixture::count * 256;
    CHECK(addon.poll(true) == 0); // Clear area alone does not prove ownership.
    addon.ours = true;
    CHECK(addon.poll() == 0 && addon.poll(true) == 1);
    addon.pos.x += 6.f;
    CHECK(addon.poll(true) == 0);

    Fixture placed;
    placed.pos.x += 25.f;
    CHECK(placed.poll() == 0);
    Fixture owned_placement;
    owned_placement.ours = true;
    owned_placement.pos.x += 25.f;
    CHECK(owned_placement.poll() == 1);
    owned_placement.pos.x += 0.1f;
    CHECK(owned_placement.poll() == 0);
}

void test_incomplete_and_unrelated() {
    Fixture competing;
    competing.takeover = true;
    CHECK(competing.poll() == 0 && competing.seats == 16);
    Fixture f;
    f.moved = true;
    CHECK(f.poll() == -1);
    f.moved = false;
    f.readable = false;
    CHECK(f.poll() == 0);
    f.readable = true;
    f.type = 1;
    CHECK(f.poll() == 0);
    f.type = 2;
    f.ecs = 0x40000 + slot - 1;
    CHECK(f.poll() == 0);
    f.ecs = 0x60000 + slot;
    CHECK(f.poll() == 0 && !f.calls);
    f.ecs = 0x40000 + slot;
    for (auto h : {vise::NativeHandle{UINT32_MAX, 0}, {0, UINT32_MAX},
                   {0xffffffff00000000ULL, 0}, {0, 0xffffffff00000000ULL}}) {
        f.published = h;
        CHECK(f.poll() == 0 && f.handles == 0);
    }
    f.published = {42, 17};
    f.present = false;
    CHECK(f.poll() == 0);
    f.present = true;
    Fixture wrong;
    wrong.script_model = deviant;
    CHECK(wrong.poll() == 0);
    wrong.script_model = phoenix;
    CHECK(wrong.poll() == 0);
    Fixture distant;
    distant.pos.x += 6.f;
    CHECK(distant.poll() == 0);
    f.pos.x = std::numeric_limits<float>::quiet_NaN();
    CHECK(f.poll() == 0);
    f.pos = target;
    Fixture foreign;
    foreign.is_mission = true;
    CHECK(foreign.poll() == 0);
    foreign.is_mission = false;
    CHECK(foreign.poll() == 0);
    for (int seat = -1; seat <= 14; ++seat) {
        Fixture traffic;
        traffic.passenger = seat;
        CHECK(traffic.poll() == 0);
        traffic.passenger = -2;
        const auto calls = traffic.calls;
        CHECK(traffic.poll() == 0 && traffic.calls == calls);
    }
    CHECK(f.poll() == 1);
    f.before.states.pop_back();
    CHECK(f.poll() == -1);
}

void test_interleavings() {
    Fixture prior;
    prior.short_reply = closest;
    CHECK(!spawn::closest(prior.inv, target, phoenix).has_value());
    prior.short_reply = 0;
    prior.published = {};
    const auto empty = spawn::closest(prior.inv, target, phoenix);
    CHECK(empty.has_value() && !empty->valid());

    Fixture control;
    control.is_mission = control.ours = true;
    CHECK(control.poll() == 1);
    for (int i = 1; i <= control.calls; ++i) {
        Fixture release, recycle, changed;
        for (auto* f : {&release, &recycle, &changed}) f->is_mission = f->ours = true;
        release.release_after = recycle.recycle_after = changed.changed_after = i;
        CHECK(release.poll() == 0 && release.calls == i);
        CHECK(recycle.poll() == 0 && recycle.calls == i);
        CHECK(changed.poll() == 0 && changed.calls == i);
    }
    for (auto op : {closest, hash::DOES_ENTITY_EXIST, hash::GET_ENTITY_MODEL, hash::GET_ENTITY_COORDS,
                    mission_query, owned, hash::GET_PED_IN_VEHICLE_SEAT}) {
        Fixture f;
        f.is_mission = f.ours = true;
        f.fail = op;
        CHECK(f.poll() == 0);
        f.fail = 0;
        f.short_reply = op;
        CHECK(f.poll() == 0);
        f.short_reply = 0;
        CHECK(f.poll() == 1); // Unavailable replies can recover.
    }
}
} // namespace

int main() {
    test_transition_and_publication();
    test_incomplete_and_unrelated();
    test_interleavings();
    if (failures) return 1;
    std::puts("Vehicle spawn acquisition passed");
}
