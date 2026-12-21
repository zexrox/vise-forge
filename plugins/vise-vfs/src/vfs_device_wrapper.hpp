#pragma once

#include "vfs_index.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <string>

namespace vise_vfs {

// Optional diagnostic callback fired when a VFS path is redirected.
using RedirectLogFn = void (*)(const char* vfs_path, const char* local_path, void* user);

// Choose the device before Open. Stock handles must stay on their original
// device for all subsequent reads and closes.
template<class StockResolver>
FiDeviceObject* select_device(const VfsIndex& index, FiDeviceObject* loose,
                              const char* filename, uint8_t read_only, StockResolver stock) {
    if (filename && index.has_active_overrides()) {
        try {
            const auto check = read_only ? VfsIndex::Check::readable : VfsIndex::Check::indexed;
            if (index.has_override(filename, true, check)) return loose;
        } catch (...) {
            // A lookup failure must leave the original resolver available.
        }
    }
    return stock(filename, read_only);
}

// RAGE9 fiDeviceLoose wrapper: clones all 81 virtual slots from
// `fiDeviceLocal` (0x062FDAE0) and overrides only the 17 path-taking slots
// plus GetDebugName (slot 62). Every handle-based / async / DirectStorage slot
// inherits fiDeviceLocal's native implementation verbatim.
class LooseFileDevice {
public:
    bool bind(FiDeviceObject* local_device,
              VfsIndex* index,
              RedirectLogFn log_fn = nullptr,
              void* log_user = nullptr) noexcept {
        if (local_device == nullptr || local_device->vtable == nullptr || index == nullptr) {
            return false;
        }
        local_device_ = local_device;
        index_ = index;
        log_fn_ = log_fn;
        log_user_ = log_user;

        // Copy all 81 native slots from fiDeviceLocal
        for (std::size_t i = 0u; i < kFiDeviceVtableSlotCount; ++i) {
            orig_vtable_[i] = local_device->vtable[i];
            vtable_[i] = local_device->vtable[i];
        }

        // Override the 17 verified path-taking slots + slot 62 (GetDebugName)
        vtable_[fi_slot::kOpenEx]          = reinterpret_cast<void*>(&slot_open_ex);
        vtable_[fi_slot::kOpenBulk]        = reinterpret_cast<void*>(&slot_open_bulk);
        vtable_[fi_slot::kCreateBulk]      = reinterpret_cast<void*>(&slot_create_bulk);
        vtable_[fi_slot::kCreateEx]        = reinterpret_cast<void*>(&slot_create_ex);
        vtable_[fi_slot::kDelete]          = reinterpret_cast<void*>(&slot_delete);
        vtable_[fi_slot::kRename]          = reinterpret_cast<void*>(&slot_rename);
        vtable_[fi_slot::kMakeDirectory]   = reinterpret_cast<void*>(&slot_make_directory);
        vtable_[fi_slot::kUnmakeDirectory] = reinterpret_cast<void*>(&slot_unmake_directory);
        vtable_[fi_slot::kDiskFreeSpace]   = reinterpret_cast<void*>(&slot_disk_free_space);
        vtable_[fi_slot::kGetFileSize]     = reinterpret_cast<void*>(&slot_get_file_size);
        vtable_[fi_slot::kGetFileTime]     = reinterpret_cast<void*>(&slot_get_file_time);
        vtable_[fi_slot::kSetFileTime]     = reinterpret_cast<void*>(&slot_set_file_time);
        vtable_[fi_slot::kFindFileBeginEx] = reinterpret_cast<void*>(&slot_find_file_begin_ex);
        vtable_[fi_slot::kFindFileBegin]   = reinterpret_cast<void*>(&slot_find_file_begin);
        vtable_[fi_slot::kFixRelativeName] = reinterpret_cast<void*>(&slot_fix_relative_name);
        vtable_[fi_slot::kGetAttributes]   = reinterpret_cast<void*>(&slot_get_attributes);
        vtable_[fi_slot::kSetAttributes]   = reinterpret_cast<void*>(&slot_set_attributes);
        vtable_[fi_slot::kGetDebugName]    = reinterpret_cast<void*>(&slot_get_debug_name);

        device_.vtable = vtable_.data();
        // Publish active singleton pointer for static slot thunks
        active_instance_.store(this, std::memory_order_release);
        return true;
    }

