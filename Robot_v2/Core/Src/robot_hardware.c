#include "robot_hardware_port.h"

static bool initialized;
static bool have_applied;
static RobotActuatorPair applied;
/* Single-core task/ISR contract: aligned word, atomic enable guarded by port lock.
 * Fatal never returns, including NMI/fault preemption of the enable critical section.
 */
static volatile uint32_t fatal_latch;
static volatile RobotFaultReason fatal_reason;
volatile RobotHwCommitDiagnostic robotHwCommitDiagnostic;

static bool valid_wheel(const RobotActuatorState *w)
{
    if (w->demand_percent < ROBOT_DEMAND_MIN_PERCENT
        || w->demand_percent > ROBOT_DEMAND_MAX_PERCENT
        || (unsigned)w->fault_reason > ROBOT_FAULT_RESOURCE) return false;
    if (w->mode != ROBOT_MOTOR_DISABLED && w->fault_reason != ROBOT_FAULT_NONE) return false;
    switch (w->mode) {
    case ROBOT_MOTOR_DISABLED:
        return w->demand_percent == 0 && !w->enable_requested && !w->brake_requested;
    case ROBOT_MOTOR_BRAKE:
        return w->demand_percent == 0 && w->enable_requested && w->brake_requested;
    case ROBOT_MOTOR_FORWARD:
        return w->demand_percent > 0 && w->enable_requested && !w->brake_requested;
    case ROBOT_MOTOR_REVERSE:
        return w->demand_percent < 0 && w->enable_requested && !w->brake_requested;
    default:
        return false;
    }
}

static bool same_pair(const RobotActuatorPair *a, const RobotActuatorPair *b)
{
    unsigned i;
    for (i = 0; i < ROBOT_WHEEL_COUNT; ++i) {
        const RobotActuatorState *x = &a->wheel[i], *y = &b->wheel[i];
        if (x->mode != y->mode || x->demand_percent != y->demand_percent
            || x->enable_requested != y->enable_requested
            || x->brake_requested != y->brake_requested
            || x->fault_reason != y->fault_reason) return false;
    }
    return true;
}

bool robot_hw_fault_latched(void) { return fatal_latch != 0U; }

_Noreturn void robot_hw_fatal_disable(RobotFaultReason reason)
{
    robot_hw_port_inhibit_all(); /* All EN first, no timer/scheduler/lock dependency. */
    fatal_latch = 1U;
    fatal_reason = reason; /* Best-effort debugger reason AFTER inhibit. */
    robot_hw_port_halt();
}

void robot_hw_wdg_refresh(void)
{
    if (!robot_hw_fault_latched()) robot_hw_port_wdg_refresh();
}

static RobotHwResult fail_disabled(void)
{
    robot_hw_port_inhibit_all();
    initialized = false;
    have_applied = false;
    return robot_hw_fault_latched() ? ROBOT_HW_FAULT_LATCHED : ROBOT_HW_COMMIT_FAILED;
}

bool robot_hw_wait_uif(RobotWheel wheel, uint32_t stage_started,
                       RobotHwCommitObservation *observation)
{
    uint32_t previous_checked = 0U;
    /* Independent read cap is a backstop for an unusable counter. With a live
     * DWT, the original 1000us stage deadline is always the governing bound.
     */
    for (uint32_t reads = 0U; reads < UINT32_C(168000); ++reads) {
        RobotHwStageObservation timing = {0};
        uint32_t sr;
        bool uif, in_budget;
        if (robot_hw_fault_latched()) {
            robot_hw_port_inhibit_all();
            observation->wait_outcome = ROBOT_HW_WAIT_FAULT;
            return false;
        }
        uif = robot_hw_port_read_uif(wheel, &sr);
        in_budget = robot_hw_port_stage_in_budget(stage_started, &timing);
        observation->finished_cycles = timing.checked_cycles;
        observation->sr_after_ug = sr;
        observation->uif_confirmed = uif;
        if (reads == 0U) observation->first_sr_after_ug = sr;
        observation->poll_count = reads + 1U;
        /* Even a set UIF cannot be accepted after the shared deadline. */
        if (!in_budget) {
            robot_hw_port_inhibit_all();
            observation->wait_outcome = ROBOT_HW_WAIT_TIMING_REJECTED;
            return false;
        }
        if (uif) {
            observation->wait_outcome = ROBOT_HW_WAIT_UIF_READY;
            return true;
        }
        if (reads != 0U && timing.checked_cycles == previous_checked) {
            robot_hw_port_inhibit_all();
            observation->wait_outcome = ROBOT_HW_WAIT_CLOCK_STALLED;
            return false;
        }
        previous_checked = timing.checked_cycles;
    }
    robot_hw_port_inhibit_all();
    observation->wait_outcome = ROBOT_HW_WAIT_READ_LIMIT;
    return false;
}

