#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace vise_menu::scarlett::corona {

inline constexpr uint32_t index_width = 51;
inline constexpr uintptr_t owner_stride = 0xf0;

// Cache only range bounds. Every copy, including a hit, still
// uses the guarded reader. Never retain model values or entity pointers.
template <class Region, class Copy>
class SweepReader {
    Copy& copy_;
    // Preserve the first 64 ranges even if a larger working set cycles.
    // Eight rotating entries serve later model, owner and light reads.
    static constexpr size_t primary = 64;
    std::array<Region, primary + 8> regions_{};
    size_t used_{};
    size_t next_ = primary;

public:
    explicit SweepReader(Copy& copy) noexcept : copy_(copy) {}
    void reset() noexcept { used_ = 0; next_ = primary; }
    void retire_range() noexcept {
        if (used_) {
            --used_;
            std::rotate(regions_.begin(), regions_.begin() + 1, regions_.begin() + used_ + 1);
        }
    }

    template <class T>
    bool operator()(uintptr_t address, T& value) noexcept {
        for (size_t i = 0; i < used_; ++i) {
            auto& range = regions_[i];
            if (address < range.base || address >= range.end) continue;
            if (copy_(address, &value, sizeof(value), range)) return true;
            // Reclaim the slot so the next attempt checks the range again.
            range = regions_[--used_];
            return false;
        }

        // A failed fill must neither consume a slot nor evict a valid range.
        Region candidate{};
        if (!copy_(address, &value, sizeof(value), candidate)) return false;
        if (used_ < regions_.size()) {
            regions_[used_++] = candidate;
        } else {
            regions_[next_] = candidate;
            if (++next_ == regions_.size()) next_ = primary;
        }
        return true;
    }
};

// Diagnostic samples contain no game addresses. Collected on demand in an
// isolated road inspection. A sample is never used as authority for a write.
struct Sample {
    uint32_t joint{}, key{};
    float x{}, y{}, z{}, range{}, intensity{}, size{}, glow{};
};
struct Inspection {
    std::array<Sample, 256> rows{};
    size_t count{};
    bool acquired{};
    bool overflow{};
};

template<class Read>
void observe(Inspection& out, uintptr_t light, uint32_t key, float size, Read& read) noexcept {
    Sample v{};
    v.key = key;
    v.size = size;
    if (out.count == out.rows.size()) {
        out.overflow = true;
        return;
    }
    if (read(light + 0x110, v.joint) && read(light, v.x) && read(light + 4, v.y) &&
        read(light + 8, v.z) && read(light + 0xc, v.range) && read(light + 0x2c, v.intensity) &&
        read(light + 0xb4, v.glow) && std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z) &&
        std::isfinite(v.range) && std::isfinite(v.intensity) && std::isfinite(v.glow))
        out.rows[out.count++] = v;
}

// Event identity is a comparison key only. Every pass still reads live fields.
// Neither model pointers nor component addresses survive a pass.
struct VehicleKey {
    uint64_t hash{};
    uint32_t occupied{}, ecs{};
};

enum class OwnerState { current, unavailable, retired };

template<class Pool, class Read>
OwnerState identify(const Pool& pool, size_t i, uintptr_t entity, Read& read,
                    std::span<const uint32_t> slots, std::span<const uint64_t> models,
                    const VehicleKey* expected, VehicleKey& key, uintptr_t& model) noexcept {
    if (!slots.empty()) key.occupied = slots[i];
    else if (!read(pool.slots + i * 4, key.occupied)) return OwnerState::unavailable;
    if ((key.occupied & pool.mask) != pool.mask ||
        (expected && key.occupied != expected->occupied)) return OwnerState::retired;
    if (!read(entity + 0x20, model) || !model || !read(model + 0x60, key.hash))
        return OwnerState::unavailable;
    if (!key.hash || (expected && key.hash != expected->hash) ||
        (!models.empty() && std::find(models.begin(), models.end(), key.hash) == models.end()))
        return OwnerState::retired;
    if (!read(entity + 0x9c, key.ecs)) return OwnerState::unavailable;
    if ((key.ecs & 0x3e0000) != 0x40000 || (key.ecs & pool.mask) != i ||
        (expected && key.ecs != expected->ecs)) return OwnerState::retired;
    return OwnerState::current;
}

