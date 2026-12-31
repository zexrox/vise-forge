#pragma once

#include "forge_audio_scene.hpp"

namespace vise_menu::sound {
// Allocation and cylinder simulation happen only on the output thread.
// Moving closer to another vehicle cannot exchange their phases or pedal state.
class Mixer {
    struct Slot {
        Owner owner{};
        std::unique_ptr<vf_engine::Voice> voice;
    };
    std::array<Slot, audible> slots_{};
    const Recipes& recipes_;
public:
    explicit Mixer(const Recipes& recipes) : recipes_(recipes) {}
    void clear() noexcept { slots_ = {}; }

    bool render(const Scene& scene, vf_engine::Block& mixed) {
        mixed.fill(0.f);
        for (auto& slot : slots_)
            if (slot.voice && !scene.contains(slot.owner)) slot = {};

        bool ready = false;
        vf_engine::Block samples;
        for (std::size_t i = 0; i < scene.count; ++i) {
            const auto& src = scene.sources[i];
            auto slot = std::find_if(slots_.begin(), slots_.end(), [&](const Slot& s) {
                return s.voice && s.owner == src.owner;
            });
            if (slot == slots_.end()) {
                slot = std::find_if(slots_.begin(), slots_.end(), [](const Slot& s) { return !s.voice; });
                if (slot == slots_.end()) continue;
                slot->owner = src.owner;
                slot->voice = std::make_unique<vf_engine::Voice>(recipes_.at(src.owner.model).preset);
            }
            if (!slot->voice->render(src.state,samples)) continue;
            ready = true;
            const auto edge = std::clamp((48.f-std::sqrt(src.distance2)) / 8.f, 0.f, 1.f);
            for (std::size_t j = 0; j < mixed.size(); ++j)
                mixed[j] += edge * samples[j];
        }
        // Only peaks where two voices coincide need additional headroom.
        for (auto& value : mixed) {
            const auto level = std::abs(value);
            if (level > .94f)
                value = std::copysign(.94f + .055f*std::tanh((level-.94f)/.055f), value);
        }
        return ready;
    }
};
} // namespace vise_menu::sound
