include(GoogleTest)

add_executable(field-device-unit-tests
    unit/diagnostic_json_test.cpp
    unit/grid_monitor_test.cpp
    unit/scenario_test.cpp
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
