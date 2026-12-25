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

add_subdirectory(fuzz)
