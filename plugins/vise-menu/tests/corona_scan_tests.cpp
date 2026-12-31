#include "corona_scan.hpp"
#include "inspection_frame.hpp"
#include "addon_glass.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <vector>

namespace {
namespace corona = vise_menu::scarlett::corona;

int failures{};
void check(bool ok, const char* name) {
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s\n", name);
        ++failures;
    }
}

struct Region { uintptr_t base{}, end{}; };
struct Pool {
    uintptr_t storage, slots;
    uint32_t stride, capacity, mask = 0x1ffff;
};

constexpr Pool vehicles{0x10000, 0x28000, 0x100, 384};
constexpr Pool lights{0x42000, 0x48000, 0x130, 64};
constexpr uintptr_t indices = 0x30000, owners = 0x40000, lists = 0x41000;
constexpr uintptr_t shared = 0x50000, fragmented = 0x60000, vtable = 0x7890;
constexpr uint32_t kOccupied = 0xdffff;
constexpr uint64_t stock = 11, addon = 12;
constexpr uintptr_t entity(size_t i) { return vehicles.storage + i * 0x100; }
constexpr uintptr_t index_of(size_t i) { return indices + 2 * (51 * i + 0x1c); }
constexpr uintptr_t lamp(size_t i) { return lights.storage + i * 0x130; }

// All keys are offsets into synthetic bytes. Independent model pages let us
// force more than 64 ranges before the sweep reaches the shared stock models.
struct Fixture {
    std::vector<unsigned char> bytes = std::vector<unsigned char>(0xe0000);
    std::array<uint32_t, vehicles.capacity> slots{};
    std::vector<uintptr_t> writes;
    size_t shared_queries{}, fragmented_queries{}, copies{};
    uintptr_t fail_copy{}, change_on_size{}, late_change{};
    unsigned key_reads{};

    template <class T>
    void put(uintptr_t key, T value) { std::memcpy(bytes.data() + key, &value, sizeof(value)); }

    Fixture() {
        slots.fill(kOccupied);
        put(shared + 0x60, stock);
        put(shared + 0x160, addon);
        for (size_t i = 0; i < slots.size(); ++i) {
            put(vehicles.slots + i * 4, kOccupied);
            put(entity(i) + 0x20, shared);
            put(entity(i) + 0x9c, 0x40000u | static_cast<uint32_t>(i));
            put(index_of(i), uint16_t{0xffff});
        }
    }

    void install(size_t vehicle, uint16_t component, bool is_addon, uint32_t count = 1) {
        put(entity(vehicle) + 0x20, shared + (is_addon ? 0x100 : 0));
        put(index_of(vehicle), component);
        const auto owner = owners + component * 0xf0;
        const auto list = lists + component * 0x100;
        put(owner, vtable);
        put(owner + 8, entity(vehicle) | 3);
        put(owner + 0x78, count);
        put(owner + 0x7c, count);
        put(owner + 0x80, list);
        for (size_t k = 0; k < count; ++k) {
            const auto j = component * 16 + k;
            put(list + 8 * k, lamp(j));
            put(lights.slots + j * 4, kOccupied);
            put(lamp(j) + 0xa0, static_cast<uint32_t>(k % 2) << 22);
            put(lamp(j) + 0xa8, 1.f);
        }
    }

    bool operator()(uintptr_t key, void* dst, size_t len, Region& range) {
        ++copies;
        if (key < vehicles.storage || key >= bytes.size() || len > bytes.size() - key) return false;
        if (key < range.base || key + len > range.end) {
            const auto start = key & ~uintptr_t{0xfff};
            if (start == shared) ++shared_queries;
            if (start >= fragmented) ++fragmented_queries;
            range = key < vehicles.slots ? Region{vehicles.storage, vehicles.slots}
                                         : Region{start, start + 0x1000};
        }
        if (key + len > range.end || key == fail_copy) {
            range = {};
            return false;
        }
        std::memcpy(dst, bytes.data() + key, len);
        if (change_on_size && key == lamp(0) + 0xa8) {
            bytes[change_on_size] ^= 2;
            change_on_size = 0;
        }
        if (late_change && key == lamp(0) + 0xa0 && ++key_reads == 2)
            bytes[late_change] ^= 2;
        return true;
    }

