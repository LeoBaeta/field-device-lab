include(GoogleTest)

add_executable(field-device-unit-tests
    unit/diagnostic_json_test.cpp
    unit/frame_codec_test.cpp
    unit/grid_monitor_test.cpp
    unit/quality_test.cpp
    unit/scenario_test.cpp
    unit/validation_test.cpp
    unit/voltage_sag_test.cpp
)

# Sanitizer builds are not hardened (cmake/ProjectOptions.cmake).
if(NOT FIELD_DEVICE_SANITIZERS)
    target_sources(field-device-unit-tests PRIVATE unit/hardening_test.cpp)
endif()

target_link_libraries(field-device-unit-tests
    PRIVATE
        field_device::core
        grid_monitor_app
        GTest::gtest_main
)

field_device_apply_warnings(field-device-unit-tests)

# Ask the binary for its test list when CTest runs, not right after linking: a
# cross-compiled or sanitized binary may not run on the build machine without help.
gtest_discover_tests(field-device-unit-tests DISCOVERY_MODE PRE_TEST)

# Process-level tests: run the real binary (docs/specs/v1-executable-contract.md).
set(grid_monitor_check "${CMAKE_CURRENT_SOURCE_DIR}/integration/run_grid_monitor.cmake")

add_test(
    NAME grid-monitor.phase-b-voltage-sag.matches-golden
    COMMAND "${CMAKE_COMMAND}"
        -DGRID_MONITOR=$<TARGET_FILE:grid-monitor>
        -DARGS=--scenario,phase-b-voltage-sag
        -DEXPECT_STATUS=zero
        -DEXPECT_EMPTY_STDERR=ON
        -DGOLDEN=${CMAKE_CURRENT_SOURCE_DIR}/integration/phase-b-voltage-sag.jsonl
        -P "${grid_monitor_check}"
)

add_test(
    NAME grid-monitor.no-arguments.prints-usage
    COMMAND "${CMAKE_COMMAND}"
        -DGRID_MONITOR=$<TARGET_FILE:grid-monitor>
        -DEXPECT_STATUS=nonzero
        "-DSTDERR_MATCH=usage: grid-monitor --scenario <name>"
        -P "${grid_monitor_check}"
)

add_test(
    NAME grid-monitor.unknown-scenario.is-named
    COMMAND "${CMAKE_COMMAND}"
        -DGRID_MONITOR=$<TARGET_FILE:grid-monitor>
        -DARGS=--scenario,phase-z-swell
        -DEXPECT_STATUS=nonzero
        "-DSTDERR_MATCH=unknown scenario 'phase-z-swell'"
        -P "${grid_monitor_check}"
)

# Determinism (docs/specs/v1-executable-contract.md): the output must not depend on the
# environment, the working directory, or anything the binary could read at run time.
add_test(
    NAME grid-monitor.phase-b-voltage-sag.ignores-environment
    COMMAND "${CMAKE_COMMAND}"
        -DGRID_MONITOR=$<TARGET_FILE:grid-monitor>
        -DARGS=--scenario,phase-b-voltage-sag
        -DEXPECT_STATUS=zero
        -DEXPECT_EMPTY_STDERR=ON
        -DGOLDEN=${CMAKE_CURRENT_SOURCE_DIR}/integration/phase-b-voltage-sag.jsonl
        -P "${grid_monitor_check}"
)
set_tests_properties(grid-monitor.phase-b-voltage-sag.ignores-environment
    PROPERTIES
        # A far time zone, a comma-decimal locale and a different working directory.
        ENVIRONMENT "TZ=Pacific/Kiritimati;LC_ALL=de_DE.UTF-8;LANG=de_DE.UTF-8"
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/integration"
)

# The symbol scan reads ELF import tables, so it runs where nm understands the binary.
if(CMAKE_NM AND CMAKE_EXECUTABLE_FORMAT STREQUAL "ELF")
    add_test(
        NAME grid-monitor.imports-no-nondeterministic-functions
        COMMAND "${CMAKE_COMMAND}"
            -DBINARY=$<TARGET_FILE:grid-monitor>
            -DNM=${CMAKE_NM}
            -P "${CMAKE_CURRENT_SOURCE_DIR}/integration/check_forbidden_symbols.cmake"
    )
endif()

add_subdirectory(fuzz)
