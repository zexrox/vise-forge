cmake_minimum_required(VERSION 3.24)
project(vise_startup_tests LANGUAGES CXX)

add_executable(vise_startup_dispatcher_tests synthetic_host.cpp)
target_compile_features(vise_startup_dispatcher_tests PRIVATE cxx_std_20)

if(PROJECT_IS_TOP_LEVEL)
    # Public CI only needs the SDK's C ABI header, no external native inputs.
    enable_testing()
    target_include_directories(vise_startup_dispatcher_tests PRIVATE ../../sdk/include)
else()
    target_link_libraries(vise_startup_dispatcher_tests PRIVATE vise::sdk)
    target_compile_options(vise_startup_dispatcher_tests PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/W4>)
endif()

add_test(NAME vise.offline.startup_dispatcher COMMAND vise_startup_dispatcher_tests)
set_tests_properties(vise.offline.startup_dispatcher PROPERTIES TIMEOUT 15)
