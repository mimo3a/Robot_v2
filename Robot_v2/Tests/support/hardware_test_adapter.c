#include "hardware_test_adapter.h"
#include "robot_hardware_port.h"

#include <setjmp.h>
#include <stdlib.h>
#include <string.h>
#if defined(ROBOT_G0_PAIR_PROBE) && ROBOT_G0_PAIR_PROBE == 1
#include "robot_g0_pair_probe.h"
#endif

static HardwareTestRig *active;
static jmp_buf fatal_exit;
static bool can_catch_fatal;

static void record(HardwareTestEventKind kind, RobotWheel wheel)
{
    HardwareTestEvent *e;
    if (active->trace_count >= HARDWARE_TEST_TRACE_CAPACITY) {
        active->trace_overflow = true;
        return;
    }
    e = &active->trace[active->trace_count++];
    e->kind = kind;
    e->wheel = wheel;
    e->time_us = active->clock_us;
    e->outputs = active->hw;
}

bool robot_hw_port_config_valid(void) { return active->config_valid; }
bool robot_hw_port_prepare_timing(void) { return active->timing_valid; }
uint32_t robot_hw_port_stage_start(void) { return active->clock_us; }
bool robot_hw_port_stage_in_budget(uint32_t started, RobotHwStageObservation *observation)
{
    *observation = (RobotHwStageObservation){started * 168U, active->clock_us * 168U,
        (active->clock_us - started) * 168U, ROBOT_HW_MAX_PAIR_SKEW_US * 168U,
        active->timing_valid ? 1U : 0U}; /* Simulated 168MHz cycles for diagnostics. */
    return active->timing_valid && active->clock_us - started <= ROBOT_HW_MAX_PAIR_SKEW_US;
}
uint32_t robot_hw_port_period_counts(RobotWheel wheel)
{
    (void)wheel;
    return active->period_counts;
}

void robot_hw_port_inhibit_all(void)
{
    active->hw.en_mask = 0U; /* Model one BSRR write; both effects same timestamp. */
    record(HW_TEST_INHIBIT, ROBOT_WHEEL_LEFT);
    record(HW_TEST_INHIBIT, ROBOT_WHEEL_RIGHT);
}

void robot_hw_port_write(RobotWheel wheel, uint32_t forward, uint32_t reverse)
{
    active->hw.pwm_pending[wheel][0] = forward;
    active->hw.pwm_pending[wheel][1] = reverse;
    record(HW_TEST_WRITE, wheel);
    active->clock_us += active->write_delay_us;
}

bool robot_hw_port_read_uif(RobotWheel wheel, uint32_t *sr)
{
    bool ready;
    if (wheel != active->pending_wheel) abort();
    active->clock_us += active->uif_poll_advance_us;
    ++active->current_uif_reads;
    if (active->fault_on_uif_poll == active->current_uif_reads)
        robot_hw_fatal_disable(ROBOT_FAULT_CPU_FAULT);
    ready = !active->missing_uif
         && active->clock_us - active->commit_started_us >= active->commit_delay_us[wheel];
    if (ready && !active->update_applied) {
        bool safe;
        memcpy(active->hw.pwm_applied[wheel], active->hw.pwm_pending[wheel],
               sizeof(active->hw.pwm_applied[wheel]));
        active->update_applied = true;
        safe = active->hw.pwm_applied[wheel][0] == 0U && active->hw.pwm_applied[wheel][1] == 0U;
        record(safe ? HW_TEST_SAFE_COMMIT : HW_TEST_DRIVE_COMMIT, wheel);
    }
    *sr = ready ? 1U : 0U;
    return ready;
}

bool robot_hw_port_commit(RobotWheel wheel, uint32_t stage_started,
                          RobotHwCommitObservation *observation)
{
    bool safe;
    *observation = (RobotHwCommitObservation){0};
    observation->started_cycles = active->clock_us * 168U;
    observation->cr1 = 1U;
    active->pending_wheel = wheel;
    active->commit_stage_started[wheel] = stage_started;
    active->commit_started_us = active->clock_us;
    active->current_uif_reads = 0U;
    active->update_applied = false;
    active->missing_uif = active->fail_commit || active->fail_commit_wheel == (uint32_t)wheel;
    if (!robot_hw_wait_uif(wheel, stage_started, observation)) {
        active->last_uif_poll_count = observation->poll_count;
        return false;
    }
    active->last_uif_poll_count = observation->poll_count;
    safe = active->hw.pwm_applied[wheel][0] == 0U && active->hw.pwm_applied[wheel][1] == 0U;
#if defined(ROBOT_G0_PAIR_PROBE) && ROBOT_G0_PAIR_PROBE == 1
    robot_g0_probe_after_commit(wheel);
#endif
    if (safe && active->inject_fault == HW_TEST_FAULT_AFTER_FIRST_SAFE_COMMIT) {
        active->inject_fault = HW_TEST_NO_FAULT;
        robot_hw_fatal_disable(ROBOT_FAULT_CPU_FAULT);
    }
    if (wheel == ROBOT_WHEEL_LEFT) {
        active->clock_us += active->delay_after_first_commit_us;
        active->delay_after_first_commit_us = 0U;
    }
    return true;
}