static bool commit_failure(RobotHwDiagnosticStage stage, RobotHwDiagnosticFailure failure,
                           RobotWheel wheel, bool attempted, bool commit_ok,
                           const RobotHwStageObservation *timing,
                           const RobotHwCommitObservation *commit)
{
    robot_hw_port_inhibit_all(); /* Disable first; diagnostic stores never delay EN. */
    if (robotHwCommitDiagnostic.valid == 0U) {
        RobotHwCommitDiagnostic snapshot = {0};
        snapshot.stage = stage;
        snapshot.failure = failure;
        snapshot.wheel = wheel;
        snapshot.commit_attempted = attempted;
        snapshot.commit_ok = commit_ok;
        snapshot.uif_sampled = commit->poll_count != 0U;
        snapshot.uif_confirmed = attempted && commit->uif_confirmed;
        snapshot.timer_sr_after_ug = commit->sr_after_ug;
        snapshot.timer_cr1 = commit->cr1;
        snapshot.stage_started_cycles = timing->started_cycles;
        snapshot.checked_cycles = timing->checked_cycles;
        snapshot.stage_elapsed_cycles = timing->elapsed_cycles;
        snapshot.commit_elapsed_cycles = attempted ? commit->finished_cycles - commit->started_cycles : 0U;
        snapshot.budget_cycles = timing->budget_cycles;
        snapshot.dwt_ctrl = timing->dwt_ctrl;
        snapshot.first_sr_after_ug = commit->first_sr_after_ug;
        snapshot.uif_poll_count = commit->poll_count;
        snapshot.wait_outcome = commit->wait_outcome;
        robotHwCommitDiagnostic = snapshot;
        robotHwCommitDiagnostic.valid = 1U;
    }
    return false;
}

static bool commit_pair(uint32_t stage_started, RobotHwDiagnosticStage stage)
{
    unsigned i;
    for (i = 0; i < ROBOT_WHEEL_COUNT; ++i) {
        RobotHwStageObservation timing = {0};
        RobotHwCommitObservation commit = {0};
        bool ok;
        if (robot_hw_fault_latched()) {
            robot_hw_port_inhibit_all();
            (void)robot_hw_port_stage_in_budget(stage_started, &timing);
            return commit_failure(stage, ROBOT_HW_DIAG_FAULT_BEFORE_COMMIT,
                                  (RobotWheel)i, false, false, &timing, &commit);
        }
        if (!robot_hw_port_stage_in_budget(stage_started, &timing))
            return commit_failure(stage, ROBOT_HW_DIAG_BUDGET_BEFORE_COMMIT,
                                  (RobotWheel)i, false, false, &timing, &commit);
        ok = robot_hw_port_commit((RobotWheel)i, stage_started, &commit);
        if (!ok) {
            robot_hw_port_inhibit_all();
            (void)robot_hw_port_stage_in_budget(stage_started, &timing);
            return commit_failure(stage, commit.uif_confirmed
                                  ? ROBOT_HW_DIAG_BUDGET_AFTER_COMMIT
                                  : ROBOT_HW_DIAG_UIF_NOT_CONFIRMED,
                                  (RobotWheel)i, true, false, &timing, &commit);
        }
        if (!robot_hw_port_stage_in_budget(stage_started, &timing))
            return commit_failure(stage, ROBOT_HW_DIAG_BUDGET_AFTER_COMMIT,
                                  (RobotWheel)i, true, true, &timing, &commit);
    }
    return !robot_hw_fault_latched();
}

