include(GoogleTest)

add_executable(field-device-unit-tests
    unit/diagnostic_json_test.cpp
    unit/grid_monitor_test.cpp
    unit/quality_test.cpp
    unit/scenario_test.cpp
    unit/validation_test.cpp
    unit/voltage_sag_test.cpp
)

target_link_libraries(field-device-unit-tests
    PRIVATE
        field_device::core
        grid_monitor_app
        GTest::gtest_main
)

field_device_apply_warnings(field-device-unit-tests)

gtest_discover_tests(field-device-unit-tests)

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
