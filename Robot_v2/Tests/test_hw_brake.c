#include "hardware_test_adapter.h"

#include <stdio.h>
#include <string.h>

#define CHECK(c) do { if (!(c)) { \
    fprintf(stderr, "line %d: %s\n", __LINE__, #c); return 1; \
} } while (0)

static uint8_t wheel_mask(unsigned wheel)
{
    return wheel == ROBOT_WHEEL_LEFT ? 12U : 3U; /* PD2/3 vs PD0/1. */
}

/* Trace oracle only: checks observations, never generates motor behavior. */
static bool safe_trace(const HardwareTestRig *r)
{
    FakeRobotHw previous = r->initial_outputs;
    bool fatal = false;
    uint32_t i;
    if (r->trace_overflow || r->trace_count > HARDWARE_TEST_TRACE_CAPACITY) return false;
    for (i = 0; i < r->trace_count; ++i) {
        const HardwareTestEvent *e = &r->trace[i];
        unsigned w;
        if ((unsigned)e->wheel >= ROBOT_WHEEL_COUNT) return false;
        if (e->kind == HW_TEST_FATAL) fatal = true;
        if (fatal && e->outputs.en_mask != 0U) return false;
        if ((e->kind == HW_TEST_WRITE || e->kind == HW_TEST_SAFE_COMMIT
             || e->kind == HW_TEST_DRIVE_COMMIT)
            && (previous.en_mask & wheel_mask(e->wheel)) != 0U) return false;
        for (w = 0; w < ROBOT_WHEEL_COUNT; ++w) {
            uint32_t a = e->outputs.pwm_applied[w][0];
            uint32_t b = e->outputs.pwm_applied[w][1];
            if (a != 0U && b != 0U) return false;
            if (e->kind == HW_TEST_ENABLE && w == (unsigned)e->wheel) {
                if ((e->outputs.en_mask & wheel_mask(w)) != wheel_mask(w)) return false;
                if (a != e->outputs.pwm_pending[w][0]
                    || b != e->outputs.pwm_pending[w][1]) return false;
            }
        }
        previous = e->outputs;
    }
    return true;
}

static int find_event(const HardwareTestRig *r, HardwareTestEventKind kind, unsigned wheel)
{
    uint32_t i;
    for (i = 0; i < r->trace_count; ++i) {
        if (r->trace[i].kind == kind && (unsigned)r->trace[i].wheel == wheel) return (int)i;
    }
    return -1;
}

static bool stage_skew_ok(const HardwareTestRig *r, HardwareTestEventKind kind)
{
    int l = find_event(r, kind, ROBOT_WHEEL_LEFT);
    int right = find_event(r, kind, ROBOT_WHEEL_RIGHT);
    uint32_t lt, rt, d;
    if (l < 0 || right < 0) return false;
    lt = r->trace[l].time_us; rt = r->trace[right].time_us;
    d = lt - rt;
    /* Both timestamps belong to one bounded stage, possibly across uint32 wrap. */
    return d <= ROBOT_HW_MAX_PAIR_SKEW_US || rt - lt <= ROBOT_HW_MAX_PAIR_SKEW_US;
}

static RobotActuatorPair request(RobotMotorMode mode)
{
    RobotActuatorPair p = {0};
    unsigned w;
    for (w = 0; w < ROBOT_WHEEL_COUNT; ++w) {
        p.wheel[w].mode = mode;
        p.wheel[w].enable_requested = mode != ROBOT_MOTOR_DISABLED;
        p.wheel[w].brake_requested = mode == ROBOT_MOTOR_BRAKE;
        p.wheel[w].demand_percent = mode == ROBOT_MOTOR_FORWARD ? 30
                                      : mode == ROBOT_MOTOR_REVERSE ? -30 : 0;
    }
    return p;
}