    void unbind() noexcept {
        active_instance_.store(nullptr, std::memory_order_release);
        device_.vtable = nullptr;
        local_device_ = nullptr;
        index_ = nullptr;
        log_fn_ = nullptr;
        log_user_ = nullptr;
    }

    [[nodiscard]] FiDeviceObject* as_device() noexcept {
        return &device_;
    }

    [[nodiscard]] void* original_slot(std::size_t idx) const noexcept {
        return (idx < kFiDeviceVtableSlotCount) ? orig_vtable_[idx] : nullptr;
    }

    void set_log_callback(RedirectLogFn fn, void* user) noexcept {
        log_fn_ = fn;
        log_user_ = user;
    }

private:
    static const char* translate_path(LooseFileDevice* self,
                                      const char* input,
                                      std::string& scratch,
                                      bool notify_log = false,
                                      bool* out_rewritten = nullptr) noexcept {
        if (out_rewritten != nullptr) {
            *out_rewritten = false;
        }
        if (self == nullptr || input == nullptr || self->index_ == nullptr) {
            return input;
        }
        try {
            if (self->index_->resolve(input, scratch)) {
                self->index_->record_device_rewrite();
                if (out_rewritten != nullptr) {
                    *out_rewritten = true;
                }
                if (notify_log && self->log_fn_ != nullptr) {
                    self->log_fn_(input, scratch.c_str(), self->log_user_);
                }
                return scratch.c_str();
            }
        } catch (...) {
            return input;
        }
        return input;
    }

    // Slot 01 (+0x008): uint64_t OpenEx(this, const char* filename, bool readOnly, uint32_t share, uint32_t flags)
    static uint64_t slot_open_ex(FiDeviceObject* /*self*/,
                                 const char* filename,
                                 uint8_t read_only,
                                 uint32_t share_mode,
                                 uint32_t flags) {
        auto* inst = active_instance_.load(std::memory_order_acquire);
        if (inst == nullptr || inst->local_device_ == nullptr) {
            return ~uint64_t{0u};
        }
        std::string resolved;
        const char* path = translate_path(inst, filename, resolved, false);
        using Fn = uint64_t (*)(FiDeviceObject*, const char*, uint8_t, uint32_t, uint32_t);
        auto fn = reinterpret_cast<Fn>(inst->orig_vtable_[fi_slot::kOpenEx]);
        const auto handle = fn(inst->local_device_, path, read_only, share_mode, flags);
        if (handle != ~uint64_t{0u} && path != filename && inst->log_fn_ != nullptr) {
            inst->log_fn_(filename, path, inst->log_user_);
        }
        return handle;
    }

    // Slot 05 (+0x028): uint64_t OpenBulk(this, const char* filename, uint64_t* outPtr)
    static uint64_t slot_open_bulk(FiDeviceObject* /*self*/,
                                   const char* filename,
                                   uint64_t* out_ptr) {
        auto* inst = active_instance_.load(std::memory_order_acquire);
        if (inst == nullptr || inst->local_device_ == nullptr) {
            return ~uint64_t{0u};
        }
        std::string resolved;
        const char* path = translate_path(inst, filename, resolved, false);
        using Fn = uint64_t (*)(FiDeviceObject*, const char*, uint64_t*);
        auto fn = reinterpret_cast<Fn>(inst->orig_vtable_[fi_slot::kOpenBulk]);
        const auto handle = fn(inst->local_device_, path, out_ptr);
        if (handle != ~uint64_t{0u} && path != filename && inst->log_fn_ != nullptr) {
            inst->log_fn_(filename, path, inst->log_user_);
        }
        return handle;
    }