    void track(corona::ActiveSlots& active, uintptr_t address, bool confirmed = true) {
        corona::SweepReader<Region, Fixture> read(*this);
        active.track(vehicles, address, read, [confirmed] { return confirmed; });
    }

    void run(std::span<const uint64_t> models = {&addon, 1}, corona::ActiveSlots* active = nullptr) {
        corona::SweepReader<Region, Fixture> read(*this);
        corona::suppress(models, vehicles, lights, active ? std::span<const uint32_t>{} : slots, indices, owners, vtable, read,
            [&](uintptr_t key, float size) {
                writes.push_back(key);
                put(key, size);
            }, active);
    }
};

void test_search() {
    for (unsigned n = 0; n <= 2; ++n) {
        Fixture f;
        f.install(380, 0, false, 10);
        for (unsigned i = 1; i <= n; ++i) f.install(380 + i, static_cast<uint16_t>(i), true, 10);
        f.run({});
        check(!f.copies, "no verified models means no reads");
        f.run();
        std::vector<uintptr_t> expected;
        for (unsigned i = 1; i <= n; ++i)
            for (unsigned k = 0; k < 10; ++k) expected.push_back(lamp(16 * i + k) + 0xa8);
        check(f.writes == expected, "only matching add-ons, including multiple instances of one model");
        f.run();
        check(f.writes == expected, "no repeated writes to zero-sized sprites");
        check(f.shared_queries == 2, "range validity does not persist across sweeps");
    }
}

void test_events() {
    Fixture f;
    corona::ActiveSlots active;
    const auto run = [&] { f.run({&addon, 1}, &active); };
    f.install(0, 0, true);
    f.install(9, 1, true, 3);
    f.install(100, 2, false);
    f.put(lamp(18) + 0xa0, 2u << 22); // Indicator.
    f.track(active, 0);
    f.track(active, entity(5) + 1);
    f.track(active, entity(vehicles.capacity));
    run();
    check(!active.due(120) && !f.copies, "idle or invalid events perform no reads");
    f.track(active, entity(9));
    f.track(active, entity(9));
    f.track(active, entity(100));
    check(active.watches.size() == 2 && active.due(121) && !active.due(152) && active.due(153),
          "coalesced spawn and entry with bounded refresh rate");
    run();
    check(f.copies < vehicles.capacity / 3 && active.watches.size() == 1 && active.watches[0].slot == 9,
          "only requested slots, discard unrelated vehicle immediately");
    check(f.writes == std::vector<uintptr_t>{lamp(16) + 0xa8, lamp(17) + 0xa8},
          "verified head and tail sprites only, no stock or untracked add-on");
    f.track(active, entity(0));
    f.put(index_of(9), uint16_t{0xffff});
    run();
    check(active.watches.size() == 2 && f.writes.size() == 3, "retain verified slot while lights rebuild");
    f.install(9, 3, true);
    run();
    check(f.writes.size() == 4 && f.writes.back() == lamp(48) + 0xa8, "read fresh light owner");
    f.install(9, 3, false);
    f.install(0, 0, true);
    run();
    check(active.watches.size() == 1 && active.watches[0].slot == 0 && f.writes.size() == 5 &&
          f.writes.back() == lamp(0) + 0xa8, "slot reuse drops stock and compacts other instance");
    f.install(0, 0, true);
    f.change_on_size = vehicles.slots;
    run();
    check(f.writes.size() == 5, "slot changes during a targeted pass reject the write");
    run();
    check(active.watches.empty() && !active.due(222), "empty slot stops the timer");
}