static int pending_is_not_applied(void)
{
    FakeRobotHw hw;
    fake_robot_hw_reset(&hw);
    hw.pwm_applied[0][0] = 30U;
    hw.pwm_pending[0][0] = 0U;
    CHECK(hw.pwm_applied[0][0] == 30U); /* CCR write alone does not stop output. */
    fake_robot_hw_commit_pwm(&hw);
    CHECK(hw.pwm_applied[0][0] == 0U);
    return 0;
}

static int trace_oracle_boundaries(void)
{
    HardwareTestRig r = {0};
    r.trace_count = 2U;
    r.trace[0].kind = r.trace[1].kind = HW_TEST_SAFE_COMMIT;
    r.trace[0].wheel = ROBOT_WHEEL_LEFT;
    r.trace[1].wheel = ROBOT_WHEEL_RIGHT;
    r.trace[0].time_us = UINT32_MAX - 499U;
    r.trace[1].time_us = 500U; /* Exactly 1000us across wrap. */
    CHECK(stage_skew_ok(&r, HW_TEST_SAFE_COMMIT));
    r.trace[1].time_us = 501U;
    CHECK(!stage_skew_ok(&r, HW_TEST_SAFE_COMMIT));
    CHECK(safe_trace(&r));
    r.initial_outputs.en_mask = 12U;
    CHECK(!safe_trace(&r)); /* Commit before inhibit. */
    r.initial_outputs.en_mask = 0U;
    r.trace[0].outputs.pwm_applied[0][0] = 30U;
    r.trace[0].outputs.pwm_applied[0][1] = 30U;
    CHECK(!safe_trace(&r)); /* Opposing outputs. */
    r.trace[0].outputs.pwm_applied[0][1] = 0U;
    r.trace[0].kind = HW_TEST_ENABLE;
    r.trace[0].outputs.en_mask = 12U;
    CHECK(!safe_trace(&r)); /* Pending low but applied PWM still nonzero. */
    r.trace[0].kind = HW_TEST_FATAL;
    CHECK(!safe_trace(&r)); /* Fatal must inhibit immediately. */
    r.trace_overflow = true;
    CHECK(!safe_trace(&r));
    return 0;
}

static int brake_entry(void)
{
    HardwareTestRig r;
    RobotActuatorPair p = request(ROBOT_MOTOR_BRAKE);
    unsigned w;
    hardware_test_init(&r);
    hardware_test_seed(&r, ROBOT_MOTOR_FORWARD);
    CHECK(hardware_test_apply(&r, &p) == ROBOT_HW_OK);
    CHECK(safe_trace(&r) && r.hw.en_mask == 15U);
    for (w = 0; w < ROBOT_WHEEL_COUNT; ++w) {
        int inhibit = find_event(&r, HW_TEST_INHIBIT, w);
        int commit = find_event(&r, HW_TEST_SAFE_COMMIT, w);
        int enable = find_event(&r, HW_TEST_ENABLE, w);
        CHECK(inhibit >= 0 && commit > inhibit && enable > commit);
        CHECK(r.trace[commit].outputs.pwm_applied[w][0] == 0U);
        CHECK(r.trace[commit].outputs.pwm_applied[w][1] == 0U);
        CHECK(r.hw.pwm_applied[w][0] == 0U && r.hw.pwm_applied[w][1] == 0U);
    }
    return 0;
}

static int leave_brake_or_reverse(RobotMotorMode initial)
{
    HardwareTestRig r;
    RobotActuatorPair p = request(ROBOT_MOTOR_REVERSE);
    unsigned w;
    hardware_test_init(&r);
    hardware_test_seed(&r, initial);
    CHECK(hardware_test_apply(&r, &p) == ROBOT_HW_OK);
    CHECK(safe_trace(&r) && r.hw.en_mask == 15U);
    for (w = 0; w < ROBOT_WHEEL_COUNT; ++w) {
        int inhibit = find_event(&r, HW_TEST_INHIBIT, w);
        int commit = find_event(&r, HW_TEST_DRIVE_COMMIT, w);
        int enable = find_event(&r, HW_TEST_ENABLE, w);
        CHECK(inhibit >= 0 && commit > inhibit && enable > commit);
        CHECK(r.hw.pwm_applied[w][0] == 0U && r.hw.pwm_applied[w][1] == 30U);
    }
    return 0;
}
static int brake_exit(void) { return leave_brake_or_reverse(ROBOT_MOTOR_BRAKE); }
static int direction_reverse(void) { return leave_brake_or_reverse(ROBOT_MOTOR_FORWARD); }