    // Slot 07 (+0x038): uint64_t CreateBulk(this, const char* filename)
    static uint64_t slot_create_bulk(FiDeviceObject* /*self*/,
                                     const char* filename) {
        auto* inst = active_instance_.load(std::memory_order_acquire);
        if (inst == nullptr || inst->local_device_ == nullptr) {
            return ~uint64_t{0u};
        }
        std::string resolved;
        const char* path = translate_path(inst, filename, resolved, false);
        using Fn = uint64_t (*)(FiDeviceObject*, const char*);
        auto fn = reinterpret_cast<Fn>(inst->orig_vtable_[fi_slot::kCreateBulk]);
        return fn(inst->local_device_, path);
    }

    // Slot 08 (+0x040): uint64_t CreateEx(this, const char* filename, uint32_t share, uint32_t flags)
    static uint64_t slot_create_ex(FiDeviceObject* /*self*/,
                                   const char* filename,
                                   uint32_t share_mode,
                                   uint32_t flags) {
        auto* inst = active_instance_.load(std::memory_order_acquire);
        if (inst == nullptr || inst->local_device_ == nullptr) {
            return ~uint64_t{0u};
        }
        std::string resolved;
        const char* path = translate_path(inst, filename, resolved, false);
        using Fn = uint64_t (*)(FiDeviceObject*, const char*, uint32_t, uint32_t);
        auto fn = reinterpret_cast<Fn>(inst->orig_vtable_[fi_slot::kCreateEx]);
        return fn(inst->local_device_, path, share_mode, flags);
    }

    // Slot 23 (+0x0B8): bool Delete(this, const char* filename)
    static uint8_t slot_delete(FiDeviceObject* /*self*/, const char* filename) {
        auto* inst = active_instance_.load(std::memory_order_acquire);
        if (inst == nullptr || inst->local_device_ == nullptr) {
            return 0u;
        }
        std::string resolved;
        const char* path = translate_path(inst, filename, resolved, false);
        using Fn = uint8_t (*)(FiDeviceObject*, const char*);
        auto fn = reinterpret_cast<Fn>(inst->orig_vtable_[fi_slot::kDelete]);
        return fn(inst->local_device_, path);
    }

    // Slot 24 (+0x0C0): bool Rename(this, const char* from, const char* to)
    static uint8_t slot_rename(FiDeviceObject* /*self*/,
                               const char* from_path,
                               const char* to_path) {
        auto* inst = active_instance_.load(std::memory_order_acquire);
        if (inst == nullptr || inst->local_device_ == nullptr) {
            return 0u;
        }
        std::string resolved_from;
        std::string resolved_to;
        const char* p_from = translate_path(inst, from_path, resolved_from, false);
        const char* p_to = translate_path(inst, to_path, resolved_to, false);
        using Fn = uint8_t (*)(FiDeviceObject*, const char*, const char*);
        auto fn = reinterpret_cast<Fn>(inst->orig_vtable_[fi_slot::kRename]);
        return fn(inst->local_device_, p_from, p_to);
    }

    // Slot 26 (+0x0D0): bool MakeDirectory(this, const char* path)
    static uint8_t slot_make_directory(FiDeviceObject* /*self*/, const char* path_in) {
        auto* inst = active_instance_.load(std::memory_order_acquire);
        if (inst == nullptr || inst->local_device_ == nullptr) {
            return 0u;
        }
        std::string resolved;
        const char* path = translate_path(inst, path_in, resolved, false);
        using Fn = uint8_t (*)(FiDeviceObject*, const char*);
        auto fn = reinterpret_cast<Fn>(inst->orig_vtable_[fi_slot::kMakeDirectory]);
        return fn(inst->local_device_, path);
    }

    // Slot 27 (+0x0D8): bool UnmakeDirectory(this, const char* path)
    static uint8_t slot_unmake_directory(FiDeviceObject* /*self*/, const char* path_in) {
        auto* inst = active_instance_.load(std::memory_order_acquire);
        if (inst == nullptr || inst->local_device_ == nullptr) {
            return 0u;
        }
        std::string resolved;
        const char* path = translate_path(inst, path_in, resolved, false);
        using Fn = uint8_t (*)(FiDeviceObject*, const char*);
        auto fn = reinterpret_cast<Fn>(inst->orig_vtable_[fi_slot::kUnmakeDirectory]);
        return fn(inst->local_device_, path);
    }

