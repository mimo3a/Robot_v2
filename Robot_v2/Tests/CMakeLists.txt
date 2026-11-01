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

foreach(target fake_robot_hw harness_smoke)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /WX)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Werror)
    endif()
endforeach()

add_test(NAME harness_smoke COMMAND harness_smoke)