static int fatal_at(HardwareTestFaultPoint point)
{
    HardwareTestRig r;
    RobotActuatorPair p = request(ROBOT_MOTOR_BRAKE);
    uint32_t i;
    int fault = -1;
    hardware_test_init(&r);
    hardware_test_seed(&r, ROBOT_MOTOR_FORWARD);
    r.inject_fault = point;
    CHECK(hardware_test_apply(&r, &p) != ROBOT_HW_OK);
    CHECK(r.fatal_latched && r.hw.en_mask == 0U && safe_trace(&r));
    for (i = 0; i < r.trace_count; ++i) {
        if (r.trace[i].kind == HW_TEST_FATAL) { fault = (int)i; break; }
    }
    CHECK(fault >= 0 && r.trace[fault].outputs.en_mask == 0U);
    for (i = (uint32_t)fault + 1U; i < r.trace_count; ++i) {
        CHECK(r.trace[i].kind != HW_TEST_ENABLE && r.trace[i].outputs.en_mask == 0U);
    }
    if (point == HW_TEST_FAULT_AFTER_FIRST_SAFE_COMMIT) {
        unsigned commits = 0U;
        for (i = 0; i < (uint32_t)fault; ++i) {
            if (r.trace[i].kind == HW_TEST_SAFE_COMMIT) ++commits;
        }
        CHECK(commits == 1U); /* Fatal recorded before waiting for other timer. */
        CHECK(fault > 0);
        CHECK(r.trace[fault].time_us == r.trace[fault - 1].time_us);
    }
    CHECK(robot_hw_init() == ROBOT_HW_FAULT_LATCHED); /* Init is not a latch clear. */
    CHECK(hardware_test_apply(&r, &p) == ROBOT_HW_FAULT_LATCHED);
    CHECK(r.hw.en_mask == 0U && safe_trace(&r));
    return 0;
}
static int fatal_before_enable(void) { return fatal_at(HW_TEST_FAULT_BEFORE_ENABLE); }
static int fatal_between_commits(void) { return fatal_at(HW_TEST_FAULT_AFTER_FIRST_SAFE_COMMIT); }

static int pair_stage_skew(void)
{
    HardwareTestRig r;
    RobotActuatorPair p = request(ROBOT_MOTOR_BRAKE);
    hardware_test_init(&r);
    hardware_test_seed(&r, ROBOT_MOTOR_FORWARD);
    CHECK(hardware_test_apply(&r, &p) == ROBOT_HW_OK);
    CHECK(safe_trace(&r));
    CHECK(stage_skew_ok(&r, HW_TEST_INHIBIT));
    CHECK(stage_skew_ok(&r, HW_TEST_SAFE_COMMIT));
    CHECK(stage_skew_ok(&r, HW_TEST_ENABLE));
    return 0;
}

static int disabled_inhibit_first(void)
{
    HardwareTestRig r;
    RobotActuatorPair p = request(ROBOT_MOTOR_DISABLED);
    unsigned w;
    hardware_test_init(&r);
    hardware_test_seed(&r, ROBOT_MOTOR_FORWARD);
    CHECK(hardware_test_apply(&r, &p) == ROBOT_HW_OK);
    CHECK(safe_trace(&r) && r.hw.en_mask == 0U);
    for (w = 0; w < ROBOT_WHEEL_COUNT; ++w) {
        int inhibit = find_event(&r, HW_TEST_INHIBIT, w);
        int write = find_event(&r, HW_TEST_WRITE, w);
        CHECK(inhibit >= 0 && write > inhibit);
        CHECK(r.hw.pwm_pending[w][0] == 0U && r.hw.pwm_pending[w][1] == 0U);
    }
    return 0;
}