    // Slot 28 (+0x0E0): uint64_t GetDiskFreeSpace(this, const char* path)
    static uint64_t slot_disk_free_space(FiDeviceObject* /*self*/, const char* path_in) {
        auto* inst = active_instance_.load(std::memory_order_acquire);
        if (inst == nullptr || inst->local_device_ == nullptr) {
            return 0u;
        }
        std::string resolved;
        const char* path = translate_path(inst, path_in, resolved, false);
        using Fn = uint64_t (*)(FiDeviceObject*, const char*);
        auto fn = reinterpret_cast<Fn>(inst->orig_vtable_[fi_slot::kDiskFreeSpace]);
        return fn(inst->local_device_, path);
    }

    // Slot 31 (+0x0F8): uint64_t GetFileSize(this, const char* filename)
    static uint64_t slot_get_file_size(FiDeviceObject* /*self*/, const char* filename) {
        auto* inst = active_instance_.load(std::memory_order_acquire);
        if (inst == nullptr || inst->local_device_ == nullptr) {
            return 0u;
        }
        std::string resolved;
        const char* path = translate_path(inst, filename, resolved, false);
        using Fn = uint64_t (*)(FiDeviceObject*, const char*);
        auto fn = reinterpret_cast<Fn>(inst->orig_vtable_[fi_slot::kGetFileSize]);
        return fn(inst->local_device_, path);
    }

    // Slot 33 (+0x108): uint64_t GetFileTime(this, const char* filename)
    static uint64_t slot_get_file_time(FiDeviceObject* /*self*/, const char* filename) {
        auto* inst = active_instance_.load(std::memory_order_acquire);
        if (inst == nullptr || inst->local_device_ == nullptr) {
            return 0u;
        }
        std::string resolved;
        const char* path = translate_path(inst, filename, resolved, false);
        using Fn = uint64_t (*)(FiDeviceObject*, const char*);
        auto fn = reinterpret_cast<Fn>(inst->orig_vtable_[fi_slot::kGetFileTime]);
        return fn(inst->local_device_, path);
    }

    // Slot 34 (+0x110): bool SetFileTime(this, const char* filename, uint64_t filetime)
    static uint8_t slot_set_file_time(FiDeviceObject* /*self*/,
                                      const char* filename,
                                      uint64_t filetime) {
        auto* inst = active_instance_.load(std::memory_order_acquire);
        if (inst == nullptr || inst->local_device_ == nullptr) {
            return 0u;
        }
        std::string resolved;
        const char* path = translate_path(inst, filename, resolved, false);
        using Fn = uint8_t (*)(FiDeviceObject*, const char*, uint64_t);
        auto fn = reinterpret_cast<Fn>(inst->orig_vtable_[fi_slot::kSetFileTime]);
        return fn(inst->local_device_, path, filetime);
    }

    // Slot 35 (+0x118): uint64_t FindFileBeginEx(this, const char* path, void* outData, void* filter)
    static uint64_t slot_find_file_begin_ex(FiDeviceObject* /*self*/,
                                            const char* path_in,
                                            void* out_data,
                                            void* filter) {
        auto* inst = active_instance_.load(std::memory_order_acquire);
        if (inst == nullptr || inst->local_device_ == nullptr) {
            return ~uint64_t{0u};
        }
        std::string resolved;
        const char* path = translate_path(inst, path_in, resolved, false);
        using Fn = uint64_t (*)(FiDeviceObject*, const char*, void*, void*);
        auto fn = reinterpret_cast<Fn>(inst->orig_vtable_[fi_slot::kFindFileBeginEx]);
        return fn(inst->local_device_, path, out_data, filter);
    }

