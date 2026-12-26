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

# Bench link service (T033): text in -> parser -> session -> control -> text out.
# The UART board functions are replaced by support/fake_link_board.c.
add_executable(link_service_tests test_link_service.c support/fake_link_board.c
    "${ROBOT_CONTROL_TEST_ADAPTER}" support/hardware_test_adapter.c
    ../Core/Src/robot_hardware.c ../Core/Src/robot_control.c ../Core/Src/robot_link.c
    ../Core/Src/robot_session.c ../Core/Src/robot_link_service.c ../Core/Src/robot_line.c
    ../Core/Src/robot_telemetry.c ../Core/Src/robot_encoder.c)
target_include_directories(link_service_tests PRIVATE support ../Core/Inc)
target_link_libraries(link_service_tests PRIVATE fake_robot_hw)

# Telemetry (tests T036, code T037).
add_executable(telemetry_tests test_telemetry.c support/fake_link_board.c
    ../Core/Src/robot_telemetry.c ../Core/Src/robot_line.c
    "${ROBOT_CONTROL_TEST_ADAPTER}" support/hardware_test_adapter.c
    ../Core/Src/robot_hardware.c ../Core/Src/robot_control.c ../Core/Src/robot_link.c
    ../Core/Src/robot_session.c ../Core/Src/robot_link_service.c ../Core/Src/robot_encoder.c)
target_include_directories(telemetry_tests PRIVATE support ../Core/Inc)
target_link_libraries(telemetry_tests PRIVATE fake_robot_hw)

# Link simulator (T034): real link code on the PC for the bench tool tests.
add_executable(link_sim link_sim.c support/fake_link_board.c
    "${ROBOT_CONTROL_TEST_ADAPTER}" support/hardware_test_adapter.c
    ../Core/Src/robot_hardware.c ../Core/Src/robot_control.c ../Core/Src/robot_link.c
    ../Core/Src/robot_session.c ../Core/Src/robot_link_service.c ../Core/Src/robot_line.c
    ../Core/Src/robot_telemetry.c ../Core/Src/robot_encoder.c)
target_include_directories(link_sim PRIVATE support ../Core/Inc)
target_link_libraries(link_sim PRIVATE fake_robot_hw)

# Driving outputs: percent -> direction and duty (T032).
add_executable(hw_drive_tests test_hw_drive.c "${ROBOT_HARDWARE_TEST_ADAPTER}"
    ../Core/Src/robot_hardware.c)
target_include_directories(hw_drive_tests PRIVATE support ../Core/Inc)
target_link_libraries(hw_drive_tests PRIVATE fake_robot_hw)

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

# Load measurement test image (T043): real module, pretend clock and memory.
add_executable(load_measure_tests test_load_measure.c target/robot_load_measure.c)
target_include_directories(load_measure_tests PRIVATE target ../Core/Inc)
target_compile_definitions(load_measure_tests PRIVATE ROBOT_LOAD_MEASURE=1)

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

# Bench link sessions, tickets and MOVE/STOP effects (T031 tests, T030 code).
# The default adapter calls the real code in robot_session.c and
# robot_control.c. The historical RED placeholder
# (support/session_test_adapter_missing.c) can still be selected with this
# cache variable to reproduce the test-first stage.
set(ROBOT_SESSION_TEST_ADAPTER
    "${CMAKE_CURRENT_SOURCE_DIR}/support/session_test_adapter.c"
    CACHE FILEPATH "Adapter to the real session code")
foreach(target link_session_tests control_move_tests)
    if(target STREQUAL "link_session_tests")
        set(test_source test_link_sessions.c)
    else()
        set(test_source test_control_move.c)
    endif()
    add_executable(${target} ${test_source} support/session_test_steps.c
        "${ROBOT_SESSION_TEST_ADAPTER}" "${ROBOT_CONTROL_TEST_ADAPTER}"
        support/hardware_test_adapter.c ../Core/Src/robot_hardware.c
        ../Core/Src/robot_control.c ../Core/Src/robot_link.c
        ../Core/Src/robot_session.c)
    target_include_directories(${target} PRIVATE support ../Core/Inc)
    target_link_libraries(${target} PRIVATE fake_robot_hw)
endforeach()

foreach(target fake_robot_hw harness_smoke encoder_tests control_stop_tests control_fault_tests hw_brake_tests hw_drive_tests link_service_tests link_sim telemetry_tests g0_probe_tests
               fault_injection_tests load_measure_tests link_framing_tests link_buffer_tests
               link_session_tests control_move_tests)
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