void test_settling() {
    Fixture f;
    corona::ActiveSlots active;
    auto tick = [&](uint64_t now) {
        if (!active.due(now)) return false;
        f.run({&addon, 1}, &active);
        return true;
    };
    f.install(0, 0, true);
    f.install(9, 1, true);
    f.track(active, entity(0));
    check(tick(121) && !tick(152) && tick(153), "immediate and short follow-up pass");
    f.install(0, 2, true);
    check(!tick(280) && tick(281) && !tick(792) && tick(793) && !active.pending(),
          "allow delayed rebuild, then stop");
    check(f.writes.size() == 2 && f.writes.back() == lamp(32) + 0xa8, "late light replacement corrected");
    const auto copies = f.copies;
    f.install(0, 3, true);
    f.track(active, entity(9) + 1);
    for (uint64_t t = 900; t < 60900; t += 16) tick(t);
    check(f.copies == copies && f.writes.size() == 2, "no work while idle even after invalid event");
    f.track(active, entity(9));
    check(active.watches.size() == 1 && active.watches[0].slot == 9 && tick(60900) && f.writes.size() == 3 &&
          f.writes.back() == lamp(16) + 0xa8, "event never restarts unrelated slots");
    f.install(9, 2, true);
    f.track(active, entity(9));
    check(active.watches.size() == 1 && tick(60901) && f.writes.size() == 4 &&
          f.writes.back() == lamp(32) + 0xa8, "same vehicle can request a new pass");
}

void test_late_changes() {
    Fixture f;
    f.install(0, 0, true, 3);
    f.install(9, 1, false);
    f.put(lamp(2) + 0xa0, 3u << 22); // Preserve other light families.
    corona::ActiveSlots active;
    active.monitor(true);
    f.track(active, entity(0));
    const auto run = [&] { f.run({&addon,1},&active); };
    check(active.due(120) && !active.due(125), "coalesce light requests");
    run();
    check(f.writes.size()==2, "initial sprite update");
    for (uint64_t t=160; t<10000; t+=17) {
        if (active.due(t)) run();
    }
    check(f.writes.size()==2 && active.pending(), "no redundant writes in steady state");
    f.install(0, 2, true, 1);
    check(active.due(10100), "late component replacement is inspected");
    run();
    check(f.writes.size()==3 && f.writes.back()==lamp(32)+0xa8, "replacement corrected without player event");
    f.put(lamp(32)+0xa8, .25f);
    run();
    check(f.writes.size()==4, "replacement in a reused list");
    f.install(0, 2, false);
    run();
    check(f.writes.size()==4 && !active.pending(), "a stock owner retires the watch");
    const auto copies = f.copies;
    check(!active.due(20000) && f.copies==copies, "no global idle polling");
}

void test_owner_retry() {
    // The second vehicle proves a failed read cannot lose or displace its neighbor.
    for (const auto key : {vehicles.slots, entity(0) + 0x20, shared + 0x160, entity(0) + 0x9c}) {
        Fixture f;
        f.install(0, 0, true);
        f.install(9, 1, true);
        f.put(entity(9) + 0x20, shared + 0x200);
        f.put(shared + 0x260, addon);
        corona::ActiveSlots active{.follow = true};
        f.track(active, entity(0));
        f.track(active, entity(9));
        const auto run = [&] { f.run({&addon, 1}, &active); };
        run();
        f.install(0, 2, true);
        f.put(lamp(16) + 0xa8, 1.f);
        f.fail_copy = key;
        run();
        check(f.writes.size() == 3 && f.writes.back() == lamp(16) + 0xa8 && active.watches.size() == 2,
              "retry skips unreadable vehicle and services the next one");
        f.fail_copy = 0;
        run();
        check(f.writes.size() == 4 && f.writes.back() == lamp(32) + 0xa8 && active.watches.size() == 2,
              "retry recovers the same owner without a new event");
        f.fail_copy = key;
        for (int pass = 0; pass < 8; ++pass) run();
        check(active.watches.size() == 1 && active.watches[0].slot == 9, "retry budget expires and compacts other owner");
        f.fail_copy = 0;
        f.put(lamp(32) + 0xa8, 1.f);
        run();
        check(f.writes.size() == 4, "expired retry never restarts itself");
    }
}