// Only confirmed events enroll pool indices. A lamp list can be replaced
// long after entry, including during a turn, braking or a detail transition.
// Always read fresh state and verify ownership before changing an instance.
struct ActiveSlots {
    static constexpr size_t limit = 16384;
    static constexpr std::array<uint64_t, 3> retries_ms{32, 128, 512};
    struct Watch {
        VehicleKey key;
        uint16_t slot;
        uint8_t misses{};
    };
    static constexpr uint8_t retry_limit = 2;
    std::vector<Watch> watches{};  // grows only on explicit event registration
    size_t pass{};
    uint64_t next{};
    bool follow = false;  // Opt in for event-enrolled add-ons. Keep the bounded probe for comparisons.
    static constexpr uint64_t refresh_ms = 16;

    void monitor(bool value) noexcept {
        follow = value;
        pass = next = 0;
    }

    bool pending() const noexcept {
        return !watches.empty() && (follow || pass <= retries_ms.size());
    }

    template <class Pool, class Read, class Confirm>
    bool track(const Pool& pool, uintptr_t entity, Read& read, Confirm confirm,
               uint64_t expected = 0) noexcept {
        if (!pool.storage || !pool.slots || !pool.stride || pool.capacity > limit ||
            entity < pool.storage) return false;
        const auto delta = entity - pool.storage;
        const auto i = delta / pool.stride;
        if (delta % pool.stride || i >= pool.capacity) return false;
        Watch fresh{{}, static_cast<uint16_t>(i)};
        uintptr_t model{};
        // Bind before the first tick. Reject an unresolved or replaced handle.
        if (identify(pool, i, entity, read, {}, {}, nullptr, fresh.key, model) != OwnerState::current ||
            (expected && expected != fresh.key.hash) || !confirm()) return false;
        const bool start = !pending();
        if (start) watches.clear();
        const auto it = std::find_if(watches.begin(), watches.end(),
                                     [i](const Watch& w) { return w.slot == i; });
        if (it != watches.end()) {
            *it = fresh;
        } else {
            if (watches.size() >= limit) return false;
            try {
                watches.push_back(fresh);
            } catch (...) {
                return false; // Cannot remember this identity safely.
            }
        }
        // A light change enrolls this owner only. Do not spend the other
        // owners' retries early or restart a running fleet refresh interval.
        if (start || !follow) {
            pass = 0;
            next = 0;
        }
        return true;
    }

    bool due(uint64_t now) noexcept {
        if (!pending() || now < next) return false;
        if (follow) {
            next = now + refresh_ms;
            return true;
        }
        if (pass < retries_ms.size()) next = now + retries_ms[pass];
        ++pass;
        return true;
    }
};

// Entry is an event, not an instruction to scan the world. The native
// model and pool record can become readable on different script frames.
// Keep only the occupied handle and the model already confirmed for it.
struct Admission {
    uint64_t model{};
    bool retry{};
};

template<class Handle>
struct Occupant {
    Handle vehicle{};
    int mode{};
    bool beam{};
    bool waiting{};
    size_t attempt{};
    uint64_t next{}, expected{};

    template<class Clock, class Admit>
    void update(Handle current, int lights, bool full, Clock clock, Admit admit) {
        if (vehicle != current || mode != lights || beam != full) {
            vehicle = current;
            mode = lights;
            beam = full;
            waiting = current.valid();
            attempt = 0;
            next = expected = 0;
        }
        if (!waiting) return;
        const auto now = clock();
        if (now < next) return;
        const auto result = admit(current, expected);
        if (!result.retry || attempt == ActiveSlots::retries_ms.size() ||
            (expected && result.model && expected != result.model)) {
            waiting = false;
            return;
        }
        if (result.model) expected = result.model;
        next = now + ActiveSlots::retries_ms[attempt++];
    }
};

