#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>

namespace vise_menu::scarlett::corona {

inline constexpr uint32_t index_width = 51;
inline constexpr uintptr_t owner_stride = 0xf0;

// Cache range checks for this sweep only. Every copy, including a hit, still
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

// Pool layouts and slot snapshot are checked by the script tick adapter.
// Only the session's verified, non-stock model hashes may reach this point.
template <class Pool, class Read, class Write>
void suppress(std::span<const uint64_t> models, const Pool& vehicles, const Pool& lights,
              std::span<const uint32_t> slots, uintptr_t indices, uintptr_t owners,
              uintptr_t owner_vtable, Read& read, Write write) noexcept {
    if (models.empty() || slots.size() != vehicles.capacity) return;
    for (size_t i = 0; i < slots.size(); ++i) {
        if ((slots[i] & vehicles.mask) != vehicles.mask) continue;
        const uintptr_t entity = vehicles.storage + i * vehicles.stride;
        uintptr_t model{};
        uint64_t hash{};
        uint32_t ecs{};
        if (!read(entity + 0x20, model) || !model ||
            !read(model + 0x60, hash) ||
            std::find(models.begin(), models.end(), hash) == models.end() ||
            !read(entity + 0x9c, ecs) || (ecs & 0x3e0000) != 0x40000 ||
            (ecs & vehicles.mask) != i) continue;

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

        for (uint32_t k = 0; k < count; ++k) {
            uintptr_t light{}, current{};
            if (!read(list + k * 8, light) || light < lights.storage) continue;
            const auto delta = light - lights.storage;
            const auto j = delta / lights.stride;
            uint32_t state{}, key{}, check{};
            float size{};
            if (delta % lights.stride || j >= lights.capacity ||
                !read(lights.slots + j * 4, state) || (state & lights.mask) != lights.mask ||
                !read(light + 0xa0, key) || ((key >> 22) & 7) > 1 ||
                !read(light + 0xa8, size) || !(size > 0.f) || !std::isfinite(size)) continue;

            // A recycled vehicle or detached component can still have a
            // readable list. Recheck identities before changing the sprite.
            uint16_t active_slot{};
            uint64_t active_hash{};
            float active_size{};
            if (!read(entity + 0x20, current) || current != model ||
                !read(model + 0x60, active_hash) || active_hash != hash ||
                !read(entity + 0x9c, check) || check != ecs ||
                !read(index, active_slot) || active_slot != slot ||
                !read(owner, current) || current != vt ||
                !read(owner + 8, current) || current != tagged ||
                !read(owner + 0x78, check) || check != cap ||
                !read(owner + 0x7c, check) || check != count ||
                !read(owner + 0x80, current) || current != list ||
                !read(list + k * 8, current) || current != light ||
                !read(light + 0xa0, check) || check != key ||
                !read(light + 0xa8, active_size) || active_size != size ||
                !read(vehicles.slots + i * 4, check) || check != slots[i] ||
                !read(lights.slots + j * 4, check) || check != state) continue;
            write(light + 0xa8, 0.f);
        }
    }
}

} // namespace vise_menu::scarlett::corona