void test_owner_generation() {
    constexpr std::array<uint64_t,2> allowed{addon, addon+1};
    for (int field = 0; field != 3; ++field) {
        Fixture f;
        f.install(0, 0, true);
        corona::ActiveSlots active{.follow = true};
        f.track(active, entity(0));
        f.run(allowed, &active);
        f.install(0, 1, true);
        if (field == 0) f.put(vehicles.slots, kOccupied ^ (1u << 20));
        if (field == 1) f.put(entity(0) + 0x9c, 0x440000u);
        if (field == 2) f.put(shared + 0x160, addon + 1);
        f.run(allowed, &active);
        check(!active.pending() && f.writes.size() == 1,
              "replacement owner cannot inherit a confirmed vehicle slot");
        f.track(active, entity(0));
        f.run(allowed, &active);
        check(active.pending() && f.writes.size() == 2 && f.writes.back() == lamp(16) + 0xa8,
              "fresh registration permits the new owner");
    }
}

void test_registration() {
    Fixture f;
    f.install(0, 0, true);
    corona::ActiveSlots active{.follow = true};
    f.track(active, entity(0), false);
    check(!active.pending(), "a changed handle during registration cannot enroll a slot");
    f.fail_copy = entity(0) + 0x9c;
    f.track(active, entity(0));
    f.fail_copy = 0;
    f.run({&addon,1}, &active);
    check(!active.pending() && f.writes.empty(), "missing event identity cannot authorize a later owner");
    f.track(active, entity(0));
    f.put(vehicles.slots, kOccupied ^ (1u << 20));
    f.run({&addon,1}, &active);
    check(!active.pending() && f.writes.empty(), "replacement before the first tick needs a fresh event");

    f.track(active, entity(0));
    f.fail_copy = vehicles.slots;
    f.run({&addon,1}, &active);
    f.fail_copy = 0;
    f.put(entity(0) + 0x9c, 0x440000u);
    f.run({&addon,1}, &active);
    check(!active.pending() && f.writes.empty(), "a pending retry cannot transfer to a new generation");
    f.track(active, entity(0));
    f.put(vehicles.slots, kOccupied);
    f.track(active, entity(0));
    f.run({&addon,1}, &active);
    check(active.watches.size() == 1 && f.writes.size() == 1, "new event rebinds a slot exactly once");
}

