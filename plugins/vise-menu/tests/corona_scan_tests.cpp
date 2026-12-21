#include "corona_scan.hpp"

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
constexpr uint32_t occupied = 0xdffff;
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
        slots.fill(occupied);
        put(shared + 0x60, stock);
        put(shared + 0x160, addon);
        for (size_t i = 0; i < slots.size(); ++i) {
            put(vehicles.slots + i * 4, occupied);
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
            put(lights.slots + j * 4, occupied);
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

    void run(std::span<const uint64_t> models = {&addon, 1}) {
        corona::SweepReader<Region, Fixture> read(*this);
        corona::suppress(models, vehicles, lights, slots, indices, owners, vtable, read,
            [&](uintptr_t key, float size) {
                writes.push_back(key);
                put(key, size);
            });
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
    test_cache();
    test_guards();
    if (failures) return EXIT_FAILURE;
    std::puts("vise_menu_corona_tests PASS");
    return EXIT_SUCCESS;
}