static int invalid_pair_unchanged(void)
{
    HardwareTestRig r;
    RobotActuatorPair p = request(ROBOT_MOTOR_BRAKE);
    hardware_test_init(&r);
    hardware_test_seed(&r, ROBOT_MOTOR_FORWARD);
    p.wheel[ROBOT_WHEEL_RIGHT].demand_percent = 101;
    CHECK(hardware_test_apply(&r, &p) == ROBOT_HW_INVALID_REQUEST);
    CHECK(r.trace_count == 0U && !r.trace_overflow);
    CHECK(r.hw.en_mask == r.initial_outputs.en_mask);
    CHECK(memcmp(r.hw.pwm_applied, r.initial_outputs.pwm_applied,
                 sizeof(r.hw.pwm_applied)) == 0);
    CHECK(memcmp(r.hw.pwm_pending, r.initial_outputs.pwm_pending,
                 sizeof(r.hw.pwm_pending)) == 0);
    return 0;
}

static int repeated_brake_no_inhibit(void)
{
    HardwareTestRig r;
    RobotActuatorPair p = request(ROBOT_MOTOR_BRAKE);
    hardware_test_init(&r);
    hardware_test_seed(&r, ROBOT_MOTOR_BRAKE);
    CHECK(hardware_test_apply(&r, &p) == ROBOT_HW_OK);
    CHECK(r.trace_count == 0U && r.hw.en_mask == 15U);
    return 0;
}

static int commit_failure_disabled(void)
{
    HardwareTestRig r;
    RobotActuatorPair p = request(ROBOT_MOTOR_BRAKE);
    hardware_test_init(&r);
    hardware_test_seed(&r, ROBOT_MOTOR_FORWARD);
    r.fail_commit = true;
    CHECK(hardware_test_apply(&r, &p) == ROBOT_HW_COMMIT_FAILED);
    CHECK(r.hw.en_mask == 0U && safe_trace(&r));
    r.fail_commit = false;
    CHECK(hardware_test_apply(&r, &p) == ROBOT_HW_NOT_INITIALIZED);
    CHECK(r.hw.en_mask == 0U);
    return 0;
}

static int config_failure_disabled(void)
{
    HardwareTestRig r;
    RobotActuatorPair p = request(ROBOT_MOTOR_BRAKE);
    hardware_test_init(&r);
    hardware_test_seed(&r, ROBOT_MOTOR_FORWARD);
    r.config_valid = false;
    CHECK(hardware_test_apply(&r, &p) == ROBOT_HW_COMMIT_FAILED);
    CHECK(r.hw.en_mask == 0U && safe_trace(&r));
    CHECK(robot_hw_init() == ROBOT_HW_COMMIT_FAILED);
    CHECK(r.hw.en_mask == 0U);
    return 0;
}

static int mixed_and_full_scale(void)
{
    HardwareTestRig r;
    RobotActuatorPair p = request(ROBOT_MOTOR_FORWARD);
    RobotActuatorPair reverse = request(ROBOT_MOTOR_REVERSE);
    hardware_test_init(&r);
    p.wheel[0].demand_percent = 100;
    p.wheel[1] = (RobotActuatorState){0};
    CHECK(hardware_test_apply(&r, &p) == ROBOT_HW_OK);
    CHECK(r.hw.en_mask == 12U && r.hw.pwm_applied[0][0] == 100U);
    CHECK(r.hw.pwm_applied[0][1] == 0U);
    p.wheel[0] = (RobotActuatorState){0};
    p.wheel[1] = reverse.wheel[1];
    p.wheel[1].demand_percent = -100;
    CHECK(hardware_test_apply(&r, &p) == ROBOT_HW_OK);
    CHECK(r.hw.en_mask == 3U && r.hw.pwm_applied[1][1] == 100U);
    CHECK(r.hw.pwm_applied[1][0] == 0U && r.hw.pwm_applied[0][0] == 0U);
    CHECK(safe_trace(&r));
    return 0;
}