void test_occupied_retry() {
    struct Handle {
        uint64_t lo, hi;
        bool operator==(const Handle&) const = default;
        bool valid() const { return lo || hi; }
    };
    const Handle first{1, 2}, second{1, 3};
    // An earlier entry has already expired. Only the parked car is tracked.
    for (bool missed_model : {false, true}) {
        for (bool same_model : {false, true}) {
            Fixture f;
            f.install(0, 0, true);
            f.install(1, 1, true);
            uint64_t parked = same_model ? addon : addon + 1;
            f.put(entity(1) + 0x20, shared + 0x200);
            f.put(shared + 0x260, parked);
            const uint64_t models[]{addon, parked};
            corona::ActiveSlots active{.follow = true};
            f.track(active, entity(1));
            corona::Occupant<Handle> entry{};
            uint64_t now{};
            size_t attempts{}, clocks{};
            auto clock = [&] { ++clocks; return now; };
            auto test = [&](Handle h, uint64_t expected) -> corona::Admission {
                check(h == first, "recheck the complete occupied identity");
                check(expected == (attempts && !missed_model ? addon : 0), "retain a proven model");
                if (++attempts == 1 && missed_model) return {0, true};
                corona::SweepReader<Region, Fixture> read(f);
                if (attempts == 1) f.fail_copy = entity(0) + 0x9c;
                bool ok = active.track(vehicles, entity(0), read, [] { return true; }, addon);
                f.fail_copy = 0;
                return {addon, !ok};
            };
            entry.update(first, 0, false, clock, test);
            check(active.watches.size() == 1 && entry.waiting, "failed probe changes no owner");
            now = corona::ActiveSlots::retries_ms.front() - 1;
            entry.update(first, 0, false, clock, test);
            check(attempts == 1, "do not retry early at high frame rates");
            for (int i = 0; i < 1000; ++i) {
                now += 32;
                entry.update(first, 0, false, clock, test);
            }
            check(attempts == 2 && clocks == 3 && !entry.waiting, "no polling after recovery");
            f.run(models, &active);
            check(active.watches.size() == 2 && f.writes.size() == 2, "restore only A and retain B");
        }
    }

    corona::Occupant<Handle> entry{};
    uint64_t now{};
    size_t probes{};
    auto clock = [&] { return now; };
    auto unavailable = [&](Handle h, uint64_t) -> corona::Admission {
        check(h == first, "only occupied candidate");
        ++probes;
        return {addon, true};
    };
    for (int i = 0; i < 1000; ++i) {
        now += 512;
        entry.update(first, 0, false, clock, unavailable);
    }
    check(probes == 1 + corona::ActiveSlots::retries_ms.size() && !entry.waiting, "bounded failed entry");
    entry.update(first, 0, true, clock, unavailable);
    check(entry.waiting, "a new lamp event has its own probe");
    size_t switched = 0;
    for (int i = 0; i < 1000; ++i) {
        ++now;
        entry.update(second, 0, true, clock, [&](Handle h, uint64_t expected) -> corona::Admission {
            check(h == second && !expected, "new high word clears the pending model");
            ++switched;
            return {}; // confirmed stock
        });
    }
    check(switched == 1 && !entry.waiting, "a confirmed stock model is terminal");
    entry.update(first, 1, false, clock, unavailable);
    const auto at_exit = probes;
    now += 1024;
    entry.update({}, 0, false, clock, unavailable);
    check(!entry.waiting && probes == at_exit, "exit cancels the retry before a lookup");

    Fixture f;
    f.install(0, 0, true);
    corona::ActiveSlots active{.follow = true};
    corona::SweepReader<Region, Fixture> read(f);
    check(!active.track(vehicles, entity(0), read, [] { return true; }, addon + 1) &&
          !active.pending(), "a changed pool model cannot inherit an event");
}

void test_retry_clock() {
    Fixture f;
    f.install(0, 0, true);
    corona::ActiveSlots active{.follow = true};
    f.track(active, entity(0));
    const auto tick = [&](uint64_t ms) {
        if (!active.due(ms)) return false;
        f.run({&addon,1}, &active);
        return true;
    };
    f.fail_copy = vehicles.slots;
    const auto initial = f.copies;
    check(tick(0) && !tick(15) && tick(16) && f.copies == initial + 2 && f.writes.empty(),
          "unavailable slots retry at most once per scheduled tick");
    f.fail_copy = 0;
    check(tick(32) && f.writes.size() == 1 && active.pending(), "last retry can recover");
    f.fail_copy = vehicles.slots;
    check(tick(48) && tick(64) && active.pending() && tick(80) && !active.pending(),
          "successful validation resets the bounded retry counter");
    const auto stopped = f.copies;
    check(!tick(96) && !tick(5000) && f.copies == stopped, "no polling after the failed retry limit");
}

void test_events_respect_the_fleet_clock() {
    Fixture f;
    corona::ActiveSlots active{.follow = true};
    f.install(0, 0, true);
    f.install(9, 1, true);
    f.track(active, entity(0));
    const auto tick = [&](uint64_t ms) {
        if (!active.due(ms)) return false;
        f.run({&addon,1}, &active);
        return true;
    };
    check(tick(100), "first confirmed owner is checked immediately");
    f.install(0, 2, true);
    f.fail_copy = vehicles.slots;
    f.track(active, entity(9));
    check(!tick(100) && !tick(108), "joining a second car does not restart the fleet clock");
    for (uint64_t t = 116; t < 140; t += 4) {
        f.track(active, entity(9));
        check(tick(t) == (t % 16 == 4), "rapid changes cost at most one pass per interval");
        f.track(active, entity(9));
        check(!tick(t), "two events within one frame leave other cars alone");
    }
    f.fail_copy = 0;
    check(tick(148) && active.watches.size() == 2 && f.writes.size() == 3 &&
          f.writes.back() == lamp(32) + 0xa8, "one vehicle's lights survive another vehicle's events");
    f.install(0, 0, false);
    f.install(9, 1, false);
    check(tick(164) && !active.pending(), "all tracked cars gone");
    f.install(9, 3, true);
    f.track(active, entity(9));
    check(tick(165) && f.writes.back() == lamp(48) + 0xa8, "first enrollment after idle starts a new window");
}

