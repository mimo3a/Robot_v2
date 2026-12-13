#include "robot_fault_injection.h"
#include "robot_g0_pair_probe.h"

/* TEST IMAGE ONLY (ROBOT_FAULT_INJECT=1). Never part of the normal firmware.
 * See robot_fault_injection.h for the scenarios and how to run them.
 *
 * Why the old draft was replaced: it skipped ONE watchdog refresh. A control cycle
 * is 10 ms, but the IWDG (independent watchdog) needs at least about 54 ms without
 * a refresh before it resets the MCU (prescaler 32, reload 79, fastest LSI clock).
 * So the next normal refresh always came in time and no reset could happen.
 * Now every hang scenario stops feeding the watchdog for good.
 */

volatile RobotFaultInjectProbe faultInjectProbe;
static uint32_t started_cycle;
static bool marker_ready;

static void feed_watchdog(void)
{
    robot_hw_wdg_refresh();
    ++faultInjectProbe.refresh_count;
}

static void set_marker(bool high)
{
    robot_fi_port_marker(high);
    if (high) faultInjectProbe.origin_marked = 1U;
}

void robot_fault_inject_mark_origin(void)
{
    set_marker(true);
}

static void finish(uint32_t state)
{
    faultInjectProbe.state = state;
    faultInjectProbe.arm = 0U;
}

/* True while the G0 probe has both wheels in a drive step, so EN pins are High.
 * Step 1 of the probe is "both forward 20 %". */
static bool probe_drives_outputs(void)
{
    return g0Probe.state == ROBOT_G0_RUNNING && g0Probe.step >= 1U;
}

static bool probe_has_stopped(void)
{
    return g0Probe.state != ROBOT_G0_WAIT && g0Probe.state != ROBOT_G0_RUNNING;
}

/* Start the selected hang or fault. The order matters: for the hang scenarios this
 * cycle is the last healthy one, so feed the watchdog first and raise PE7 right
 * after it. Then the time from PE7 rising to EN Low is the full FR-015 interval. */
static void trigger(uint32_t scenario)
{
    switch (scenario) {
    case ROBOT_FI_SCENARIO_TASK_FREEZE:
        feed_watchdog();
        faultInjectProbe.state = ROBOT_FI_TRIGGERED;
        set_marker(true);
        robot_fi_port_freeze_task();
    case ROBOT_FI_SCENARIO_IRQ_OFF:
        feed_watchdog();
        faultInjectProbe.state = ROBOT_FI_TRIGGERED;
        set_marker(true);
        robot_fi_port_hang_irq_off();
    case ROBOT_FI_SCENARIO_MISSING_REFRESH:
        feed_watchdog();
        faultInjectProbe.state = ROBOT_FI_NO_REFRESH;
        set_marker(true);
        return;
    case ROBOT_FI_SCENARIO_DETECTED_FATAL:
    default:
        /* No refresh here: the fatal path latches the fault and stops feeding. */
        faultInjectProbe.state = ROBOT_FI_TRIGGERED;
        set_marker(true);
        robot_hw_fatal_disable(ROBOT_FAULT_CPU_FAULT);
    }
}

void robot_fault_inject_cycle_end(void)
{
    uint32_t scenario;

    if (!marker_ready) {
        robot_fi_port_marker(false); /* Known Low level before any scenario. */
        marker_ready = true;
    }
    ++faultInjectProbe.cycle;

    switch (faultInjectProbe.state) {
    case ROBOT_FI_IDLE:
        if (faultInjectProbe.arm != ROBOT_FI_ARM_KEY) break;
        scenario = faultInjectProbe.scenario;
        started_cycle = faultInjectProbe.cycle;
        if (scenario == ROBOT_FI_SCENARIO_HEALTHY_DISABLED) {
            faultInjectProbe.state = ROBOT_FI_HEALTHY_RUNNING;
            set_marker(true);
        } else if (scenario > ROBOT_FI_SCENARIO_HEALTHY_DISABLED
                   && scenario < ROBOT_FI_SCENARIO_COUNT) {
            faultInjectProbe.state = ROBOT_FI_WAIT_DRIVE;
        } else {
            finish(ROBOT_FI_FAILED); /* Unknown scenario number: do nothing risky. */
        }
        break;

    case ROBOT_FI_HEALTHY_RUNNING:
        if (g0Probe.state != ROBOT_G0_WAIT) {
            /* The outputs did not stay DISABLED, so this is not the healthy test. */
            robot_fi_port_marker(false);
            finish(ROBOT_FI_FAILED);
            break;
        }
        if (faultInjectProbe.cycle - started_cycle >= ROBOT_FI_HEALTHY_CYCLES) {
            robot_fi_port_marker(false);
            finish(ROBOT_FI_DONE);
        }
        break;

    case ROBOT_FI_WAIT_DRIVE:
        if (probe_drives_outputs()) {
            trigger(faultInjectProbe.scenario);
            return; /* trigger() fed the watchdog if the scenario allows it. */
        }
        if (probe_has_stopped()
            || faultInjectProbe.cycle - started_cycle >= ROBOT_FI_WAIT_DRIVE_CYCLES) {
            finish(ROBOT_FI_FAILED); /* The G0 probe was not armed or ended early. */
        }
        break;

    case ROBOT_FI_NO_REFRESH:
        return; /* Control still runs, but the watchdog is never fed again. */

    default:
        break; /* DONE, FAILED: behave like the normal firmware. */
    }
    feed_watchdog();
}
