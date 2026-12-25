# Process-level check of grid-monitor, run with `cmake -P`.
#
# Required: GRID_MONITOR (binary path), EXPECT_STATUS ("zero" or "nonzero").
# Optional: ARGS (;-list), GOLDEN (expected stdout file), STDERR_MATCH (regex),
#           EXPECT_EMPTY_STDERR (ON/OFF), EMULATOR (;-list, the command that runs a binary
#           built for another processor).

if(NOT DEFINED GRID_MONITOR OR NOT DEFINED EXPECT_STATUS)
    message(FATAL_ERROR "GRID_MONITOR and EXPECT_STATUS are required")
endif()

string(REPLACE "," ";" arguments "${ARGS}")

execute_process(
    COMMAND ${EMULATOR} "${GRID_MONITOR}" ${arguments}
    RESULT_VARIABLE status
    OUTPUT_VARIABLE stdout
    ERROR_VARIABLE stderr
)

if(EXPECT_STATUS STREQUAL "zero" AND NOT status EQUAL 0)
    message(FATAL_ERROR "expected exit status 0, got ${status}\nstderr:\n${stderr}")
endif()
if(EXPECT_STATUS STREQUAL "nonzero" AND status EQUAL 0)
    message(FATAL_ERROR "expected a non-zero exit status, got 0")
endif()

if(DEFINED GOLDEN)
    file(READ "${GOLDEN}" expected)
    if(NOT stdout STREQUAL expected)
        message(FATAL_ERROR "stdout differs from ${GOLDEN}\n--- got:\n${stdout}")
    endif()
endif()

if(EXPECT_EMPTY_STDERR AND NOT stderr STREQUAL "")
    message(FATAL_ERROR "expected empty stderr, got:\n${stderr}")
endif()

if(DEFINED STDERR_MATCH AND NOT stderr MATCHES "${STDERR_MATCH}")
    message(FATAL_ERROR "stderr does not match '${STDERR_MATCH}':\n${stderr}")
endif()