void test_read_budget() {
    for (unsigned n : {1u, 4u}) {
        Fixture f;
        corona::ActiveSlots active{.follow = true};
        for (unsigned i = 0; i < n; ++i) {
            f.install(i, static_cast<uint16_t>(i), true, 2);
            f.track(active, entity(i));
        }
        check(f.copies == 4 * n, "registration reads only four identity fields per confirmed event");
        const auto capacity = active.watches.capacity();
        f.copies = 0;
        f.run({&addon,1}, &active);
        check(f.writes.size() == 2 * n && f.copies == 46 * n,
              "preserve all final checks without additional per-light scans");
        f.copies = 0;
        f.run({&addon,1}, &active);
        check(f.copies == 18 * n && f.writes.size() == 2 * n && active.watches.capacity() == capacity,
              "unchanged active lights require no allocation or redundant writes");
    }
}

void test_partial_sample() {
    const auto sample = [](Fixture& f) {
        corona::ActiveSlots active;
        f.track(active, entity(0));
        corona::Inspection out{};
        corona::SweepReader<Region,Fixture> read(f);
        unsigned writes{};
        corona::suppress({&stock,1}, vehicles, lights, {}, indices, owners, vtable, read,
                         [&](uintptr_t, float) { ++writes; }, &active, &out);
        check(!writes, "diagnostic sample must never write");
        return out;
    };
    for (const auto key : {lists, lights.slots, lamp(0) + 0xa0, lamp(0) + 0xa8,
                           lamp(0) + 0x110, lamp(0) + 0x2c, lamp(1) + 0xb4}) {
        Fixture f;
        f.install(0, 0, false, 2);
        f.fail_copy = key;
        auto out = sample(f);
        check(!out.acquired && !out.count, "partial sample must not verify or expose a shortened list");
    }
    for (const auto key : {vehicles.slots + 2, entity(0) + 0x9c, owners + 0x7c, owners + 0x80,
                           lists, lamp(0) + 0xa0, lights.slots + 2}) {
        Fixture moved;
        moved.install(0, 0, false);
        moved.change_on_size = key;
        const auto out = sample(moved);
        check(!out.acquired && !out.count, "discard a sample if its owner, list or row changed");
    }
    Fixture one;
    one.install(0, 0, false);
    one.fail_copy = lamp(0) + 0x110;
    check(!sample(one).acquired, "failed single-row sample cannot verify as empty");
    one.fail_copy = 0;
    one.put(lamp(0) + 0x2c, std::numeric_limits<float>::quiet_NaN());
    check(!sample(one).acquired, "non-finite sample data is not a complete observation");
    Fixture empty;
    empty.install(0, 0, false, 0);
    const auto zero = sample(empty);
    check(zero.acquired && !zero.overflow && !zero.count, "genuinely empty sample remains valid");
}

