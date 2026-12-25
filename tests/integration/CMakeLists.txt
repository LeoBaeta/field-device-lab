# Process-level tests: run the real binary (docs/specs/v1-executable-contract.md).
# They need no test framework, so a cross build runs them too, through its emulator.
set(grid_monitor_check "${CMAKE_CURRENT_SOURCE_DIR}/run_grid_monitor.cmake")

add_test(
    NAME grid-monitor.phase-b-voltage-sag.matches-golden
    COMMAND "${CMAKE_COMMAND}"
        -DGRID_MONITOR=$<TARGET_FILE:grid-monitor>
        "-DEMULATOR=${CMAKE_CROSSCOMPILING_EMULATOR}"
        -DARGS=--scenario,phase-b-voltage-sag
        -DEXPECT_STATUS=zero
        -DEXPECT_EMPTY_STDERR=ON
        -DGOLDEN=${CMAKE_CURRENT_SOURCE_DIR}/phase-b-voltage-sag.jsonl
        -P "${grid_monitor_check}"
)

add_test(
    NAME grid-monitor.no-arguments.prints-usage
    COMMAND "${CMAKE_COMMAND}"
        -DGRID_MONITOR=$<TARGET_FILE:grid-monitor>
        "-DEMULATOR=${CMAKE_CROSSCOMPILING_EMULATOR}"
        -DEXPECT_STATUS=nonzero
        "-DSTDERR_MATCH=usage: grid-monitor --scenario <name>"
        -P "${grid_monitor_check}"
)

add_test(
    NAME grid-monitor.unknown-scenario.is-named
    COMMAND "${CMAKE_COMMAND}"
        -DGRID_MONITOR=$<TARGET_FILE:grid-monitor>
        "-DEMULATOR=${CMAKE_CROSSCOMPILING_EMULATOR}"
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
        "-DEMULATOR=${CMAKE_CROSSCOMPILING_EMULATOR}"
        -DARGS=--scenario,phase-b-voltage-sag
        -DEXPECT_STATUS=zero
        -DEXPECT_EMPTY_STDERR=ON
        -DGOLDEN=${CMAKE_CURRENT_SOURCE_DIR}/phase-b-voltage-sag.jsonl
        -P "${grid_monitor_check}"
)
set_tests_properties(grid-monitor.phase-b-voltage-sag.ignores-environment
    PROPERTIES
        # A far time zone, a comma-decimal locale and a different working directory.
        ENVIRONMENT "TZ=Pacific/Kiritimati;LC_ALL=de_DE.UTF-8;LANG=de_DE.UTF-8"
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)

# The symbol scan reads ELF import tables, so it runs where nm understands the binary.
if(CMAKE_NM AND CMAKE_EXECUTABLE_FORMAT STREQUAL "ELF")
    add_test(
        NAME grid-monitor.imports-no-nondeterministic-functions
        COMMAND "${CMAKE_COMMAND}"
            -DBINARY=$<TARGET_FILE:grid-monitor>
            -DNM=${CMAKE_NM}
            -P "${CMAKE_CURRENT_SOURCE_DIR}/check_forbidden_symbols.cmake"
    )
endif()
