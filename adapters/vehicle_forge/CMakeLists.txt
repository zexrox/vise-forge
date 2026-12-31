# Windows runner mod, only when all three runtime targets and the two
# operator-supplied title profiles are present. No library is downloaded.
set(pin_dir "${CMAKE_CURRENT_BINARY_DIR}/generated/$<CONFIG>")
set(pin_header "${pin_dir}/vehicle_forge_pins.hpp")
set(title_profile "${VISE_PROFILE_INPUT}/1.0.2.1.json")
set(native_profile "${VISE_PROFILE_INPUT}/natives.1.0.2.1.json")

add_custom_command(
    OUTPUT "${pin_header}"
    COMMAND "${CMAKE_COMMAND}"
        "-DHEADER=${pin_header}"
        "-DCORE=$<TARGET_FILE:vise_core_dll>"
        "-DMENU=$<TARGET_FILE:vise_menu_asi>"
        "-DVFS=$<TARGET_FILE:vise_vfs_asi>"
        "-DTITLE=${title_profile}" "-DNATIVES=${native_profile}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/pins.cmake"
    DEPENDS vise_core_dll vise_menu_asi vise_vfs_asi
        "${title_profile}" "${native_profile}" "${CMAKE_CURRENT_SOURCE_DIR}/pins.cmake"
    COMMENT "Verify inputs and bind VehicleForge.dll to this exact private runtime"
    VERBATIM)

add_library(vise_adapter_vehicle_forge SHARED vehicle_forge.cpp "${pin_header}")
set_target_properties(vise_adapter_vehicle_forge PROPERTIES PREFIX "" OUTPUT_NAME "VehicleForge")
vise_attach_win32_version(vise_adapter_vehicle_forge DESCRIPTION "Vehicle Forge native runner mod")
target_compile_definitions(vise_adapter_vehicle_forge PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
target_include_directories(vise_adapter_vehicle_forge PRIVATE "${pin_dir}")
target_compile_features(vise_adapter_vehicle_forge PRIVATE cxx_std_20)
target_link_libraries(vise_adapter_vehicle_forge PRIVATE bcrypt)
if(VISE_FORGE_ENGINE_SOURCE)
    target_compile_definitions(vise_adapter_vehicle_forge PRIVATE VISE_FORGE_ADAPTER_ENGINE=1)
endif()
if(MSVC)
    target_compile_options(vise_adapter_vehicle_forge PRIVATE /W4 /WX /permissive- /utf-8)
else()
    target_compile_options(vise_adapter_vehicle_forge PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(BUILD_TESTING)
    add_executable(vise_adapter_session_tests session_tests.cpp)
    target_compile_definitions(vise_adapter_session_tests PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_compile_features(vise_adapter_session_tests PRIVATE cxx_std_20)
    target_link_libraries(vise_adapter_session_tests PRIVATE bcrypt)
    if(MSVC)
        target_compile_options(vise_adapter_session_tests PRIVATE /W4 /WX /permissive- /utf-8)
    else()
        target_compile_options(vise_adapter_session_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME vise_adapter_session_tests COMMAND vise_adapter_session_tests)
endif()
