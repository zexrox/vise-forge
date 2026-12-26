#pragma once

#include "../src/addon_index.hpp"
#include "../src/trainer.hpp"

#include <Windows.h>
#include <psapi.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string_view>

namespace vise_menu::tests {

// The driver starts a fresh process per measurement. Sample the process high
// water mark while the result is alive, before validation or output.
using BenchmarkClock = std::chrono::steady_clock;

inline void report_addon_sample(BenchmarkClock::time_point start) {
    const auto elapsed = BenchmarkClock::now() - start;
    PROCESS_MEMORY_COUNTERS memory{};
    if (!GetProcessMemoryInfo(GetCurrentProcess(), &memory, sizeof(memory))) {
        std::fputs("Cannot read peak working set\n", stderr);
        std::exit(EXIT_FAILURE);
    }
    std::printf("%lld %zu\n", std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count(),
                memory.PeakWorkingSetSize / 1024);
}

// Used only by tools/benchmark_addons.py. Generate outside the measured process
// so that fixture size cannot inflate the reported peak working set.
inline int benchmark_addons(std::string_view mode) {
    if (mode == "fixtures") {
        for (int i = 0; i < 1000; ++i) {
            char id[32];
            std::snprintf(id, sizeof(id), "bench_%04d", i);
            std::printf("%s\t%016llx\tSynthetic car %04d\n", id, natives::model_hash64(id), i);
        }
        return 0;
    }

    // The driver uses a temporary working directory, never the user's profile.
    const auto root = std::filesystem::current_path();
    if (!std::filesystem::is_regular_file(root / "VehicleForge" / "addons.tsv") ||
        _wputenv_s(L"LOCALAPPDATA", root.c_str()) ||
        _wputenv_s(L"VISE_STARTUP_RESOURCES", L"") ||
        _wputenv_s(L"VEHICLE_SDK_ROAD_INSPECTION", L"")) return EXIT_FAILURE;

    if (mode == "parse") {
        const auto start = BenchmarkClock::now();
        const auto index = forge_index::load(root);
        report_addon_sample(start);
        if (index.status != forge_index::Status::ready && index.status != forge_index::Status::partial &&
            index.status != forge_index::Status::empty) return EXIT_FAILURE;
        for (const auto& package : index.packages) std::puts(package.id.c_str());
        return 0;
    }
    if (mode != "first" && mode != "cached") return EXIT_FAILURE;

    // Keep only the parent page synthetic. Time the real submenu selection,
    // including index lookup, page construction and navigation setup.
    Trainer trainer;
    MenuUi ui;
    int spawner_builds = 0;
    ui.set_page_builder([&](const std::string& id) {
        if (id == "veh_spawner") ++spawner_builds;
        if (id != "main") return trainer.build_page(id);
        MenuPage parent;
        parent.id = id;
        auto& link = parent.rows.emplace_back();
        link.kind = RowKind::Submenu;
        link.target_menu = "veh_spawner";
        return parent;
    });
    ui.set_open(true);
    if (mode == "cached") {
        ui.nav_select();
        if (ui.current_menu_id() != "veh_spawner" || !ui.selected_row()) return EXIT_FAILURE;
        ui.nav_back();
    }
    const int prior_builds = mode == "first" ? 0 : 1;
    if (ui.current_menu_id() != "main" || spawner_builds != prior_builds) return EXIT_FAILURE;
    const auto start = BenchmarkClock::now();
    ui.nav_select();
    report_addon_sample(start);
    if (ui.current_menu_id() != "veh_spawner") return EXIT_FAILURE;

    // Detach the builder after timing. Otherwise nav_down rebuilds small pages
    // and the check can end up reading a different page from the one timed.
    ui.set_page_builder({});
    const int count = ui.filtered_row_count();
    for (int i = 0; i < count; ++i) {
        const auto* row = ui.selected_row();
        if (!row || spawner_builds != prior_builds + 1) return EXIT_FAILURE;
        // The first built-in submenu follows the entire installed section.
        if (row->kind == RowKind::Submenu && row->target_menu == "veh_favorites") return 0;
        if (row->kind != RowKind::Action) return EXIT_FAILURE;
        if (row->label == "Refresh Installed Add-ons" && row->on_activate) continue;
        if (row->right_text == "INFO" && !row->on_activate) {
            std::printf("INFO %s\n", row->label.c_str());
        } else if (row->label == "Delete last add-on" && row->on_activate) {
            std::puts("DELETE");
        } else if (row->description.starts_with("bench_") && row->on_activate) {
            std::printf("%s\t%s\n", row->description.c_str(), row->label.c_str());
        } else {
            return EXIT_FAILURE;
        }
        ui.nav_down();
    }
    return EXIT_FAILURE;
}

} // namespace vise_menu::tests
