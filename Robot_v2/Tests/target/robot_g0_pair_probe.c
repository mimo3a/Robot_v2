#include "robot_g0_pair_probe.h"
#if defined(ROBOT_FAULT_INJECT) && ROBOT_FAULT_INJECT == 1
#include "robot_fault_injection.h"
#endif

/* G0 ONLY: motor power must be physically removed. Never a powered motor test.
 * No auto-arm, no UART endpoint, no arbitrary duty input, no infinite repetition.
 * Scheduler/tick progress is assumed; this is not watchdog/hang protection.
 */
volatile RobotG0Probe g0Probe;
static uint32_t started_ms, last_step_ms;
static bool selected_fault, fault_after_commit;

static RobotActuatorPair pair(RobotMotorMode mode, int16_t demand)
{
    RobotActuatorPair p = {0};
    unsigned i;
    for (i = 0; i < ROBOT_WHEEL_COUNT; ++i) {
        p.wheel[i].mode = mode;
        p.wheel[i].demand_percent = demand;
        p.wheel[i].enable_requested = mode != ROBOT_MOTOR_DISABLED;
        p.wheel[i].brake_requested = mode == ROBOT_MOTOR_BRAKE;
    }
    return p;
}

static void apply(const RobotActuatorPair *p)
{
    RobotHwResult result = robot_hw_apply_pair(p);
    g0Probe.last_result = result;
    if (result != ROBOT_HW_OK) robot_hw_fatal_disable(ROBOT_FAULT_RESOURCE);
}

static void finish(uint32_t state)
{
    const RobotActuatorPair disabled = {0};
    apply(&disabled);
    g0Probe.arm = 0U;
    g0Probe.state = state;
}

void robot_g0_probe_after_commit(RobotWheel wheel)
{
    if (fault_after_commit && wheel == ROBOT_WHEEL_LEFT) {
#if defined(ROBOT_FAULT_INJECT) && ROBOT_FAULT_INJECT == 1
        /* Fault-injection image only: raise the PE7 marker at the fault moment,
         * so the analyzer shows that the right timer commit never follows. */
        robot_fault_inject_mark_origin();
#endif
        robot_hw_fatal_disable(ROBOT_FAULT_CPU_FAULT);
    }
}

void robot_g0_probe_poll(uint32_t now_ms)
{
    RobotActuatorPair p = {0};
    if (g0Probe.state == ROBOT_G0_WAIT) {
        if (g0Probe.arm != ROBOT_G0_ARM_KEY) return;
        if (g0Probe.run_fault > 1U) { finish(ROBOT_G0_FAILED); return; }
        selected_fault = g0Probe.run_fault == 1U;
        g0Probe.step = 0U;
        started_ms = last_step_ms = now_ms;
        apply(&p);
        g0Probe.state = ROBOT_G0_RUNNING;
        return;
    }
    if (g0Probe.state != ROBOT_G0_RUNNING) return; /* Reset required for another run. */
    if (g0Probe.arm != ROBOT_G0_ARM_KEY) { finish(ROBOT_G0_ABORTED); return; }
    if (now_ms - started_ms > 2000U || now_ms - last_step_ms > 250U) {
        finish(ROBOT_G0_FAILED);
        return;
    }
    if (now_ms - last_step_ms < 100U) return;
    last_step_ms = now_ms;
    ++g0Probe.step;
    switch (g0Probe.step) {
    case 1: p = pair(ROBOT_MOTOR_FORWARD, 20); break;
    case 2: case 3: p = pair(ROBOT_MOTOR_BRAKE, 0); break;
    case 4: p = pair(ROBOT_MOTOR_REVERSE, -30); break;
    case 5: p = pair(ROBOT_MOTOR_FORWARD, 40); break;
    case 6:
        p = pair(ROBOT_MOTOR_FORWARD, 20);
        p.wheel[ROBOT_WHEEL_RIGHT] = (RobotActuatorState){0};
        break;
    case 7: break; /* DISABLED. */
    case 8: p = pair(ROBOT_MOTOR_FORWARD, 20); break;
    case 9: p = pair(ROBOT_MOTOR_REVERSE, -20); break;
    case 10:
        if (!selected_fault) { finish(ROBOT_G0_DONE); return; }
        g0Probe.state = ROBOT_G0_FAULT_PENDING;
        fault_after_commit = true;
        p = pair(ROBOT_MOTOR_BRAKE, 0);
        break;
    default: finish(ROBOT_G0_FAILED); return;
    }
    apply(&p);
    if (fault_after_commit) robot_hw_fatal_disable(ROBOT_FAULT_RESOURCE); /* Hook missing. */
}