static int invalid_flags_unchanged(void)
{
    HardwareTestRig r;
    RobotActuatorPair p;
    unsigned i;
    hardware_test_init(&r);
    hardware_test_seed(&r, ROBOT_MOTOR_BRAKE);
    for (i = 0; i < 4U; ++i) {
        p = request(ROBOT_MOTOR_BRAKE);
        if (i == 0U) p.wheel[0].mode = (RobotMotorMode)99;
        if (i == 1U) p.wheel[1].brake_requested = false;
        if (i == 2U) p.wheel[0].fault_reason = ROBOT_FAULT_CPU_FAULT;
        if (i == 3U) p.wheel[1].enable_requested = false;
        CHECK(hardware_test_apply(&r, &p) == ROBOT_HW_INVALID_REQUEST);
        CHECK(r.trace_count == 0U && r.hw.en_mask == 15U);
    }
    CHECK(hardware_test_apply(&r, NULL) == ROBOT_HW_INVALID_REQUEST);
    CHECK(r.trace_count == 0U);
    return 0;
}

static int stage_boundary_ok(void)
{
    HardwareTestRig r;
    RobotActuatorPair p = request(ROBOT_MOTOR_BRAKE);
    hardware_test_init(&r);
    hardware_test_seed(&r, ROBOT_MOTOR_FORWARD);
    r.commit_delay_us[0] = r.commit_delay_us[1] = 500U;
    CHECK(hardware_test_apply(&r, &p) == ROBOT_HW_OK);
    CHECK(r.hw.en_mask == 15U && safe_trace(&r));
    return 0;
}

static int stage_overrun_disabled(void)
{
    HardwareTestRig r;
    RobotActuatorPair p = request(ROBOT_MOTOR_BRAKE);
    hardware_test_init(&r);
    hardware_test_seed(&r, ROBOT_MOTOR_FORWARD);
    r.commit_delay_us[0] = 500U;
    r.commit_delay_us[1] = 501U;
    CHECK(hardware_test_apply(&r, &p) == ROBOT_HW_COMMIT_FAILED);
    CHECK(r.hw.en_mask == 0U && safe_trace(&r));
    CHECK(find_event(&r, HW_TEST_ENABLE, 0U) < 0);
    return 0;
}

static int preempted_stage_aborts(void)
{
    HardwareTestRig r;
    RobotActuatorPair p = request(ROBOT_MOTOR_BRAKE);
    hardware_test_init(&r);
    hardware_test_seed(&r, ROBOT_MOTOR_FORWARD);
    r.delay_after_first_commit_us = 1001U;
    CHECK(hardware_test_apply(&r, &p) == ROBOT_HW_COMMIT_FAILED);
    CHECK(r.hw.en_mask == 0U && safe_trace(&r));
    CHECK(find_event(&r, HW_TEST_SAFE_COMMIT, 0U) >= 0);
    CHECK(find_event(&r, HW_TEST_SAFE_COMMIT, 1U) < 0);
    CHECK(find_event(&r, HW_TEST_ENABLE, 0U) < 0);
    return 0;
}

static int timing_source_failure(void)
{
    HardwareTestRig r;
    RobotActuatorPair p = request(ROBOT_MOTOR_BRAKE);
    hardware_test_init(&r);
    hardware_test_seed(&r, ROBOT_MOTOR_FORWARD);
    r.timing_valid = false;
    CHECK(hardware_test_apply(&r, &p) == ROBOT_HW_COMMIT_FAILED);
    CHECK(r.hw.en_mask == 0U && safe_trace(&r));
    CHECK(robot_hw_init() == ROBOT_HW_COMMIT_FAILED);
    return 0;
}

