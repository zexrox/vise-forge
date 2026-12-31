// No runner or game files required. The real adapter inventory verifies both
// sessions, including its normal read leases while menu settings change.
#include "menu_settings.hpp"
#include "forge_vise_ini.hpp"
#include "garage_store.hpp"
#include "prop_sets.hpp"
#include "saved_locations.hpp"
#include "vehicle_favorites.hpp"
#include "loadout_presets.hpp"
#include "../../../adapters/vehicle_forge/verified_inputs.hpp"

#include <cstdio>
#include <stdexcept>

namespace {
namespace fs = std::filesystem;
namespace prefs = forge_preferences;
using namespace vise_menu;

#define CHECK(expr) do { if (!(expr)) throw std::runtime_error(#expr); } while (false)

struct Scratch {
    fs::path root = fs::temp_directory_path() / (L"vf-" + std::to_wstring(GetCurrentProcessId()));
    Scratch() { CHECK(fs::create_directory(root)); }
    ~Scratch() {
        std::error_code ec;
        fs::remove_all(root, ec);
    }
};

struct Installation {
    fs::path mods, folder, runtime, plugin, resources;

    explicit Installation(const fs::path& runner)
        : mods(runner / L"mods"), folder(mods / L"VehicleForge"), runtime(folder / L"runtime"),
          plugin(runtime / L"plugins/vise-menu.asi"), resources(folder / L"session/resources.tsv") {
        fs::create_directories(plugin.parent_path());
        fs::create_directories(resources.parent_path());
        CHECK(prefs::write_text(folder / L"addons.tsv", ""));
        CHECK(prefs::write_text(resources, "resources"));
    }
    void select() const {
        CHECK(SetEnvironmentVariableW(L"VISE_FORGE_PROFILE_ROOT", mods.c_str()));
        CHECK(SetEnvironmentVariableW(L"VISE_FORGE_SESSION_RESOURCES", resources.c_str()));
    }
};

void test_settings() {
    Scratch tmp;
    const auto local = tmp.root / L"u";
    CHECK(fs::create_directory(local));
    CHECK(SetEnvironmentVariableW(L"LOCALAPPDATA", local.c_str()));
    SetEnvironmentVariableW(L"VISE_FORGE_PROFILE_ROOT", nullptr);
    SetEnvironmentVariableW(L"VISE_FORGE_SESSION_RESOURCES", nullptr);
    const Installation runner(tmp.root / L"Runner \u00c4");
    const auto resolve = [&] { return resolve_settings_path_from_paths(runner.plugin, local); };
    CHECK(!prefs::ini(runner.runtime));
    CHECK(resolve() == runner.plugin.parent_path() / kSettingsFileName);
    CHECK(resolve_settings_path_from_paths({}, local) == local / kSettingsFileName);

    runner.select();
    const auto settings = resolve();
    const auto base = settings.parent_path();
    CHECK(base.parent_path() == local / L"VehicleForge/RunnerPreferences");
    CHECK(base.filename().native().size() == 64);
    const auto ini = prefs::ini(runner.runtime);
    CHECK(ini && *ini == base / L"vise.ini");
    std::string digest, content;
    {
        vehicle_forge::Files live;
        CHECK(live.small(runner.resources, vehicle_forge::Status::resources) == "resources");
        digest = live.session_digest(runner.folder);
        CHECK(resolve() == settings);
        MenuSettingsStore profile;
        profile.set_path(settings);
        CHECK(profile.save());
        CHECK(profile.save());
        GarageStore garage;
        CHECK(garage.load(base));
        GarageVehicle car;
        car.name = "Slot";
        car.model_hash = 42;
        car.model_name = "example";
        CHECK(garage.put(car));
        PropSetStore props;
        CHECK(props.load(base));
        PropSet set;
        set.name = "Layout";
        set.props.push_back({1, "example", {}, {}, true, false, true});
        CHECK(props.put(set));
        CHECK(SavedLocationStore{}.save_to_file(base / kSavedLocationsFileName));
        CHECK(LoadoutPresetStore{}.save_to_file(base / kLoadoutFileName));
        CHECK(VehicleFavoritesStore{}.save_to_file(base / L"favorites.json"));
        CHECK(prefs::read_ini(*ini, content) && content.empty());
        CHECK(prefs::write_ini(*ini, "[vise]\nhide_cursor = true\ncheck_updates = true\n"));
        CHECK(prefs::read_ini(*ini, content));
        CHECK(prefs::write_ini(*ini, vise::core::rewrite_update_reminder_ini(content, false)));
    }
    {
        vehicle_forge::Files next;
        CHECK(next.session_digest(runner.folder) == digest);
        CHECK(!fs::exists(runner.runtime / L"vise.ini"));
        CHECK(!fs::exists(runner.mods.parent_path() / L"vise.ini"));
        MenuSettingsStore profile;
        profile.set_path(resolve());
        CHECK(profile.load());
        GarageStore garage;
        CHECK(garage.load(base) && garage.entries().size() == 1);
        PropSetStore props;
        CHECK(props.load(base) && props.entries().size() == 1);
        CHECK(prefs::read_ini(*ini, content) && !vise::core::read_update_reminder_enabled(content));
        vise::core::CoreConfig config;
        config.auto_skip_intro = true;
        prefs::apply_menu_overrides(config, content);
        CHECK(config.hide_cursor && config.auto_skip_intro && !config.update_reminder);
        prefs::apply_menu_overrides(config,
            "[vise]\nplugins_dir=external\nprofiles_dir=other\nscripts_dir=other\nenable_overlay=false\n"
            "enable_plugin_watch=true\nstop_game_watchdog=true\nlog_level=warn\nframe_gen_compat=safe\n"
            "hide_cursor=invalid\n[luau]\nauto_skip_intro=false\n[dev_bridge]\nenabled=true\n"
            "[tracer]\nenabled=true\nupdate_reminder=true\n");
        CHECK(config.plugins_dir == "plugins" && config.profiles_dir == "profiles" && config.scripts_dir == "scripts");
        CHECK(!config.dev_bridge_enabled && !config.enable_plugin_watch && !config.stop_game_watchdog);
        CHECK(config.enable_overlay && config.hide_cursor && config.auto_skip_intro && !config.update_reminder);
        CHECK(config.min_log_level == VISE_LOG_WARN && config.frame_gen_compat == vise::core::FrameGenCompatMode::safe);
    }
    const Installation other(tmp.root / L"other");
    other.select();
    CHECK(resolve().empty());
    const auto other_ini = prefs::ini(other.runtime);
    CHECK(other_ini && !other_ini->empty() && other_ini != ini && !fs::exists(*other_ini));
    runner.select();
    CHECK(resolve() == settings);
    CHECK(SetEnvironmentVariableW(L"LOCALAPPDATA", runner.runtime.c_str()));
    CHECK(resolve().empty() && prefs::ini(runner.runtime).value().empty());
    CHECK(!prefs::write_ini({}, "invalid") && prefs::child({}, L"favorites.json").empty());
    CHECK(SetEnvironmentVariableW(L"LOCALAPPDATA", local.c_str()));
    CHECK(SetEnvironmentVariableW(L"VISE_FORGE_SESSION_RESOURCES", other.resources.c_str()));
    CHECK(resolve().empty() && resolve_settings_path_from_paths({}, local).empty());
    runner.select();
    if (CreateHardLinkW((local / L"alias.ini").c_str(), ini->c_str(), nullptr)) {
        CHECK(!prefs::read_ini(*ini, content) && !prefs::write_ini(*ini, "invalid"));
    }
    if (CreateHardLinkW((local / L"alias.json").c_str(), settings.c_str(), nullptr)) {
        MenuSettingsStore profile;
        profile.set_path(settings);
        CHECK(!profile.load() && !profile.save());
    }
    // Confirm that the adapter still rejects a foreign file in its inventory.
    CHECK(prefs::write_text(runner.plugin.parent_path() / kSettingsFileName, "{}"));
    try {
        vehicle_forge::Files tampered;
        (void)tampered.session_digest(runner.folder);
        CHECK(false);
    } catch (vehicle_forge::Status status) {
        CHECK(status == vehicle_forge::Status::layout);
    }
}
} // namespace

int main() {
    try {
        test_settings();
        std::puts("Profile persisted across inventory checks. Startup settings and fallback protected.");
        return 0;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "Preferences check failed: %s\n", e.what());
    } catch (vehicle_forge::Status status) {
        std::fprintf(stderr, "Unexpected adapter status %u\n", static_cast<unsigned>(status));
    }
    return 1;
}