    // Slot 36 (+0x120): uint64_t FindFileBegin(this, const char* path, void* outData)
    static uint64_t slot_find_file_begin(FiDeviceObject* /*self*/,
                                         const char* path_in,
                                         void* out_data) {
        auto* inst = active_instance_.load(std::memory_order_acquire);
        if (inst == nullptr || inst->local_device_ == nullptr) {
            return ~uint64_t{0u};
        }
        std::string resolved;
        const char* path = translate_path(inst, path_in, resolved, false);
        using Fn = uint64_t (*)(FiDeviceObject*, const char*, void*);
        auto fn = reinterpret_cast<Fn>(inst->orig_vtable_[fi_slot::kFindFileBegin]);
        return fn(inst->local_device_, path, out_data);
    }

    // Slot 40 (+0x140): const char* FixRelativeName(this, char* dest, int destSize, const char* src)
    static const char* slot_fix_relative_name(FiDeviceObject* /*self*/,
                                              char* dest,
                                              int32_t dest_size,
                                              const char* src) {
        auto* inst = active_instance_.load(std::memory_order_acquire);
        if (inst == nullptr || inst->local_device_ == nullptr) {
            return dest;
        }
        std::string resolved;
        bool rewritten = false;
        const char* path = translate_path(inst, src, resolved, false, &rewritten);
        if (rewritten && dest != nullptr && dest_size > 0 && path != nullptr) {
            const std::size_t cap = static_cast<std::size_t>(dest_size - 1);
            const std::size_t len = std::min(std::strlen(path), cap);
            std::memmove(dest, path, len);
            dest[len] = '\0';
            return dest;
        }
        using Fn = const char* (*)(FiDeviceObject*, char*, int32_t, const char*);
        auto fn = reinterpret_cast<Fn>(inst->orig_vtable_[fi_slot::kFixRelativeName]);
        return fn ? fn(inst->local_device_, dest, dest_size, path) : dest;
    }

    // Slot 45 (+0x168): uint32_t GetAttributes(this, const char* filename)
    static uint32_t slot_get_attributes(FiDeviceObject* /*self*/, const char* filename) {
        auto* inst = active_instance_.load(std::memory_order_acquire);
        if (inst == nullptr || inst->local_device_ == nullptr) {
            return 0xFFFFFFFFu;
        }
        std::string resolved;
        const char* path = translate_path(inst, filename, resolved, false);
        using Fn = uint32_t (*)(FiDeviceObject*, const char*);
        auto fn = reinterpret_cast<Fn>(inst->orig_vtable_[fi_slot::kGetAttributes]);
        return fn(inst->local_device_, path);
    }

    // Slot 46 (+0x170): bool SetAttributes(this, const char* filename, uint32_t attrs)
    static uint8_t slot_set_attributes(FiDeviceObject* /*self*/,
                                       const char* filename,
                                       uint32_t attrs) {
        auto* inst = active_instance_.load(std::memory_order_acquire);
        if (inst == nullptr || inst->local_device_ == nullptr) {
            return 0u;
        }
        std::string resolved;
        const char* path = translate_path(inst, filename, resolved, false);
        using Fn = uint8_t (*)(FiDeviceObject*, const char*, uint32_t);
        auto fn = reinterpret_cast<Fn>(inst->orig_vtable_[fi_slot::kSetAttributes]);
        return fn(inst->local_device_, path, attrs);
    }

    // Slot 62 (+0x1F0): const char* GetDebugName(this)
    static const char* slot_get_debug_name(FiDeviceObject* /*self*/) noexcept {
        return "ViseVfs";
    }

    FiDeviceObject device_{};
    std::array<void*, kFiDeviceVtableSlotCount> vtable_{};
    std::array<void*, kFiDeviceVtableSlotCount> orig_vtable_{};
    FiDeviceObject* local_device_ = nullptr;
    VfsIndex* index_ = nullptr;
    RedirectLogFn log_fn_ = nullptr;
    void* log_user_ = nullptr;

    inline static std::atomic<LooseFileDevice*> active_instance_{nullptr};
};

} // namespace vise_vfs
