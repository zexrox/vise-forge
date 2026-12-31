set(vise_menu_saved_entities_sources src/garage_store.cpp src/prop_sets.cpp)
set(vise_menu_saved_entities_menu_sources src/garage_menu.cpp src/prop_sets_menu.cpp)

if(VISE_BUILD_HOSTS OR BUILD_TESTING)
    add_executable(vise_menu_spawn_tests tests/vehicle_spawn_tests.cpp)
    target_include_directories(vise_menu_spawn_tests PRIVATE src)
    target_link_libraries(vise_menu_spawn_tests PRIVATE vise::sdk)
    target_compile_features(vise_menu_spawn_tests PRIVATE cxx_std_20)
    if(MSVC)
        target_compile_options(vise_menu_spawn_tests PRIVATE /W4 /permissive- /utf-8)
    else()
        target_compile_options(vise_menu_spawn_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME vise.offline.menu_spawn_acquisition COMMAND vise_menu_spawn_tests)

    add_executable(vise_menu_saved_entities_tests
        tests/saved_entities_tests.cpp
        ${vise_menu_saved_entities_sources}
    )
    target_include_directories(vise_menu_saved_entities_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
    target_link_libraries(vise_menu_saved_entities_tests PRIVATE vise::sdk)
    target_compile_features(vise_menu_saved_entities_tests PRIVATE cxx_std_20)
    if(MSVC)
        target_compile_options(vise_menu_saved_entities_tests PRIVATE /W4 /permissive- /utf-8)
    else()
        target_compile_options(vise_menu_saved_entities_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    foreach(feature IN ITEMS garage prop_sets weapon_catalog)
        add_test(NAME vise.offline.menu_${feature}_unit COMMAND vise_menu_saved_entities_tests ${feature})
    endforeach()

    if(WIN32 AND TARGET vise_offline_core)
        add_executable(vise_forge_preferences_tests tests/forge_preferences_tests.cpp
            ${vise_menu_saved_entities_sources})
        target_include_directories(vise_forge_preferences_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
        target_link_libraries(vise_forge_preferences_tests PRIVATE vise::offline_core bcrypt)
        target_compile_features(vise_forge_preferences_tests PRIVATE cxx_std_20)
        if(MSVC)
            target_compile_options(vise_forge_preferences_tests PRIVATE /W4 /permissive- /utf-8)
        endif()
        add_test(NAME vise.offline.forge_preferences COMMAND vise_forge_preferences_tests)
    endif()

    add_executable(vise_menu_corona_tests tests/corona_scan_tests.cpp)
    target_include_directories(vise_menu_corona_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
    target_compile_features(vise_menu_corona_tests PRIVATE cxx_std_20)
    if(MSVC)
        target_compile_options(vise_menu_corona_tests PRIVATE /W4 /permissive- /utf-8)
    else()
        target_compile_options(vise_menu_corona_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME vise.offline.menu_corona_scan COMMAND vise_menu_corona_tests)

    add_executable(vise_menu_portable_tests
        tests/portable_logic_tests.cpp
        src/menu_i18n.cpp
    )
    target_include_directories(vise_menu_portable_tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
    )
    target_compile_definitions(vise_menu_portable_tests PRIVATE
        VISE_MENU_LOCALES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/locales"
    )
    target_link_libraries(vise_menu_portable_tests PRIVATE
        vise::sdk
    )
    target_compile_features(vise_menu_portable_tests PRIVATE cxx_std_20)
    if(MSVC)
        target_compile_options(vise_menu_portable_tests PRIVATE /W4 /permissive- /utf-8)
    else()
        target_compile_options(vise_menu_portable_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(
        NAME vise.offline.menu_portable_unit
        COMMAND vise_menu_portable_tests
    )

    add_executable(vise_menu_portable_unit_tests
        tests/menu_portable_unit_tests.cpp
    )
    target_include_directories(vise_menu_portable_unit_tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
    )
    target_link_libraries(vise_menu_portable_unit_tests PRIVATE
        vise::sdk
    )
    target_compile_features(vise_menu_portable_unit_tests PRIVATE cxx_std_20)
    if(MSVC)
        target_compile_options(vise_menu_portable_unit_tests PRIVATE /W4 /WX /permissive- /utf-8)
    else()
        target_compile_options(vise_menu_portable_unit_tests PRIVATE -Wall -Wextra -Wpedantic -Werror)
    endif()
    add_test(
        NAME vise.offline.menu_chaos_expand_unit
        COMMAND vise_menu_portable_unit_tests
    )

    add_executable(vise_menu_missions_anims_stats_tests
        tests/missions_anims_stats_tests.cpp
    )
    target_include_directories(vise_menu_missions_anims_stats_tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
    )
    target_link_libraries(vise_menu_missions_anims_stats_tests PRIVATE
        vise::sdk
    )
    if(WIN32 AND TARGET vise_offline_core)
        target_link_libraries(vise_menu_missions_anims_stats_tests PRIVATE vise::offline_core)
        target_compile_definitions(vise_menu_missions_anims_stats_tests PRIVATE VISE_TEST_STORY_CORE)
    endif()
    target_compile_features(vise_menu_missions_anims_stats_tests PRIVATE cxx_std_20)
    if(MSVC)
        target_compile_options(vise_menu_missions_anims_stats_tests PRIVATE /W4 /permissive- /utf-8)
    else()
        target_compile_options(vise_menu_missions_anims_stats_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(
        NAME vise.offline.menu_missions_anims_stats
        COMMAND vise_menu_missions_anims_stats_tests
    )

    add_executable(vise_menu_kerosene_ports_tests
        tests/kerosene_ports_tests.cpp
    )
    target_include_directories(vise_menu_kerosene_ports_tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
    )
    target_link_libraries(vise_menu_kerosene_ports_tests PRIVATE
        vise::sdk
    )
    target_compile_features(vise_menu_kerosene_ports_tests PRIVATE cxx_std_20)
    if(MSVC)
        target_compile_options(vise_menu_kerosene_ports_tests PRIVATE /W4 /permissive- /utf-8)
    else()
        target_compile_options(vise_menu_kerosene_ports_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(
        NAME vise.offline.menu_training_levels_unit
        COMMAND vise_menu_kerosene_ports_tests training
    )
    add_test(
        NAME vise.offline.menu_sandbox_toys_unit
        COMMAND vise_menu_kerosene_ports_tests sandbox
    )

    add_executable(vise_menu_toggle_key_tests
        tests/toggle_key_tests.cpp
    )
    target_include_directories(vise_menu_toggle_key_tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
    )
    target_link_libraries(vise_menu_toggle_key_tests PRIVATE
        vise::sdk
    )
    target_compile_features(vise_menu_toggle_key_tests PRIVATE cxx_std_20)
    if(MSVC)
        target_compile_options(vise_menu_toggle_key_tests PRIVATE /W4 /permissive- /utf-8)
    else()
        target_compile_options(vise_menu_toggle_key_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(
        NAME vise.offline.menu_toggle_key_unit
        COMMAND vise_menu_toggle_key_tests
    )

    add_executable(vise_menu_save_warning_tests
        tests/save_warning_tests.cpp
    )
    target_include_directories(vise_menu_save_warning_tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
    )
    target_link_libraries(vise_menu_save_warning_tests PRIVATE
        vise::sdk
    )
    target_compile_features(vise_menu_save_warning_tests PRIVATE cxx_std_20)
    if(MSVC)
        target_compile_options(vise_menu_save_warning_tests PRIVATE /W4 /permissive- /utf-8)
    else()
        target_compile_options(vise_menu_save_warning_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(
        NAME vise.offline.menu_save_warning_unit
        COMMAND vise_menu_save_warning_tests
    )

    find_package(Threads REQUIRED)
    add_executable(vise_menu_dev_action_queue_tests
        tests/dev_action_queue_tests.cpp
    )
    target_include_directories(vise_menu_dev_action_queue_tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
    )
    target_link_libraries(vise_menu_dev_action_queue_tests PRIVATE
        vise::sdk
        Threads::Threads
    )
    target_compile_features(vise_menu_dev_action_queue_tests PRIVATE cxx_std_20)
    if(MSVC)
        target_compile_options(vise_menu_dev_action_queue_tests PRIVATE /W4 /permissive- /utf-8)
    else()
        target_compile_options(vise_menu_dev_action_queue_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(
        NAME vise.offline.menu_dev_action_queue_unit
        COMMAND vise_menu_dev_action_queue_tests
    )
endif()

if(NOT WIN32 OR NOT VISE_BUILD_MENU_PLUGIN)
    return()
endif()

if(NOT VISE_ENABLE_IMGUI_OVERLAY)
    message(FATAL_ERROR "vise-menu needs Dear ImGui: configure with -DVISE_ENABLE_IMGUI_OVERLAY=ON")
endif()
if(NOT TARGET vise::dx12_overlay)
    message(FATAL_ERROR "vise-menu needs the DX12 overlay: configure with -DVISE_BUILD_CORE=ON")
endif()

# The D3D11 backend still serves Windows runners; reuse the core's Dear ImGui
# (linked through vise::dx12_overlay) so both overlays share one instance.
include(FetchContent)
FetchContent_GetProperties(vise_imgui)
if(NOT vise_imgui_POPULATED)
    FetchContent_Declare(vise_imgui
        URL "https://github.com/ocornut/imgui/archive/refs/tags/v1.91.6.zip"
        URL_HASH SHA256=549963a124817c03514ceb9d3f49d4a5a4c10bdc747fdc62d3797b9b2030135f
        DOWNLOAD_EXTRACT_TIMESTAMP FALSE
        SOURCE_SUBDIR vise-populate-only
    )
    FetchContent_MakeAvailable(vise_imgui)
endif()

add_library(vise_menu_dx11_backend STATIC
    "${vise_imgui_SOURCE_DIR}/backends/imgui_impl_dx11.cpp"
)
target_include_directories(vise_menu_dx11_backend SYSTEM PUBLIC
    "${vise_imgui_SOURCE_DIR}"
    "${vise_imgui_SOURCE_DIR}/backends"
)
target_compile_definitions(vise_menu_dx11_backend PRIVATE IMGUI_IMPL_WIN32_DISABLE_GAMEPAD)
target_link_libraries(vise_menu_dx11_backend PUBLIC d3d11 dxgi)
target_compile_features(vise_menu_dx11_backend PUBLIC cxx_std_11)
set_target_properties(vise_menu_dx11_backend PROPERTIES COMPILE_WARNING_AS_ERROR OFF)
if(MSVC)
    target_compile_options(vise_menu_dx11_backend PRIVATE /W0 /utf-8)
else()
    target_compile_options(vise_menu_dx11_backend PRIVATE -w)
endif()

add_library(vise_menu_pictures STATIC src/preview.cpp src/preview_cache.cpp src/ttpf.cpp)
target_compile_definitions(vise_menu_pictures PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
target_compile_features(vise_menu_pictures PRIVATE cxx_std_20)
if(MSVC)
    target_compile_options(vise_menu_pictures PRIVATE /utf-8 /bigobj)
endif()

add_library(vise_menu_asi SHARED
    ${vise_menu_saved_entities_sources}
    ${vise_menu_saved_entities_menu_sources}
    src/plugin_entry.cpp
    src/hover_preview.cpp
    src/menu_i18n.cpp
    src/menu_ui.cpp
    src/menu_overlay.cpp
    src/mission_replay.cpp
    src/mission_catalog.cpp
    src/save_protection.cpp
    src/overlay_d3d11.cpp
    src/overlay_dx12.cpp
    src/sandbox_toys.cpp
    ../scarlett_image.cpp
    src/scarlett_runtime.cpp
    src/trainer.cpp
    src/training_levels.cpp
    src/vehicle_handling.cpp
)

set_target_properties(vise_menu_asi PROPERTIES
    PREFIX ""
    OUTPUT_NAME "vise-menu"
    SUFFIX ".asi"
)
vise_attach_win32_version(vise_menu_asi DESCRIPTION "VISE menu plugin")

target_compile_definitions(vise_menu_asi PRIVATE
    UNICODE
    _UNICODE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
)

# Local test fixture. Opt in on this configure only. A normal build has
# neither the schedule nor the associated test-camera lifetime.
if(BUILD_TESTING)
    add_executable(vise_inspection_schedule_tests tests/inspection_schedule_tests.cpp)
    target_compile_features(vise_inspection_schedule_tests PRIVATE cxx_std_20)
    add_test(NAME vise.offline.inspection_schedule COMMAND vise_inspection_schedule_tests)
    if("$ENV{VISE_FORGE_BUILD_LOCAL_SCENES}" STREQUAL "1")
        target_compile_definitions(vise_menu_asi PRIVATE VISE_FORGE_TEST_CUES=1)
    endif()
endif()

target_link_libraries(vise_menu_asi PRIVATE
    vise_menu_pictures
    vise::sdk
    vise::dx12_overlay
    vise_menu_dx11_backend
    d3d11
    d3d12
    dxgi
    dwmapi
    user32
    gdi32
    d3dcompiler
    bcrypt
)

target_compile_features(vise_menu_asi PRIVATE cxx_std_20)
target_include_directories(vise_menu_asi PRIVATE "${PROJECT_SOURCE_DIR}/core/include")

# Explicit local opt-in. The normal Vise Forge build does not depend on
# Vehicle Forge. Private combined builds compile Qurt23's original GPL-3.0-only
# DSP from source. There is no extra DLL, player, plugin or Studio process.
set(VISE_FORGE_ENGINE_SOURCE "" CACHE FILEPATH "Optional path to Vehicle Forge engine_sound/native/enginesynth.cpp")
if(VISE_FORGE_ENGINE_SOURCE)
    get_filename_component(vf_native "${VISE_FORGE_ENGINE_SOURCE}" DIRECTORY)
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    set(vf_limits "${CMAKE_CURRENT_BINARY_DIR}/vf_engine_ranges.inc")
    set(vf_defaults "${CMAKE_CURRENT_BINARY_DIR}/vf_engine_defaults.inc")
    add_custom_command(OUTPUT "${vf_limits}" "${vf_defaults}"
        COMMAND "${Python3_EXECUTABLE}" -B "${vf_native}/emit_limits.py" "${vf_limits}" "${vf_defaults}"
        DEPENDS "${vf_native}/emit_limits.py" "${vf_native}/../parameters.py"
        VERBATIM)
    add_library(vise_forge_engine STATIC "${VISE_FORGE_ENGINE_SOURCE}" "${vf_limits}" "${vf_defaults}"
        src/forge_audio.cpp)
    target_compile_features(vise_forge_engine PUBLIC cxx_std_20)
    target_compile_definitions(vise_forge_engine PRIVATE VF_EMBEDDED_SOUND NOMINMAX WIN32_LEAN_AND_MEAN)
    target_include_directories(vise_forge_engine PRIVATE "${vf_native}" "${CMAKE_CURRENT_BINARY_DIR}")
    target_link_libraries(vise_forge_engine PRIVATE vise::sdk winmm bcrypt)
    target_compile_definitions(vise_menu_asi PRIVATE VISE_FORGE_SOUND=1)
    target_link_libraries(vise_menu_asi PRIVATE vise_forge_engine)
    if(MSVC)
        target_compile_options(vise_forge_engine PRIVATE /permissive- /utf-8 /fp:precise)
        target_link_options(vise_menu_asi PRIVATE /DELAYLOAD:winmm.dll /DELAYLOAD:bcrypt.dll)
    endif()
    if(VISE_BUILD_HOSTS OR BUILD_TESTING)
        add_executable(vise_menu_audio_tests tests/forge_audio_tests.cpp)
        target_link_libraries(vise_menu_audio_tests PRIVATE vise_forge_engine vise::sdk winmm bcrypt)
        target_include_directories(vise_menu_audio_tests PRIVATE "${vf_native}" "${CMAKE_CURRENT_BINARY_DIR}"
            "${CMAKE_CURRENT_SOURCE_DIR}/src")
        target_compile_definitions(vise_menu_audio_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
        if(MSVC)
            target_compile_options(vise_menu_audio_tests PRIVATE /W4 /permissive- /utf-8)
        endif()
        add_test(NAME vise.offline.engine_audio COMMAND vise_menu_audio_tests)
    endif()
endif()


if(MSVC)
    target_compile_options(vise_menu_asi PRIVATE /W4 /permissive- /utf-8 /bigobj)
    target_link_libraries(vise_menu_asi PRIVATE delayimp)
    # Keep overlay dependencies out of the ASI's load-time import table.
    target_link_options(vise_menu_asi PRIVATE
        /DELAYLOAD:d3d11.dll
        /DELAYLOAD:d3d12.dll
        /DELAYLOAD:dxgi.dll
        /DELAYLOAD:dwmapi.dll
        /DELAYLOAD:user32.dll
        /DELAYLOAD:gdi32.dll
        /DELAYLOAD:d3dcompiler_47.dll
        /DELAYLOAD:shell32.dll
        /DELAYLOAD:imm32.dll
        # Debug retains the DX12 overlay's WIC initialization code.
        $<$<CONFIG:Debug>:/DELAYLOAD:ole32.dll>
    )
else()
    target_compile_options(vise_menu_asi PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(VISE_BUILD_HOSTS AND TARGET vise_offline_core)
    add_executable(vise_menu_offline_smoke tests/offline_smoke.cpp)
    target_link_libraries(vise_menu_offline_smoke PRIVATE vise::offline_core)
    target_compile_features(vise_menu_offline_smoke PRIVATE cxx_std_20)
    add_dependencies(vise_menu_offline_smoke vise_menu_asi)
    if(MSVC)
        target_compile_options(vise_menu_offline_smoke PRIVATE /W4 /permissive- /utf-8)
    else()
        target_compile_options(vise_menu_offline_smoke PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(
        NAME vise.offline.menu_plugin_smoke
        COMMAND vise_menu_offline_smoke $<TARGET_FILE:vise_menu_asi>
    )
    add_test(
        NAME vise.offline.menu_implicit_detach
        COMMAND vise_menu_offline_smoke $<TARGET_FILE:vise_menu_asi> --implicit-detach
    )

    add_executable(vise_menu_ui_tests
        ${vise_menu_saved_entities_sources}
        ${vise_menu_saved_entities_menu_sources}
        tests/menu_ui_tests.cpp
        tests/hover_preview_tests.cpp
        src/hover_preview.cpp
        src/menu_i18n.cpp
        src/menu_ui.cpp
        src/mission_replay.cpp
        src/mission_catalog.cpp
        src/save_protection.cpp
        src/sandbox_toys.cpp
        ../scarlett_image.cpp
        src/scarlett_runtime.cpp
        src/trainer.cpp
        src/training_levels.cpp
        src/vehicle_handling.cpp
    )
    target_compile_definitions(vise_menu_ui_tests PRIVATE
        UNICODE
        _UNICODE
        WIN32_LEAN_AND_MEAN
        NOMINMAX
    )
    target_link_libraries(vise_menu_ui_tests PRIVATE vise::sdk vise::dx12_overlay vise_menu_dx11_backend)
    target_compile_features(vise_menu_ui_tests PRIVATE cxx_std_20)
    target_include_directories(vise_menu_ui_tests PRIVATE "${PROJECT_SOURCE_DIR}/core/include")
    if(MSVC)
        target_compile_options(vise_menu_ui_tests PRIVATE /W4 /permissive- /utf-8 /bigobj)
    else()
        target_compile_options(vise_menu_ui_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(
        NAME vise.offline.menu_ui_unit
        COMMAND vise_menu_ui_tests
    )
    add_test(
        NAME vise.offline.addon_light_routes
        COMMAND vise_menu_ui_tests --addon-light-routes
    )

    # Do not import player-created add-on labels into localization fixtures.
    set(ui_fixture_home "${CMAKE_CURRENT_BINARY_DIR}/menu-fixtures")
    file(MAKE_DIRECTORY "${ui_fixture_home}")
    set_tests_properties(vise.offline.menu_ui_unit vise.offline.addon_light_routes
        PROPERTIES ENVIRONMENT "LOCALAPPDATA=${ui_fixture_home};APPDATA=${ui_fixture_home}"
        ENVIRONMENT_MODIFICATION "VISE_FORGE_PROFILE_ROOT=unset:")

    add_executable(vise_menu_overlay_tests
        tests/overlay_tests.cpp
        src/menu_i18n.cpp
        src/menu_ui.cpp
        src/overlay_d3d11.cpp
    )
    target_compile_definitions(vise_menu_overlay_tests PRIVATE
        UNICODE
        _UNICODE
        WIN32_LEAN_AND_MEAN
        NOMINMAX
    )
    target_link_libraries(vise_menu_overlay_tests PRIVATE
        vise::sdk
        vise::dx12_overlay
        vise_menu_dx11_backend
        d3d11
        dxgi
        dwmapi
        user32
        gdi32
    )
    target_compile_features(vise_menu_overlay_tests PRIVATE cxx_std_20)
    if(MSVC)
        target_compile_options(vise_menu_overlay_tests PRIVATE /W4 /permissive- /utf-8)
    else()
        target_compile_options(vise_menu_overlay_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(
        NAME vise.offline.menu_overlay_unit
        COMMAND vise_menu_overlay_tests
    )

    target_link_libraries(vise_menu_overlay_tests PRIVATE vise_menu_pictures)
    target_link_libraries(vise_menu_ui_tests PRIVATE vise_menu_pictures)

    add_executable(vise_menu_picture_tests tests/native_pictures.cpp)
    target_include_directories(vise_menu_picture_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
    target_compile_definitions(vise_menu_picture_tests PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_link_libraries(vise_menu_picture_tests PRIVATE vise::sdk vise_menu_pictures)
    target_compile_features(vise_menu_picture_tests PRIVATE cxx_std_20)
    if(MSVC)
        target_compile_options(vise_menu_picture_tests PRIVATE /W4 /permissive- /utf-8 /bigobj)
    else()
        target_compile_options(vise_menu_picture_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME vise.offline.menu_pictures_unit COMMAND vise_menu_picture_tests)

    add_executable(vise_menu_render_preview
        tests/render_preview.cpp
        src/menu_i18n.cpp
        src/menu_ui.cpp
    )
    set_target_properties(vise_menu_render_preview PROPERTIES
        OUTPUT_NAME "render_preview"
    )
    target_compile_definitions(vise_menu_render_preview PRIVATE
        UNICODE
        _UNICODE
        WIN32_LEAN_AND_MEAN
        NOMINMAX
    )
    target_link_libraries(vise_menu_render_preview PRIVATE
        vise_menu_pictures
        vise::dx12_overlay
        vise_menu_dx11_backend
        d3d11
        dxgi
        ole32
        windowscodecs
    )
    target_compile_features(vise_menu_render_preview PRIVATE cxx_std_20)
    if(MSVC)
        target_compile_options(vise_menu_render_preview PRIVATE /W4 /permissive- /utf-8)
    else()
        target_compile_options(vise_menu_render_preview PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endif()
