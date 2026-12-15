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

set(ROBOT_CONTROL_TEST_ADAPTER
    "${CMAKE_CURRENT_SOURCE_DIR}/support/control_test_adapter.c"
    CACHE FILEPATH "Adapter to real control implementation (partial T015 capabilities)")
add_executable(control_stop_tests test_control_stop.c "${ROBOT_CONTROL_TEST_ADAPTER}"
    support/hardware_test_adapter.c ../Core/Src/robot_hardware.c ../Core/Src/robot_control.c)
target_include_directories(control_stop_tests PRIVATE support ../Core/Inc)
target_link_libraries(control_stop_tests PRIVATE fake_robot_hw)

add_executable(control_fault_tests test_control_faults.c "${ROBOT_CONTROL_TEST_ADAPTER}"
    support/hardware_test_adapter.c ../Core/Src/robot_hardware.c ../Core/Src/robot_control.c)
target_include_directories(control_fault_tests PRIVATE support ../Core/Inc)
target_link_libraries(control_fault_tests PRIVATE fake_robot_hw)

set(ROBOT_HARDWARE_TEST_ADAPTER
    "${CMAKE_CURRENT_SOURCE_DIR}/support/hardware_test_adapter.c"
    CACHE FILEPATH "Host peripheral adapter for the real hardware module")
add_executable(hw_brake_tests test_hw_brake.c "${ROBOT_HARDWARE_TEST_ADAPTER}"
    ../Core/Src/robot_hardware.c)
target_include_directories(hw_brake_tests PRIVATE support ../Core/Inc)
target_link_libraries(hw_brake_tests PRIVATE fake_robot_hw)

add_executable(g0_probe_tests test_g0_probe.c target/robot_g0_pair_probe.c
    support/hardware_test_adapter.c ../Core/Src/robot_hardware.c)
target_include_directories(g0_probe_tests PRIVATE support target ../Core/Inc)
target_compile_definitions(g0_probe_tests PRIVATE ROBOT_G0_PAIR_PROBE=1)
target_link_libraries(g0_probe_tests PRIVATE fake_robot_hw)

# Fault-injection test image (T023): real module, real G0 probe and real
# robot_hardware.c on the fake port. Both test macros are on, as in that image.
add_executable(fault_injection_tests test_fault_injection.c target/robot_fault_injection.c
    target/robot_g0_pair_probe.c support/hardware_test_adapter.c ../Core/Src/robot_hardware.c)
target_include_directories(fault_injection_tests PRIVATE support target ../Core/Inc)
target_compile_definitions(fault_injection_tests PRIVATE ROBOT_G0_PAIR_PROBE=1 ROBOT_FAULT_INJECT=1)
target_link_libraries(fault_injection_tests PRIVATE fake_robot_hw)

# Bench link frame format (T027 tests, T029 parser). The default adapter
# wraps the real parser in robot_link.c. The historical RED placeholder
# (support/link_test_adapter_missing.c) can still be selected with this
# cache variable to reproduce the test-first stage.
set(ROBOT_LINK_TEST_ADAPTER
    "${CMAKE_CURRENT_SOURCE_DIR}/support/link_test_adapter.c"
    CACHE FILEPATH "Adapter to the real link parser")
add_executable(link_framing_tests test_link_framing.c "${ROBOT_LINK_TEST_ADAPTER}"
    ../Core/Src/robot_link.c)
target_include_directories(link_framing_tests PRIVATE support ../Core/Inc)

# Bench link byte queues (T028): the real portable robot_link.c, no fake.
add_executable(link_buffer_tests test_link_buffers.c ../Core/Src/robot_link.c)
target_include_directories(link_buffer_tests PRIVATE ../Core/Inc)

foreach(target fake_robot_hw harness_smoke encoder_tests control_stop_tests control_fault_tests hw_brake_tests g0_probe_tests
               fault_injection_tests link_framing_tests link_buffer_tests)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /WX)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Werror)
    endif()
