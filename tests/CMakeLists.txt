include(GoogleTest)

add_executable(field-device-unit-tests
    unit/scenario_test.cpp
    unit/voltage_sag_test.cpp
)

target_link_libraries(field-device-unit-tests
    PRIVATE
        field_device::core
        GTest::gtest_main
)

field_device_apply_warnings(field-device-unit-tests)

gtest_discover_tests(field-device-unit-tests)