static int stage_clock_wrap(void)
{
    HardwareTestRig r;
    RobotActuatorPair p = request(ROBOT_MOTOR_BRAKE);
    hardware_test_init(&r);
    hardware_test_seed(&r, ROBOT_MOTOR_FORWARD);
    r.clock_us = UINT32_MAX - 150U;
    CHECK(hardware_test_apply(&r, &p) == ROBOT_HW_OK);
    CHECK(r.hw.en_mask == 15U && stage_skew_ok(&r, HW_TEST_SAFE_COMMIT));
    return 0;
}

static int fatal_ignores_bad_timing(void)
{
    HardwareTestRig r;
    hardware_test_init(&r);
    hardware_test_seed(&r, ROBOT_MOTOR_FORWARD);
    r.timing_valid = false;
    r.fail_commit = true;
    hardware_test_trigger_fatal(&r);
    CHECK(r.fatal_latched && r.hw.en_mask == 0U && safe_trace(&r));
    CHECK(find_event(&r, HW_TEST_SAFE_COMMIT, 0U) < 0);
    CHECK(find_event(&r, HW_TEST_SAFE_COMMIT, 1U) < 0);
    CHECK(find_event(&r, HW_TEST_FATAL, 0U) >= 0);
    return 0;
}

static int diag_init_uif_left(void)
{
    HardwareTestRig r;
    uint32_t elapsed;
    hardware_test_init(&r);
    r.fail_commit = true;
    CHECK(robot_hw_init() == ROBOT_HW_COMMIT_FAILED);
    CHECK(robotHwCommitDiagnostic.valid == 1U && r.hw.en_mask == 0U);
    CHECK(robotHwCommitDiagnostic.stage == ROBOT_HW_DIAG_INIT);
    CHECK(robotHwCommitDiagnostic.wheel == ROBOT_WHEEL_LEFT);
    CHECK(robotHwCommitDiagnostic.failure == ROBOT_HW_DIAG_UIF_NOT_CONFIRMED);
    CHECK(robotHwCommitDiagnostic.commit_attempted == 1U);
    CHECK(robotHwCommitDiagnostic.commit_ok == 0U);
    CHECK(robotHwCommitDiagnostic.uif_sampled == 1U && robotHwCommitDiagnostic.uif_confirmed == 0U);
    CHECK(robotHwCommitDiagnostic.budget_cycles == 168000U);
    elapsed = robotHwCommitDiagnostic.stage_elapsed_cycles;
    r.fail_commit = false;
    r.commit_delay_us[0] = 2000U;
    CHECK(robot_hw_init() == ROBOT_HW_COMMIT_FAILED);
    CHECK(robotHwCommitDiagnostic.failure == ROBOT_HW_DIAG_UIF_NOT_CONFIRMED);
    CHECK(robotHwCommitDiagnostic.stage_elapsed_cycles == elapsed); /* Frozen first failure. */
    return 0;
}

static int diag_uif_right(void)
{
    HardwareTestRig r;
    hardware_test_init(&r);
    r.fail_commit_wheel = ROBOT_WHEEL_RIGHT;
    CHECK(robot_hw_init() == ROBOT_HW_COMMIT_FAILED);
    CHECK(robotHwCommitDiagnostic.wheel == ROBOT_WHEEL_RIGHT);
    CHECK(robotHwCommitDiagnostic.failure == ROBOT_HW_DIAG_UIF_NOT_CONFIRMED);
    CHECK(robotHwCommitDiagnostic.stage_elapsed_cycles == 168168U);
    CHECK(robotHwCommitDiagnostic.timer_sr_after_ug == 0U);
    return 0;
}