uint32_t robot_hw_port_lock(void)
{
    if (active->inject_fault == HW_TEST_FAULT_BEFORE_ENABLE) {
        active->inject_fault = HW_TEST_NO_FAULT;
        robot_hw_fatal_disable(ROBOT_FAULT_CPU_FAULT);
    }
    return 0U;
}
void robot_hw_port_unlock(uint32_t key) { (void)key; }
void robot_hw_port_enable(uint8_t en_mask)
{
    active->hw.en_mask |= en_mask;
    if ((en_mask & 12U) != 0U) record(HW_TEST_ENABLE, ROBOT_WHEEL_LEFT);
    if ((en_mask & 3U) != 0U) record(HW_TEST_ENABLE, ROBOT_WHEEL_RIGHT);
}

_Noreturn void robot_hw_port_halt(void)
{
    active->fatal_latched = robot_hw_fault_latched();
    record(HW_TEST_FATAL, ROBOT_WHEEL_LEFT);
    if (can_catch_fatal) longjmp(fatal_exit, 1);
    abort();
}

/* There is no IWDG (independent watchdog) on the host. Count the refresh instead,
 * so tests can check when the real firmware would feed the watchdog. */
void robot_hw_port_wdg_refresh(void) { ++active->wdg_refresh_count; }

bool hardware_test_adapter_available(void) { return true; }

void hardware_test_init(HardwareTestRig *rig)
{
    memset(rig, 0, sizeof(*rig));
    active = rig;
    rig->config_valid = true;
    rig->fail_commit_wheel = ROBOT_WHEEL_COUNT;
    rig->timing_valid = true;
    rig->uif_poll_advance_us = 1U;
    rig->commit_delay_us[0] = rig->commit_delay_us[1] = 100U;
    rig->period_counts = 100U;
    if (robot_hw_init() != ROBOT_HW_OK) abort();
    rig->initial_outputs = rig->hw;
    rig->trace_count = 0U;
}

RobotHwResult hardware_test_apply(HardwareTestRig *rig, const RobotActuatorPair *pair)
{
    RobotHwResult result;
    active = rig;
    can_catch_fatal = true;
    if (setjmp(fatal_exit) != 0) {
        can_catch_fatal = false;
        return ROBOT_HW_FAULT_LATCHED;
    }
    result = robot_hw_apply_pair(pair);
    can_catch_fatal = false;
    return result;
}

void hardware_test_trigger_fatal(HardwareTestRig *rig)
{
    active = rig;
    can_catch_fatal = true;
    if (setjmp(fatal_exit) == 0) robot_hw_fatal_disable(ROBOT_FAULT_CPU_FAULT);
    can_catch_fatal = false;
}

bool hardware_test_run_callback(HardwareTestRig *rig, void (*action)(void *), void *argument)
{
    active = rig;
    can_catch_fatal = true;
    if (setjmp(fatal_exit) != 0) { can_catch_fatal = false; return true; }
    action(argument);
    can_catch_fatal = false;
    return false;
}

void hardware_test_seed(HardwareTestRig *rig, RobotMotorMode mode)
{
    RobotActuatorPair pair = {0};
    unsigned i;
    for (i = 0; i < ROBOT_WHEEL_COUNT; ++i) {
        pair.wheel[i].mode = mode;
        pair.wheel[i].enable_requested = mode != ROBOT_MOTOR_DISABLED;
        pair.wheel[i].brake_requested = mode == ROBOT_MOTOR_BRAKE;
        pair.wheel[i].demand_percent = mode == ROBOT_MOTOR_FORWARD ? 30
                                      : mode == ROBOT_MOTOR_REVERSE ? -30 : 0;
    }
    if (hardware_test_apply(rig, &pair) != ROBOT_HW_OK) abort();
    rig->initial_outputs = rig->hw;
    rig->trace_count = 0U;
    rig->trace_overflow = false;
}
