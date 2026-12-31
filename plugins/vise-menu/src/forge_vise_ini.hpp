#pragma once

#include <vise/core_config.hpp>
#include <vise/update_reminder.hpp>

#include <string>
#include <string_view>

namespace forge_preferences {

// Only the nine controls exposed by the VISE pause menu are preferences.
// Parse one explicitly selected assignment at a time with the core's own
// validators. Missing keys retain the trusted settings. Never interpret
// plugin paths, trace files or developer bridge options from this file.
inline void apply_menu_overrides(vise::core::CoreConfig& config, std::string_view text) {
    using Config = vise::core::CoreConfig;
    if (text.starts_with("\xef\xbb\xbf")) text.remove_prefix(3);
    bool in_vise = true;
    while (!text.empty()) {
        const auto end = text.find('\n');
        const auto line = vise::core::strip_ini_comment(text.substr(0, end));
        text.remove_prefix(end == text.npos ? text.size() : end + 1);
        if (line.empty()) continue;
        if (line.front() == '[') {
            std::string section;
            in_vise = vise::core::ini_section_name(line, section) && section == "vise";
            continue;
        }
        std::string key;
        if (!in_vise || !vise::core::ini_assignment_key(line, key)) continue;

        const auto apply = [&](auto member) {
            const auto parsed = vise::core::parse_core_config(line);
            if (parsed.ok) config.*member = parsed.config.*member;
        };
        if (key == "hide_cursor") apply(&Config::hide_cursor);
        else if (key == "auto_skip_intro") apply(&Config::auto_skip_intro);
        else if (key == "update_reminder" || key == "check_updates") apply(&Config::update_reminder);
        else if (key == "frame_gen_compat") apply(&Config::frame_gen_compat);
        else if (key == "log_level") apply(&Config::min_log_level);
        else if (key == "enable_luau_watch") apply(&Config::enable_luau_watch);
        else if (key == "enable_save_blob") apply(&Config::enable_save_blob);
        else if (key == "game_ui_phone") apply(&Config::game_ui_phone);
        else if (key == "game_ui_text") apply(&Config::game_ui_text);
    }
}

} // namespace forge_preferences