static int diag_before_commit(void)
{
    HardwareTestRig r;
    hardware_test_init(&r);
    r.write_delay_us = 600U;
    CHECK(robot_hw_init() == ROBOT_HW_COMMIT_FAILED);
    CHECK(robotHwCommitDiagnostic.failure == ROBOT_HW_DIAG_BUDGET_BEFORE_COMMIT);
    CHECK(robotHwCommitDiagnostic.wheel == ROBOT_WHEEL_LEFT);
    CHECK(robotHwCommitDiagnostic.commit_attempted == 0U && robotHwCommitDiagnostic.uif_sampled == 0U);
    CHECK(robotHwCommitDiagnostic.stage_elapsed_cycles == 201600U);
    CHECK(r.hw.en_mask == 0U);
    return 0;
}

static int diag_after_commit(void)
{
    HardwareTestRig r;
    hardware_test_init(&r);
    r.commit_delay_us[0] = 500U;
    r.commit_delay_us[1] = 501U;
    CHECK(robot_hw_init() == ROBOT_HW_COMMIT_FAILED);
    CHECK(robotHwCommitDiagnostic.failure == ROBOT_HW_DIAG_BUDGET_AFTER_COMMIT);
    CHECK(robotHwCommitDiagnostic.wheel == ROBOT_WHEEL_RIGHT);
    CHECK(robotHwCommitDiagnostic.commit_ok == 0U && robotHwCommitDiagnostic.uif_confirmed == 1U);
    CHECK(robotHwCommitDiagnostic.stage_elapsed_cycles == 168168U);
    CHECK(robotHwCommitDiagnostic.commit_elapsed_cycles == 84168U);
    CHECK(r.hw.en_mask == 0U);
    return 0;
}

static int delayed_uif_ready(void)
{
    HardwareTestRig r;
    hardware_test_init(&r);
    r.commit_delay_us[0] = 3U;
    r.commit_delay_us[1] = 7U;
    CHECK(robot_hw_init() == ROBOT_HW_OK);
    CHECK(r.last_uif_poll_count == 7U && r.hw.en_mask == 0U);
    CHECK(r.commit_stage_started[0] == r.commit_stage_started[1]);
    CHECK(robotHwCommitDiagnostic.valid == 0U);
    return 0;
}

static int missing_uif_deadline(void)
{
    HardwareTestRig r;
    hardware_test_init(&r);
    r.fail_commit_wheel = ROBOT_WHEEL_RIGHT;
    CHECK(robot_hw_init() == ROBOT_HW_COMMIT_FAILED);
    CHECK(robotHwCommitDiagnostic.wheel == ROBOT_WHEEL_RIGHT);
    CHECK(robotHwCommitDiagnostic.wait_outcome == ROBOT_HW_WAIT_TIMING_REJECTED);
    CHECK(robotHwCommitDiagnostic.uif_poll_count == 901U);
    CHECK(robotHwCommitDiagnostic.first_sr_after_ug == 0U);
    CHECK(robotHwCommitDiagnostic.uif_confirmed == 0U && r.hw.en_mask == 0U);
    CHECK(r.commit_stage_started[0] == r.commit_stage_started[1]);
    return 0;
}

static int shared_uif_budget(void)
{
    HardwareTestRig r;
    hardware_test_init(&r);
    r.commit_delay_us[0] = 700U;
    r.commit_delay_us[1] = 400U;
    CHECK(robot_hw_init() == ROBOT_HW_COMMIT_FAILED); /* No fresh1000us for right. */
    CHECK(robotHwCommitDiagnostic.wheel == ROBOT_WHEEL_RIGHT);
    CHECK(robotHwCommitDiagnostic.stage_elapsed_cycles == 168168U);
    CHECK(robotHwCommitDiagnostic.commit_elapsed_cycles == 50568U); /*301us. */
    CHECK(robotHwCommitDiagnostic.uif_confirmed == 0U && r.hw.en_mask == 0U);
    CHECK(r.commit_stage_started[0] == r.commit_stage_started[1]);
    return 0;
}