void test_sample() {
    Fixture f;
    f.install(0, 0, false, 2);
    f.put(lamp(0)+0xa8,0.f);
    f.put(lamp(1)+0xa0,3u<<22);
    f.put(lamp(1)+0x110,0x87654321u);
    corona::ActiveSlots active;
    f.track(active, entity(0));
    corona::Inspection out{};
    corona::SweepReader<Region,Fixture> read(f);
    unsigned writes{};
    corona::suppress({&stock,1},vehicles,lights,{},indices,owners,vtable,read,
                     [&](uintptr_t,float) { ++writes; }, &active, &out);
    check(!writes && out.acquired && out.count==2 && !out.overflow &&
          out.rows[0].size==0.f && out.rows[1].joint==0x87654321u && out.rows[1].size==1.f,
          "diagnostic read includes suppressed and auxiliary lights, writes nothing");
    read.retire_range();
    read.reset();
    read.retire_range();
    f.install(0, 0, true, 1);
    f.run({&addon,1},&active);
    check(f.writes.empty() && !active.pending(), "a diagnostic target cannot enroll its successor");
    f.track(active, entity(0));
    f.run({&addon,1},&active);
    check(f.writes.size()==1,"a confirmed new owner can still be enrolled after observation");
}

void test_inspection_views() {
    struct Vec { float x,y,z; };
    for (const auto& frame : vise_menu::inspection::views) {
        Vec eye{},angles{};
        check(!vise_menu::inspection::place(frame,Vec{},std::numeric_limits<float>::quiet_NaN(),eye,angles),
              "invalid game transform");
        for (const float angle : {0.f, 1.57f, -2.95f}) {
            const Vec origin{202.f, -376.f, 30.f};
            check(vise_menu::inspection::place(frame,origin,angle,eye,angles),"camera transform");
            const auto dx=frame.aim_x-frame.x,dy=frame.aim_y-frame.y,dz=frame.aim_z-frame.z;
            const auto length=std::sqrt(dx*dx+dy*dy+dz*dz);
            const auto c=std::cos(angle),s=std::sin(angle);
            const auto reach=length*std::cos(angles.x);
            check(std::fabs(eye.x-reach*std::sin(angles.z)-(origin.x+c*frame.aim_x-s*frame.aim_y))<.0002f &&
                  std::fabs(eye.y+reach*std::cos(angles.z)-(origin.y+s*frame.aim_x+c*frame.aim_y))<.0002f &&
                  std::fabs(eye.z+length*std::sin(angles.x)-(origin.z+frame.aim_z))<.0002f,
                  "local camera retains target for different vehicle headings");
        }
    }
}

void test_cache() {
    for (bool distinct : {false, true}) {
        Fixture f;
        for (size_t i = 0; i < 128; ++i) {
            const auto model = fragmented + i * 0x1000;
            f.put(model + 0x60, stock);
            f.put(entity(i) + 0x20, distinct ? model : uintptr_t{0xe0000});
        }
        f.install(383, 0, true);
        f.run();
        check(f.writes == std::vector<uintptr_t>{lamp(0) + 0xa8}, "match after cache pressure");
        check(f.shared_queries == 1, distinct ? "reuse after saturation" : "failed fills cost no capacity");
    }

    // An LRU over the entire cache would miss every access on this trace.
    // The original cache retained 63 model ranges plus the vehicle storage.
    Fixture cycle;
    for (size_t i = 0; i < 380; ++i) {
        const auto model = fragmented + (i % 80) * 0x1000;
        cycle.put(model + 0x60, stock);
        cycle.put(entity(i) + 0x20, model);
    }
    cycle.run();
    check(cycle.fragmented_queries <= 63 + 4 * 17 && cycle.shared_queries == 1,
          "cycling models retain the original hot ranges and reuse later reads");

    Fixture f;
    corona::SweepReader<Region, Fixture> read(f);
    uint64_t value{};
    f.fail_copy = shared + 0x160;
    for (int i = 0; i < 64; ++i) {
        check(read(shared + 0x60, value) && value == stock, "successful retry");
        check(!read(f.fail_copy, value), "cached copy still guarded");
    }
    check(f.shared_queries == 64, "copy faults evict stale ranges");
    f.fail_copy = 0;
    check(read(shared + 0x160, value) && value == addon && read(shared + 0x60, value) &&
          f.shared_queries == 65, "repeated hit faults cannot exhaust the cache");
    check(!read(shared + 0xfff, value), "partial range coverage is insufficient");
    for (int i = 0; i < 64; ++i) check(!read(f.bytes.size(), value), "reject unreadable model");
    for (int pass = 0; pass < 2; ++pass)
        for (size_t i = 0; i < 64; ++i)
            check(read(fragmented + i * 0x1000, value), "read distinct models after failures");
    check(f.fragmented_queries == 64, "failed misses and hits leave all 64 primary slots reusable");
}

