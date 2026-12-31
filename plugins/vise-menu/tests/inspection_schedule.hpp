#pragma once

// Offline QA target only. This finite schedule is read once before the overlay
// starts. Never accept live commands or synthesize user input. The regular menu,
// hotkeys, Dev Bridge queue, focus rules and production plugin are independent.
#include <algorithm>
#include <atomic>
#include <charconv>
#include <cstdint>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

namespace vise_menu::test_cues {
using namespace std::string_view_literals;

struct Cue {
    unsigned delay{};
    std::string key;
};

inline bool allowed(std::string_view key) {
    constexpr std::string_view commands[] = {
        "mark", "world_time/noon_12_00", "world_time/midnight_00_00",
        "world_time/freeze_time", "world_weather/sunny", "world_weather/rain",
        "veh_spawner/lighting_reference", "veh_spawner/test_airfield",
        "veh_spawner/sample_lamps", "veh_extras/inspect_vehicle_doors",
        "veh_spawner/sample_window_lf", "veh_spawner/sample_window_rf",
        "veh_spawner/sample_rear_lamps", "veh_spawner/sample_lid_lights",
        "veh_spawner/sample_mirror_lf", "veh_spawner/sample_mirror_rf",
        "veh_extras/automatic_headlights",
        "veh_extras/release_all_light_overrides", "veh_extras/headlights_mode",
        "veh_extras/high_beams_fullbeam", "veh_extras/left_turn_signal",
        "veh_extras/right_turn_signal", "vehicle/hazard_lights",
        "vehicle/open_all_doors", "vehicle/close_all_doors", "vehicle/repair_wash_now"
    };
    if (std::find(std::begin(commands), std::end(commands), key) != std::end(commands)) return true;
    if (key.size() > 126 || key.empty() || key.find_first_not_of("abcdefghijklmnopqrstuvwxyz_0123456789/") != key.npos) return false;
    const auto slash = key.find('/');
    if (slash == key.npos || slash == key.size() - 1 || key.find('/', slash + 1) != key.npos) return false;
    return (key.starts_with("veh_spawner/"sv) && key.ends_with("_spawn_and_enter"sv)
            && key.size() > "veh_spawner/_spawn_and_enter"sv.size()) ||
           key.starts_with("veh_spawner/inspect_"sv) ||
           key.starts_with("veh_extras/light_group_"sv) ||
           key.starts_with("veh_cat_"sv) ||
           key.starts_with("veh_forge_glass/"sv);
}

inline std::vector<Cue> parse(std::string_view text) {
    std::vector<Cue> out;
    if (text.empty() || text.size() > 24000 || text.back() == ';') return {};
    unsigned total = 0;
    while (!text.empty()) {
        const auto boundary = text.find(';');
        const auto step = text.substr(0, boundary);
        const auto colon = step.find(':');
        if (colon == step.npos || colon == 0 || colon > 5 || out.size() >= 512) return {};
        const auto key = step.substr(colon + 1);
        unsigned delay = 0;
        const auto end = step.data() + colon;
        const auto read = std::from_chars(step.data(), end, delay);
        if (read.ec != std::errc{} || read.ptr != end || delay < 150 || delay > 60000 ||
            (total += delay) > 1200000 || !allowed(key)) return {};
        out.push_back({delay, std::string(key)});
        if (boundary == text.npos) break;
        text.remove_prefix(boundary + 1);
    }
    return out;
}

#if defined(VISE_FORGE_TEST_CUES) && defined(_WIN32)
inline std::atomic<bool> inspection_camera{false};

class Schedule {
    std::vector<Cue> cues_;
    std::size_t next_{};
    std::uint64_t due_{};
    bool started_{};

    static bool one(const char* name) {
        char value[2]{};
        return GetEnvironmentVariableA(name, value, 2) == 1 && value[0] == '1';
    }
public:
    Schedule() {
        if (!one("VEHICLE_SDK_ROAD_INSPECTION") || !one("VISE_FORGE_LOCAL_SCENE_TEST") ||
            (!GetEnvironmentVariableW(L"LARP_CAPTURE_FRAMES", nullptr, 0) &&
             !GetEnvironmentVariableW(L"SUSPECT_CAPTURE_FRAMES", nullptr, 0))) return;
        std::string value(24001, '\0');
        const DWORD size = GetEnvironmentVariableA("VISE_FORGE_SCENE_PLAN", value.data(), static_cast<DWORD>(value.size()));
        if (size && size < value.size()) cues_ = parse(std::string_view(value).substr(0, size));
    }
    ~Schedule() { inspection_camera.store(false); }

    template<class Invoke, class Report>
    void tick(bool ready, bool interrupted, Invoke invoke, Report report) {
        if (next_ >= cues_.size()) return;
        const auto now = GetTickCount64();
        if (!started_) {
            if (!ready || interrupted) return;
            started_ = true;
            due_ = now + cues_[0].delay;
        }
        if (interrupted || now > due_ + 12000) {
            next_ = cues_.size();
            inspection_camera.store(false);
            report("interrupted");
            return;
        }
        if (!ready || now < due_) return;
        const auto& cue = cues_[next_];
        if (cue.key.starts_with("veh_spawner/inspect_"))
            inspection_camera.store(cue.key != "veh_spawner/inspect_finish");
        const bool ok = cue.key == "mark" || invoke(cue.key);
        report(std::to_string(next_) + " " + std::to_string(now) + " " + cue.key +
               (ok ? " ok" : " failed"));
        if (!ok || ++next_ == cues_.size()) {
            next_ = cues_.size();
            inspection_camera.store(false);
            report(ok ? "finished" : "aborted");
            return;
        }
        due_ = now + cues_[next_].delay;
    }
};
#endif
} // namespace vise_menu::test_cues
