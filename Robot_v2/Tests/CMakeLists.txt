cmake_minimum_required(VERSION 3.20)
project(robot_host_tests LANGUAGES C)

if(CMAKE_CROSSCOMPILING)
    message(FATAL_ERROR "Host tests require a native compiler, not the STM32 toolchain.")
endif()

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

enable_testing()
add_library(fake_robot_hw STATIC support/fake_robot_hw.c)
target_include_directories(fake_robot_hw PUBLIC support)
add_executable(harness_smoke test_harness_smoke.c)
target_link_libraries(harness_smoke PRIVATE fake_robot_hw)

# The adapter observes the real portable production module, not a fake algorithm.
set(ROBOT_ENCODER_TEST_ADAPTER
    "${CMAKE_CURRENT_SOURCE_DIR}/support/encoder_test_adapter.c"
    CACHE FILEPATH "Encoder implementation adapter source for the host tests")
add_executable(encoder_tests test_encoder.c "${ROBOT_ENCODER_TEST_ADAPTER}"
    ../Core/Src/robot_encoder.c)
target_include_directories(encoder_tests PRIVATE support ../Core/Inc)

foreach(target fake_robot_hw harness_smoke encoder_tests)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /WX)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Werror)
    endif()
endforeach()

add_test(NAME harness_smoke COMMAND harness_smoke)

foreach(case boot_zero signed_wheels wrap16 wrap32 half_range position_limits
             gap_continuity stale_boundary tick_wrap capture_failure unverified rate_and_zero
             config_and_capture_age)
    add_test(NAME encoder_${case} COMMAND encoder_tests ${case})
    set_tests_properties(encoder_${case} PROPERTIES LABELS "encoder")
endforeach()
