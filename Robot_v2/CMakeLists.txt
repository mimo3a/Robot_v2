cmake_minimum_required(VERSION 3.22)

#
# This file is generated only once,
# and is not re-generated if converter is called multiple times.
#
# User is free to modify the file as much as necessary
#

# Setup compiler settings
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)


# Define the build type
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Debug")
endif()

# Set the project name
set(CMAKE_PROJECT_NAME Robot_v2)

# Enable compile command to ease indexing with e.g. clangd
set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)

# Core project settings
project(${CMAKE_PROJECT_NAME})
message("Build type: " ${CMAKE_BUILD_TYPE})

# Enable CMake support for ASM and C languages
enable_language(C ASM)

# Create an executable object type
add_executable(${CMAKE_PROJECT_NAME})

# Add STM32CubeMX generated sources
add_subdirectory(cmake/stm32cubemx)

# Link directories setup
target_link_directories(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined library search paths
)

# Add sources to executable
target_sources(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user sources here
)

# Add include paths
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined include paths
)

# Add project symbols (macros)
target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined symbols
)

# Remove wrong libob.a library dependency when using cpp files
list(REMOVE_ITEM CMAKE_C_IMPLICIT_LINK_LIBRARIES ob)

# Add linked libraries
target_link_libraries(${CMAKE_PROJECT_NAME}
    stm32cubemx

    # Add user defined libraries
)

# ---- Robot V2 part. Add new .c files to ROBOT_SOURCES. ----

# Which firmware image to build. The presets in CMakePresets.json set it.
#   normal: the robot firmware, no test code.
#   g0:     timing probe for the logic analyzer.
#   fi:     fault injection (it also needs the timing probe).
set(ROBOT_PROFILE "normal" CACHE STRING "Firmware image: normal, g0, fi or lm")
if(NOT ROBOT_PROFILE MATCHES "^(normal|g0|fi|lm)$")
    message(FATAL_ERROR "ROBOT_PROFILE must be normal, g0, fi or lm")
endif()

set(ROBOT_SOURCES
    Core/Src/freertos_debug.c
    Core/Src/robot_control.c
    Core/Src/robot_encoder.c
    Core/Src/robot_hardware.c
    Core/Src/robot_hw_stm32.c
    Core/Src/robot_line.c
    Core/Src/robot_link.c
    Core/Src/robot_link_service.c
    Core/Src/robot_link_stm32.c
    Core/Src/robot_session.c
    Core/Src/robot_telemetry.c
)

set(ROBOT_PROBE_FLAG 0)
set(ROBOT_FAULT_FLAG 0)
set(ROBOT_MEASURE_FLAG 0)
if(ROBOT_PROFILE MATCHES "^(g0|fi)$")
    set(ROBOT_PROBE_FLAG 1)
    list(APPEND ROBOT_SOURCES Tests/target/robot_g0_pair_probe.c)
endif()
if(ROBOT_PROFILE STREQUAL "fi")
    set(ROBOT_FAULT_FLAG 1)
    list(APPEND ROBOT_SOURCES
        Tests/target/robot_fault_injection.c
        Tests/target/robot_fault_injection_stm32.c
    )
endif()
# Load measurement (T043): the normal firmware plus counters for time and memory.
if(ROBOT_PROFILE STREQUAL "lm")
    set(ROBOT_MEASURE_FLAG 1)
    list(APPEND ROBOT_SOURCES
        Tests/target/robot_load_measure.c
        Tests/target/robot_load_measure_stm32.c
    )
endif()

target_sources(${CMAKE_PROJECT_NAME} PRIVATE ${ROBOT_SOURCES})
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE Tests/target)
target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE
    ROBOT_G0_PAIR_PROBE=${ROBOT_PROBE_FLAG}
    ROBOT_FAULT_INJECT=${ROBOT_FAULT_FLAG}
    ROBOT_LOAD_MEASURE=${ROBOT_MEASURE_FLAG}
)

# Our own code gets more warnings than the ST libraries.
set_source_files_properties(${ROBOT_SOURCES} Core/Src/main.c
    PROPERTIES COMPILE_OPTIONS "-Wextra")

# Write one .su file per source: how many stack bytes each function needs.
target_compile_options(${CMAKE_PROJECT_NAME} PRIVATE -fstack-usage)

# Keep the symbol from freertos_debug.c: only the debugger uses it.
target_link_options(${CMAKE_PROJECT_NAME} PRIVATE -Wl,--undefined=uxTopUsedPriority)

# Files for flashing without a debugger.
add_custom_command(TARGET ${CMAKE_PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:${CMAKE_PROJECT_NAME}> ${CMAKE_PROJECT_NAME}.bin
    COMMAND ${CMAKE_OBJCOPY} -O ihex $<TARGET_FILE:${CMAKE_PROJECT_NAME}> ${CMAKE_PROJECT_NAME}.hex
)