RobotHwResult robot_hw_init(void)
{
    unsigned i;
    uint32_t stage_started;
    initialized = false;
    have_applied = false;
    robot_hw_port_inhibit_all();
    if (robot_hw_fault_latched()) return ROBOT_HW_FAULT_LATCHED;
    if (!robot_hw_port_config_valid() || !robot_hw_port_prepare_timing()) return ROBOT_HW_COMMIT_FAILED;
    stage_started = robot_hw_port_stage_start();
    for (i = 0; i < ROBOT_WHEEL_COUNT; ++i) robot_hw_port_write((RobotWheel)i, 0U, 0U);
    if (!commit_pair(stage_started, ROBOT_HW_DIAG_INIT)) return fail_disabled();
    applied = (RobotActuatorPair){0};
    initialized = true;
    have_applied = true;
    return ROBOT_HW_OK;
}

/* T032: timer period (ARR + 1 counts) that can carry every percent.
 *   - At least 100 counts: then 1 % is at least 1 count. With fewer counts,
 *     1 % would become 0, and EN high with both inputs 0 is BRAKE on the
 *     BTS7960 motor driver, not driving.
 *   - At most 65535 counts: 100 % uses the whole period (compare = ARR + 1),
 *     and that value must fit into the 16-bit compare register of TIM1/TIM3.
 * The real setup (ARR = 99) gives 100 counts. */
static bool period_usable(uint32_t period)
{
    if (period < 100U) {
        return false;
    }
    if (period > UINT16_MAX) {
        return false;
    }
    return true;
}

/* Duty in timer counts for a percent: period * |percent| / 100, rounded down.
 * 100 % gives the whole period, so the output stays high all the time. */
static uint32_t duty_counts(uint32_t period, int16_t percent)
{
    uint32_t magnitude;

    if (percent < 0) {
        magnitude = (uint32_t)(-percent);
    } else {
        magnitude = (uint32_t)percent;
    }
    return (period * magnitude) / 100U;
}

/* EN (driver enable) pins of one wheel: left PD2/PD3, right PD0/PD1. */
static uint8_t en_pins_of(RobotWheel wheel)
{
    if (wheel == ROBOT_WHEEL_LEFT) {
        return 12U; /* PD2 and PD3 */
    }
    return 3U; /* PD0 and PD1 */
}

/* True when this wheel may change without turning its driver off:
 * it stays exactly the same, or it keeps driving in the same direction and
 * only its duty changes. Starting from off, turning round, going to brake or
 * to off still need the safe order with EN low first. */
static bool wheel_keeps_direction(const RobotActuatorState *old_wheel,
                                  const RobotActuatorState *new_wheel)
{
    bool same_state = old_wheel->mode == new_wheel->mode
                      && old_wheel->demand_percent == new_wheel->demand_percent
                      && old_wheel->enable_requested == new_wheel->enable_requested
                      && old_wheel->brake_requested == new_wheel->brake_requested;

    if (same_state) {
        return true;
    }
    if (old_wheel->mode == ROBOT_MOTOR_FORWARD && new_wheel->mode == ROBOT_MOTOR_FORWARD) {
        return true;
    }
    if (old_wheel->mode == ROBOT_MOTOR_REVERSE && new_wheel->mode == ROBOT_MOTOR_REVERSE) {
        return true;
    }
    return false;
}

/* True when both wheels may change without turning the drivers off. */
static bool only_duty_changes(const RobotActuatorPair *old_pair,
                              const RobotActuatorPair *new_pair)
{
    unsigned i;
    for (i = 0; i < ROBOT_WHEEL_COUNT; ++i) {
        if (!wheel_keeps_direction(&old_pair->wheel[i], &new_pair->wheel[i])) {
            return false;
        }
    }
    return true;
}

/* New duty in the same direction, drivers stay on (owner decision 2026-12-16).
 * Why this is safe:
 *   - Each wheel keeps its active input. The other input was 0 and is written
 *     as 0 again, so the two inputs of one driver are never both on.
 *   - The timers use preload: the new duty is first stored in a waiting
 *     register and becomes active only at the update event. The commit forces
 *     that update and waits (bounded, inside the 1000 us stage guard) until
 *     the timer really uses it.
 *   - A failed commit or a fatal fault turns both drivers off, as in the
 *     normal path.
 * The forced update starts a new PWM period early; one shorter period does
 * not harm the motor. */
