cmake_minimum_required(VERSION 3.25)

project(field_device_lab LANGUAGES CXX)

include(cmake/ProjectOptions.cmake)
include(CTest)

find_package(nlohmann_json 3.12.0 CONFIG REQUIRED)

# The checks that run the finished program. On their own (with BUILD_TESTING off) they suit a
# cross build, which does not build the host tests (ADR 0007).
option(FIELD_DEVICE_PROCESS_TESTS "Test the finished grid-monitor program" "${BUILD_TESTING}")

if(BUILD_TESTING)
    find_package(GTest 1.17.0 CONFIG REQUIRED)
endif()

add_library(field_device_core
    src/frame_codec.cpp
    src/measurement.cpp
    src/scenario.cpp
    src/validation.cpp
    src/voltage_sag.cpp
)

add_library(field_device::core ALIAS field_device_core)

target_compile_features(field_device_core
    PUBLIC
        cxx_std_20
)

target_include_directories(field_device_core
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
)

field_device_apply_warnings(field_device_core)

# Application layer: serialization and process boundary. Kept out of the core
# (ADR 0006); a library only so unit tests can link it.
add_library(grid_monitor_app STATIC
    app/diagnostic_json.cpp
    app/grid_monitor.cpp
)

target_include_directories(grid_monitor_app
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/app>
)

target_link_libraries(grid_monitor_app
    PUBLIC
        field_device::core
    PRIVATE
        nlohmann_json::nlohmann_json
)

field_device_apply_warnings(grid_monitor_app)

add_executable(grid-monitor
    app/grid_monitor_main.cpp
)

target_link_libraries(grid-monitor
    PRIVATE
        grid_monitor_app
)

field_device_apply_warnings(grid-monitor)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()

if(FIELD_DEVICE_PROCESS_TESTS)
    enable_testing()
    add_subdirectory(tests/integration)
endif()