static int fault_during_uif_wait(void)
{
    HardwareTestRig r;
    RobotActuatorPair p = request(ROBOT_MOTOR_BRAKE);
    uint32_t started;
    hardware_test_init(&r);
    hardware_test_seed(&r, ROBOT_MOTOR_FORWARD);
    r.fail_commit = true;
    r.fault_on_uif_poll = 3U;
    started = r.clock_us;
    CHECK(hardware_test_apply(&r, &p) == ROBOT_HW_FAULT_LATCHED);
    CHECK(r.clock_us - started == 3U && r.hw.en_mask == 0U);
    CHECK(r.fatal_latched && safe_trace(&r));
    return 0;
}

static int stalled_uif_clock(void)
{
    HardwareTestRig r;
    hardware_test_init(&r);
    r.fail_commit = true;
    r.uif_poll_advance_us = 0U;
    CHECK(robot_hw_init() == ROBOT_HW_COMMIT_FAILED);
    CHECK(robotHwCommitDiagnostic.wait_outcome == ROBOT_HW_WAIT_CLOCK_STALLED);
    CHECK(robotHwCommitDiagnostic.uif_poll_count == 2U && r.hw.en_mask == 0U);
    return 0;
}

int main(int argc, char **argv)
{
    static const struct { const char *name; int (*run)(void); bool model_only; } cases[] = {
        {"pending_is_not_applied", pending_is_not_applied, true},
        {"trace_oracle_boundaries", trace_oracle_boundaries, true},
        {"brake_entry", brake_entry, false}, {"brake_exit", brake_exit, false},
        {"direction_reverse", direction_reverse, false},
        {"fatal_before_enable", fatal_before_enable, false},
        {"fatal_between_commits", fatal_between_commits, false},
        {"pair_stage_skew", pair_stage_skew, false},
        {"disabled_inhibit_first", disabled_inhibit_first, false},
        {"invalid_pair_unchanged", invalid_pair_unchanged, false},
        {"repeated_brake_no_inhibit", repeated_brake_no_inhibit, false},
        {"commit_failure_disabled", commit_failure_disabled, false},
        {"config_failure_disabled", config_failure_disabled, false},
        {"mixed_and_full_scale", mixed_and_full_scale, false},
        {"invalid_flags_unchanged", invalid_flags_unchanged, false},
        {"stage_boundary_ok", stage_boundary_ok, false},
        {"stage_overrun_disabled", stage_overrun_disabled, false},
        {"preempted_stage_aborts", preempted_stage_aborts, false},
        {"timing_source_failure", timing_source_failure, false},
        {"stage_clock_wrap", stage_clock_wrap, false},
        {"fatal_ignores_bad_timing", fatal_ignores_bad_timing, false},
        {"diag_init_uif_left", diag_init_uif_left, false},
        {"diag_uif_right", diag_uif_right, false},
        {"diag_before_commit", diag_before_commit, false},
        {"diag_after_commit", diag_after_commit, false},
        {"delayed_uif_ready", delayed_uif_ready, false},
        {"missing_uif_deadline", missing_uif_deadline, false},
        {"shared_uif_budget", shared_uif_budget, false},
        {"fault_during_uif_wait", fault_during_uif_wait, false},
        {"stalled_uif_clock", stalled_uif_clock, false}
    };
    size_t i;
    if (argc != 2) return 2;
    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        if (strcmp(argv[1], cases[i].name) == 0) {
            if (!cases[i].model_only && !hardware_test_adapter_available()) {
                fputs("Hardware implementation adapter missing: intentional T013 RED; "
                      "not hardware acceptance.\n", stderr);
                return 1;
            }
            return cases[i].run();
        }
    }
    return 2;
}