static RobotHwResult change_duty_only(const RobotActuatorPair *desired)
{
    uint32_t stage_started = robot_hw_port_stage_start();
    unsigned i;

    for (i = 0; i < ROBOT_WHEEL_COUNT; ++i) {
        const RobotActuatorState *w = &desired->wheel[i];
        uint32_t period = robot_hw_port_period_counts((RobotWheel)i);
        uint32_t pulse;

        if (!period_usable(period)) return fail_disabled();
        pulse = duty_counts(period, w->demand_percent);

        if (w->mode == ROBOT_MOTOR_FORWARD) {
            robot_hw_port_write((RobotWheel)i, pulse, 0U);
        } else if (w->mode == ROBOT_MOTOR_REVERSE) {
            robot_hw_port_write((RobotWheel)i, 0U, pulse);
        } else {
            /* DISABLED or BRAKE wheel that does not change: both inputs stay 0. */
            robot_hw_port_write((RobotWheel)i, 0U, 0U);
        }
    }
    if (!commit_pair(stage_started, ROBOT_HW_DIAG_DRIVE)) return fail_disabled();

    applied = *desired;
    have_applied = true;
    return ROBOT_HW_OK;
}

RobotHwResult robot_hw_apply_pair(const RobotActuatorPair *requested)
{
    RobotActuatorPair desired;
    uint8_t en_mask = 0U;
    bool propulsion = false;
    RobotHwStageObservation enable_timing = {0};
    unsigned i;
    uint32_t key;
    uint32_t stage_started;

    if (robot_hw_fault_latched()) {
        robot_hw_port_inhibit_all();
        return ROBOT_HW_FAULT_LATCHED;
    }
    if (requested == 0) return ROBOT_HW_INVALID_REQUEST;
    desired = *requested; /* One owner's immutable pair for the entire staging. */
    for (i = 0; i < ROBOT_WHEEL_COUNT; ++i) {
        if (!valid_wheel(&desired.wheel[i])) return ROBOT_HW_INVALID_REQUEST;
    }
    if (!initialized) return ROBOT_HW_NOT_INITIALIZED;
    if (!robot_hw_port_config_valid()) return fail_disabled();
    if (have_applied && same_pair(&desired, &applied)) return ROBOT_HW_OK;
    if (have_applied && only_duty_changes(&applied, &desired)) return change_duty_only(&desired);

    robot_hw_port_inhibit_all();
    stage_started = robot_hw_port_stage_start();
    for (i = 0; i < ROBOT_WHEEL_COUNT; ++i) robot_hw_port_write((RobotWheel)i, 0U, 0U);
    if (!commit_pair(stage_started, ROBOT_HW_DIAG_SAFE)) return fail_disabled();

    stage_started = robot_hw_port_stage_start();
    for (i = 0; i < ROBOT_WHEEL_COUNT; ++i) {
        const RobotActuatorState *w = &desired.wheel[i];
        uint32_t period = robot_hw_port_period_counts((RobotWheel)i);
        uint32_t pulse;

        if (!period_usable(period)) return fail_disabled();
        pulse = duty_counts(period, w->demand_percent);

        if (w->enable_requested) en_mask |= en_pins_of((RobotWheel)i);

        /* Only one input of the driver gets the duty; the other one stays 0
         * (it was set to 0 in the safe stage above). */
        if (pulse != 0U) {
            propulsion = true;
            if (w->mode == ROBOT_MOTOR_FORWARD) {
                robot_hw_port_write((RobotWheel)i, pulse, 0U);
            } else {
                robot_hw_port_write((RobotWheel)i, 0U, pulse);
            }
        }
    }
    if (propulsion && !commit_pair(stage_started, ROBOT_HW_DIAG_DRIVE)) return fail_disabled();

    /* No timer wait inside the latch-check/enable critical section. */
    key = robot_hw_port_lock();
    if (robot_hw_fault_latched()) {
        robot_hw_port_inhibit_all();
        robot_hw_port_unlock(key);
        return ROBOT_HW_FAULT_LATCHED;
    }
    if (!robot_hw_port_stage_in_budget(stage_started, &enable_timing)) {
        const RobotHwCommitObservation commit = {0};
        (void)commit_failure(ROBOT_HW_DIAG_ENABLE, ROBOT_HW_DIAG_BUDGET_BEFORE_ENABLE,
                             ROBOT_WHEEL_COUNT, false, false, &enable_timing, &commit);
        RobotHwResult result = fail_disabled();
        robot_hw_port_unlock(key);
        return result;
    }
    if (en_mask != 0U) robot_hw_port_enable(en_mask);
    applied = desired;
    have_applied = true;
    robot_hw_port_unlock(key);
    return ROBOT_HW_OK;
}