// Pool layouts and slot snapshot are checked by the script tick adapter.
// Only the session's verified, non-stock model hashes may reach this point.
template <class Pool, class Read, class Write>
void suppress(std::span<const uint64_t> models, const Pool& vehicles, const Pool& lights,
              std::span<const uint32_t> slots, uintptr_t indices, uintptr_t owners,
              uintptr_t owner_vtable, Read& read, Write write, ActiveSlots* active = nullptr,
              Inspection* inspection = nullptr) noexcept {
    if (inspection) {
        inspection->acquired = inspection->overflow = false;
        inspection->count = 0;
        if (!active || active->watches.size() != 1) return;
    }
    if (models.empty() || vehicles.capacity > ActiveSlots::limit ||
        (active ? active->watches.size() > ActiveSlots::limit : slots.size() != vehicles.capacity)) return;
    const size_t attempts = active ? active->watches.size() : slots.size();
    size_t kept{};
    for (size_t cursor = 0; cursor < attempts; ++cursor) {
        auto* watch = active ? &active->watches[cursor] : nullptr;
        const size_t i = watch ? watch->slot : cursor;
        if (i >= vehicles.capacity) continue;
        const uintptr_t entity = vehicles.storage + i * vehicles.stride;
        uintptr_t model{};
        VehicleKey live{};
        const auto status = identify(vehicles, i, entity, read, active ? std::span<const uint32_t>{} : slots,
                                     models, watch ? &watch->key : nullptr, live, model);
        if (status == OwnerState::retired) continue;
        if (watch) {
            // Incomplete vehicle reads may retry on existing ticks only. A changed
            // generation never reaches this point, even when both models are allowed.
            if (status == OwnerState::unavailable) {
                if (watch->misses >= ActiveSlots::retry_limit) continue;
                ++watch->misses;
            } else {
                watch->misses = 0;
            }
            if (kept != cursor) active->watches[kept] = *watch;
            ++kept;
        }
        if (status != OwnerState::current) continue;
        // A valid vehicle may lack lights while its component list is rebuilt.
        const auto index = indices + 2 * (index_width * i + 0x1c);
        uint16_t slot{};
        if (!read(index, slot) || slot == 0xffff) continue;
        const auto owner = owners + slot * owner_stride;
        uintptr_t vt{}, tagged{}, list{};
        uint32_t count{}, cap{};
        if (!read(owner, vt) || vt != owner_vtable ||
            !read(owner + 8, tagged) || (tagged & ~uintptr_t(15)) != entity ||
            !read(owner + 0x78, cap) || !read(owner + 0x7c, count) ||
            count > cap || cap > 256 || !read(owner + 0x80, list) || !list) continue;

        const auto same_owner = [&]() noexcept {
            uintptr_t value{};
            uint64_t active_hash{};
            uint32_t field{};
            uint16_t active_slot{};
            return read(entity + 0x20, value) && value == model &&
                read(model + 0x60, active_hash) && active_hash == live.hash &&
                read(entity + 0x9c, field) && field == live.ecs &&
                read(index, active_slot) && active_slot == slot &&
                read(owner, value) && value == vt &&
                read(owner + 8, value) && value == tagged &&
                read(owner + 0x78, field) && field == cap &&
                read(owner + 0x7c, field) && field == count &&
                read(owner + 0x80, value) && value == list;
        };
        for (uint32_t k = 0; k < count; ++k) {
            uintptr_t light{}, current{};
            if (!read(list + k * 8, light) || light < lights.storage) continue;
            const auto delta = light - lights.storage;
            const auto j = delta / lights.stride;
            uint32_t state{}, key{}, check{};
            float size{};
            if (delta % lights.stride || j >= lights.capacity ||
                !read(lights.slots + j * 4, state) || (state & lights.mask) != lights.mask ||
                !read(light + 0xa0, key) || !read(light + 0xa8, size) || !std::isfinite(size)) continue;
            const auto same_row = [&]() noexcept {
                float active_size{};
                return read(list + k * 8, current) && current == light &&
                    read(light + 0xa0, check) && check == key &&
                    read(light + 0xa8, active_size) && active_size == size &&
                    read(vehicles.slots + i * 4, check) && check == live.occupied &&
                    read(lights.slots + j * 4, check) && check == state;
            };
            if (inspection) {
                observe(*inspection, light, key, size, read);
                if (inspection->count != k + 1 || !same_row()) {
                    inspection->count = 0;
                    break;
                }
                continue; // strictly read-only, including on an original vehicle
            }
            if (((key >> 22) & 7) > 1 || !(size > 0.f)) continue;
            // Recheck the live owner and row immediately before every change.
            if (!same_owner() || !same_row()) continue;
            write(light + 0xa8, 0.f);
        }
        if (inspection) {
            uint32_t state{};
            inspection->acquired = !inspection->overflow && inspection->count == count &&
                same_owner() && read(vehicles.slots + i * 4, state) && state == live.occupied;
            if (!inspection->acquired) inspection->count = 0;
        }
    }
    if (active) active->watches.resize(kept);
}

} // namespace vise_menu::scarlett::corona
