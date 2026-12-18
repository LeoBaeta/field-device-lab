# Fuzzing of the frame decoder (docs/security/fuzzing.md).

add_executable(frame-decoder-seeds write_seeds.cpp)
target_link_libraries(frame-decoder-seeds PRIVATE field_device::core)
field_device_apply_warnings(frame-decoder-seeds)

# The fuzz target without a fuzzer: every build replays the seeds and the saved crashes.
add_executable(frame-decoder-replay frame_decoder_target.cpp replay.cpp)
target_link_libraries(frame-decoder-replay PRIVATE field_device::core)
field_device_apply_warnings(frame-decoder-replay)

set(seeds "${CMAKE_CURRENT_BINARY_DIR}/seeds")
add_test(NAME frame-decoder.writes-seeds COMMAND frame-decoder-seeds "${seeds}")
set_tests_properties(frame-decoder.writes-seeds PROPERTIES FIXTURES_SETUP frame_decoder_seeds)

add_test(
    NAME frame-decoder.replays-saved-inputs
    COMMAND frame-decoder-replay "${seeds}" "${CMAKE_CURRENT_SOURCE_DIR}/crashes"
)
set_tests_properties(frame-decoder.replays-saved-inputs
    PROPERTIES FIXTURES_REQUIRED frame_decoder_seeds
)

if(FIELD_DEVICE_FUZZING)
    add_executable(frame-decoder-fuzz frame_decoder_target.cpp)
    target_link_libraries(frame-decoder-fuzz PRIVATE field_device::core)
    target_link_options(frame-decoder-fuzz PRIVATE -fsanitize=fuzzer)
    field_device_apply_warnings(frame-decoder-fuzz)

    # Broken on purpose: shows that the fuzzer finds a bug. Only ever built here.
    add_executable(weak-decoder-fuzz weak_decoder.cpp)
    target_compile_features(weak-decoder-fuzz PRIVATE cxx_std_20)
    target_link_options(weak-decoder-fuzz PRIVATE -fsanitize=fuzzer)
    field_device_apply_warnings(weak-decoder-fuzz)
endif()