endforeach()

foreach(case boot_disabled reject_before_ready stop_before_move stop_from_drive
             repeated_stop persistent_brake fresh_move_exits_brake invalid_preserves_state
             fatal_wins stop_wins expiry_wins invalid_stop_does_not_mask_move
             pre_ready_stop readiness_preserves_brake snapshot_copy stop_hw_failure
             latched_fault_rejected)
    add_test(NAME control_${case} COMMAND control_stop_tests ${case})
    set_tests_properties(control_${case} PROPERTIES LABELS "control_stop")
endforeach()

foreach(case move_lease_expires brake_survives_expiry brake_survives_link_loss
             link_loss_from_drive tick_wrap_lease fault_check_on_tick
             control_reinit_clears_state
             wdg_refresh_no_fault wdg_no_refresh_after_fatal wdg_refresh_in_brake)
    add_test(NAME control_fault_${case} COMMAND control_fault_tests ${case})
    set_tests_properties(control_fault_${case} PROPERTIES LABELS "control_fault")
endforeach()

add_test(NAME harness_smoke COMMAND harness_smoke)

foreach(case unarmed sequence abort timeout tick_wrap fault)
    add_test(NAME g0_probe_${case} COMMAND g0_probe_tests ${case})
    set_tests_properties(g0_probe_${case} PROPERTIES LABELS "g0_probe")
endforeach()

foreach(case unarmed_feeds_every_cycle bad_scenario_fails_safe healthy_disabled
             healthy_needs_disabled hang_needs_drive task_freeze irq_off missing_refresh
             detected_fatal staging_fault_marks_origin)
    add_test(NAME fault_inject_${case} COMMAND fault_injection_tests ${case})
    set_tests_properties(fault_inject_${case} PROPERTIES LABELS "fault_inject")
endforeach()

foreach(case pending_is_not_applied trace_oracle_boundaries brake_entry brake_exit
             direction_reverse fatal_before_enable fatal_between_commits pair_stage_skew
             disabled_inhibit_first invalid_pair_unchanged repeated_brake_no_inhibit
             commit_failure_disabled config_failure_disabled mixed_and_full_scale
             invalid_flags_unchanged stage_boundary_ok stage_overrun_disabled
             preempted_stage_aborts timing_source_failure stage_clock_wrap
             fatal_ignores_bad_timing diag_init_uif_left diag_uif_right
             diag_before_commit diag_after_commit delayed_uif_ready missing_uif_deadline
             shared_uif_budget fault_during_uif_wait stalled_uif_clock)
    add_test(NAME hw_${case} COMMAND hw_brake_tests ${case})
    set_tests_properties(hw_${case} PROPERTIES LABELS "hw_brake")
endforeach()

foreach(case boot_zero signed_wheels wrap16 wrap32 half_range position_limits
             gap_continuity stale_boundary tick_wrap capture_failure unverified rate_and_zero
             config_and_capture_age)
    add_test(NAME encoder_${case} COMMAND encoder_tests ${case})
    set_tests_properties(encoder_${case} PROPERTIES LABELS "encoder")
endforeach()

foreach(case crc_check_value valid_commands line_endings crc_errors exact_spaces
             uint64_bounds percent_bounds id_format fields_and_names non_ascii_bytes
             fragmentation line_length interbyte_gap)
    add_test(NAME link_${case} COMMAND link_framing_tests ${case})
    set_tests_properties(link_${case} PROPERTIES LABELS "link_framing")
endforeach()

foreach(case rx_order rx_full rx_goes_round rx_counter_wrap
             tx_frame_in_order tx_all_or_nothing tx_bad_length tx_goes_round
             boot_id_text)
    add_test(NAME link_buffer_${case} COMMAND link_buffer_tests ${case})
    set_tests_properties(link_buffer_${case} PROPERTIES LABELS "link_buffer")
endforeach()