foreach(case healthy_run_passes work_time_limit counter_wrap sample_gap_limit
             telemetry_gap_limit link_losses bad_lines memory_limits unknown_tasks problem_is_kept)
    add_test(NAME load_measure_${case} COMMAND load_measure_tests ${case})
    set_tests_properties(load_measure_${case} PROPERTIES LABELS "load_measure")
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

foreach(case signs_are_independent zero_wheel_is_off every_percent_maps_to_counts
             full_scale_is_whole_period short_period_refused period_too_long_refused
             same_direction_keeps_enable duty_change_commit_failure
             duty_change_fatal_fault mixed_change_uses_safe_order
             start_from_off_uses_safe_order one_wheel_turns_round
             same_pair_no_pulse drive_to_off)
    add_test(NAME drive_${case} COMMAND hw_drive_tests ${case})
    set_tests_properties(drive_${case} PROPERTIES LABELS "hw_drive")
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

foreach(case handshake rng_failure_keeps_link_closed open_needs_boot_and_peer
             open_ticket_used_once open_ticket_lifetime new_offer_replaces_old
             new_session_ends_old old_boot_refused move_needs_open_session
             repeated_move_refused delayed_move_refused
             stop_refuses_older_move sequence_goes_up refused_move_changes_nothing
             only_accepted_move_extends_lease lease_end_closes_session
             stop_overflow_ends_drive new_session_stops_drive
             new_session_keeps_brake link_loss_needs_new_session
             frame_split_across_cycles)
    add_test(NAME session_${case} COMMAND link_session_tests ${case})
    set_tests_properties(session_${case} PROPERTIES LABELS "link_session")
endforeach()

foreach(case full_range_pairs both_zero_disables lease_starts_at_commit
             out_of_range_refused_whole hardware_failure_no_ack fatal_before_commit
             fatal_while_queued stop_brakes stop_needs_new_sequence
             stop_wins_in_same_cycle
             bad_stop_does_not_block_move
             stop_taken_when_queue_full only_fresh_move_leaves_brake)
    add_test(NAME move_${case} COMMAND control_move_tests ${case})
    set_tests_properties(move_${case} PROPERTIES LABELS "control_move")
endforeach()

foreach(case hello_gets_offer open_move_stop bad_crc_ignored frame_over_two_cycles
             uart_error_ends_drive rx_overflow_ends_drive old_errors_ignored
             lease_runs_out closed_without_boot_id full_tx_counts_dropped_reply
             fifth_frame_refused largest_numbers_in_text
             telemetry_every_100ms telemetry_without_session no_telemetry_without_boot_id
             ack_goes_before_telemetry telemetry_waits_for_room hello_flood_keeps_budget
             offer_keeps_room_for_telemetry normal_traffic_budget ack_not_limited
             frame_ends_during_cycle frame_ends_during_cycle_at_clock_wrap
             old_stop_still_refused)
    add_test(NAME service_${case} COMMAND link_service_tests ${case})
    set_tests_properties(service_${case} PROPERTIES LABELS "link_service")
endforeach()

foreach(case state_line_fields encoder_lines_independent lines_have_crc
             snapshot_id_groups_lines largest_set_fits int64_extremes no_boot_id_no_lines
             ack_fits_bound take_copies_values snapshot_is_a_copy closed_session_is_zero
             command_age_after_move stale_sample_shows_real_age brake_is_not_standstill
             command_age_from_tick_zero counters_copied line_too_long_gives_zero)
    add_test(NAME telemetry_${case} COMMAND telemetry_tests ${case})
    set_tests_properties(telemetry_${case} PROPERTIES LABELS "telemetry")
endforeach()

# Bench tool tests (T034), in Python. They also talk to link_sim.
find_package(Python3 COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
    add_test(NAME bench_tool_tests
             COMMAND "${Python3_EXECUTABLE}" -I
                     "${CMAKE_CURRENT_SOURCE_DIR}/../Tools/test_motor_bench.py")
    set_tests_properties(bench_tool_tests PROPERTIES
        LABELS "bench_tool"
        ENVIRONMENT "ROBOT_LINK_SIM=$<TARGET_FILE:link_sim>")

    # Reading the results of the Measure image (T046).
    add_test(NAME read_load_measure_tests
             COMMAND "${Python3_EXECUTABLE}" -I
                     "${CMAKE_CURRENT_SOURCE_DIR}/../Tools/test_read_load_measure.py")
    set_tests_properties(read_load_measure_tests PROPERTIES LABELS "bench_tool")
endif()