void test_guards() {
    Fixture f;
    f.install(0, 0, true, 9);
    f.put(lamp(1) + 0xa0, 2u << 22);
    f.put(lamp(2) + 0xa0, 7u << 22);
    f.put(lamp(3) + 0xa8, -1.f);
    f.put(lights.slots + 4 * 4, 0xe0012u);
    f.put(lists + 5 * 8, lamp(5) + 1);
    f.put(lists + 6 * 8, lamp(lights.capacity));
    f.put(lists + 7 * 8, lights.storage - 1);
    f.fail_copy = lamp(8) + 0xa0;
    f.run();
    check(f.writes == std::vector<uintptr_t>{lamp(0) + 0xa8}, "skip ineligible or invalid lights");

    for (const auto key : {vehicles.slots + 2, entity(0) + 0x20, shared + 0x160, entity(0) + 0x9c,
                           index_of(0), owners, owners + 8, owners + 0x78, owners + 0x7c,
                           owners + 0x80, lists, lamp(0) + 0xa0, lights.slots + 2}) {
        Fixture race;
        race.install(0, 0, true);
        race.change_on_size = key;
        race.run();
        check(race.writes.empty(), "identity changed during light traversal");
    }

    for (const auto key : {vehicles.slots + 2, lamp(0) + 0xa8}) {
        Fixture race;
        race.install(0, 0, true);
        race.late_change = key;
        race.run();
        check(race.key_reads == 2 && race.writes.empty(), "vehicle or size changed during final checks");
    }
    Fixture malformed;
    malformed.install(0, 0, true);
    malformed.put(lamp(0) + 0xa8, std::numeric_limits<float>::infinity());
    malformed.run();
    check(malformed.writes.empty(), "reject non-finite sprite sizes");

    Fixture invalid;
    for (uint16_t i = 0; i < 4; ++i) invalid.install(i, i, true);
    invalid.put(owners, uintptr_t{0});
    invalid.put(owners + 0xf0 + 8, entity(0));
    invalid.put(owners + 2 * 0xf0 + 0x78, 257u);
    invalid.put(owners + 3 * 0xf0 + 0x7c, 2u);
    invalid.run();
    check(invalid.writes.empty(), "wrong owner or malformed list bounds");
}
} // namespace

int main() {
    test_search();
    test_events();
    test_settling();
    test_late_changes();
    test_owner_retry();
    test_owner_generation();
    test_registration();
    test_occupied_retry();
    test_retry_clock();
    test_events_respect_the_fleet_clock();
    test_read_budget();
    test_partial_sample();
    test_sample();
    test_inspection_views();
    test_cache();
    test_guards();
    constexpr std::array<uint64_t, 2> current{111, 201};
    using namespace vise_menu::glass;
    for (int32_t i = 0; i != 4; ++i) {
        check(allowed(current, 201, i, Request::Lower) && allowed(current, 111, i, Request::Raise), "side regulators");
        check(allowed(current, 111, i, Request::Break), "side glass");
    }
    for (auto i : {6, 7}) {
        check(!allowed(current, 201, i, Request::Raise) && !allowed(current, 201, i, Request::Lower), "fixed glass");
        check(allowed(current, 111, i, Request::Break), "windscreens");
    }
    for (auto i : {-1, 4, 5, 8, 12}) check(!allowed(current, 201, i, Request::Break), "slot");
    check(!allowed({}, 201, 0, Request::Lower) && !allowed(current, 0, 0, Request::Lower) &&
          !allowed(current, 220, 7, Request::Break), "invalid or unrelated vehicle");
    if (failures) return EXIT_FAILURE;
    std::puts("vise_menu_corona_tests PASS");
    return EXIT_SUCCESS;
}
