/* Host tests for the fault-injection test image (T023).
 * They run the real fault-injection module, the real G0 probe and the real
 * robot_hardware.c on a fake STM32 port. They check the ORDER of events:
 * watchdog refresh, PE7 marker, hang or fatal fault, and the EN (driver enable)
 * pin levels. Real timing (<= 200 ms to EN Low) can only be measured on the board.
 */
#include "hardware_test_adapter.h"
#include "robot_fault_injection.h"
#include "robot_g0_pair_probe.h"

#include <setjmp.h>
#include <stdio.h>
#include <string.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "line %d: %s\n", __LINE__, #c); return 1; } } while (0)

/* What the fake port saw. */
typedef enum { HANG_NONE, HANG_FREEZE, HANG_IRQ_OFF } HangKind;
static HardwareTestRig rig;
static bool marker_high;
static uint32_t marker_rise_count;
static uint32_t refresh_at_marker_rise; /* Watchdog refresh count when PE7 rose. */
static uint32_t trace_at_marker_rise;   /* Hardware trace length when PE7 rose. */
static uint8_t en_at_marker_rise;       /* EN pins when PE7 rose. */
static HangKind hang;
static jmp_buf hang_exit;

void robot_fi_port_marker(bool high)
{
    if (high && !marker_high) {
        ++marker_rise_count;
        refresh_at_marker_rise = rig.wdg_refresh_count;
        trace_at_marker_rise = rig.trace_count;
        en_at_marker_rise = rig.hw.en_mask;
    }
    marker_high = high;
}

/* On the board these never return. The tests jump back to the test instead. */
_Noreturn void robot_fi_port_freeze_task(void)
{
    hang = HANG_FREEZE;
    longjmp(hang_exit, 1);
}

_Noreturn void robot_fi_port_hang_irq_off(void)
{
    hang = HANG_IRQ_OFF;
    longjmp(hang_exit, 1);
}

static uint32_t now_ms;

/* One motor-task cycle in the same order as main.c: probe step, then cycle end.
 * Returns true if the cycle ended in a hang (the task would never continue). */
static bool cycle(void)
{
    now_ms += 10U;
    if (setjmp(hang_exit) != 0) return true;
    robot_g0_probe_poll(now_ms);
    robot_fault_inject_cycle_end();
    return false;
}

static void start(uint32_t scenario, bool arm_probe)
{
    hardware_test_init(&rig);
    faultInjectProbe.scenario = scenario;
    faultInjectProbe.arm = ROBOT_FI_ARM_KEY;
    if (arm_probe) g0Probe.arm = ROBOT_G0_ARM_KEY;
}

static int unarmed_feeds_every_cycle(void)
{
    uint32_t i;
    hardware_test_init(&rig);
    for (i = 0; i < 20U; ++i) CHECK(!cycle());
    CHECK(rig.wdg_refresh_count == 20U);
    CHECK(faultInjectProbe.state == ROBOT_FI_IDLE && marker_rise_count == 0U);
    CHECK(!marker_high && rig.hw.en_mask == 0U);
    return 0;
}

static int bad_scenario_fails_safe(void)
{
    uint32_t i;
    start(ROBOT_FI_SCENARIO_COUNT, false);
    for (i = 0; i < 5U; ++i) CHECK(!cycle());
    CHECK(faultInjectProbe.state == ROBOT_FI_FAILED && faultInjectProbe.arm == 0U);
    CHECK(rig.wdg_refresh_count == 5U && marker_rise_count == 0U);
    return 0;
}

static int healthy_disabled(void)
{
    uint32_t i;
    start(ROBOT_FI_SCENARIO_HEALTHY_DISABLED, false);
    for (i = 0; i < ROBOT_FI_HEALTHY_CYCLES + 10U; ++i) {
        CHECK(!cycle());
        CHECK(rig.hw.en_mask == 0U); /* Outputs stay DISABLED the whole time. */
        CHECK(rig.wdg_refresh_count == i + 1U); /* Fed in every healthy cycle. */
    }
    CHECK(faultInjectProbe.state == ROBOT_FI_DONE && faultInjectProbe.arm == 0U);
    CHECK(marker_rise_count == 1U && !marker_high); /* PE7 High only while running. */
    CHECK(!robot_hw_fault_latched());
    return 0;
}

static int healthy_needs_disabled(void)
{
    uint32_t i;
    start(ROBOT_FI_SCENARIO_HEALTHY_DISABLED, true); /* Probe drives: not DISABLED. */
    for (i = 0; i < 30U; ++i) CHECK(!cycle());
    CHECK(faultInjectProbe.state == ROBOT_FI_FAILED && !marker_high);
    CHECK(rig.wdg_refresh_count == 30U);
    return 0;
}

static int hang_needs_drive(void)
{
    uint32_t i;
    start(ROBOT_FI_SCENARIO_TASK_FREEZE, false); /* G0 probe not armed. */
    for (i = 0; i < ROBOT_FI_WAIT_DRIVE_CYCLES + 5U; ++i) CHECK(!cycle());
    CHECK(faultInjectProbe.state == ROBOT_FI_FAILED && hang == HANG_NONE);
    CHECK(marker_rise_count == 0U && rig.wdg_refresh_count == i);
    return 0;
}

/* Shared check for the two hang scenarios that stop the task for good. */
static int hang_scenario(uint32_t scenario, HangKind expected)
{
    uint32_t i, refresh_before = 0U;
    bool hung = false;
    start(scenario, true);
    for (i = 0; i < 100U && !hung; ++i) {
        refresh_before = rig.wdg_refresh_count;
        hung = cycle();
    }
    CHECK(hung && hang == expected);
    CHECK(faultInjectProbe.state == ROBOT_FI_TRIGGERED);
    /* The hang cycle is the last healthy one: it fed the watchdog, then PE7 rose. */
    CHECK(rig.wdg_refresh_count == refresh_before + 1U);
    CHECK(marker_rise_count == 1U && refresh_at_marker_rise == rig.wdg_refresh_count);
    CHECK(en_at_marker_rise == 15U); /* Both wheels drove when the hang started. */
    CHECK(!robot_hw_fault_latched()); /* Only the IWDG reset can end this state. */
    return 0;
}

static int task_freeze(void) { return hang_scenario(ROBOT_FI_SCENARIO_TASK_FREEZE, HANG_FREEZE); }
static int irq_off(void) { return hang_scenario(ROBOT_FI_SCENARIO_IRQ_OFF, HANG_IRQ_OFF); }

static int missing_refresh(void)
{
    uint32_t i, refresh_at_trigger;
    start(ROBOT_FI_SCENARIO_MISSING_REFRESH, true);
    for (i = 0; i < 100U && faultInjectProbe.state != ROBOT_FI_NO_REFRESH; ++i) CHECK(!cycle());
    CHECK(faultInjectProbe.state == ROBOT_FI_NO_REFRESH);
    refresh_at_trigger = rig.wdg_refresh_count;
    CHECK(marker_rise_count == 1U && refresh_at_marker_rise == refresh_at_trigger);
    CHECK(en_at_marker_rise == 15U);
    /* Unlike one skipped refresh (the old draft), feeding never comes back.
     * 30 cycles = 300 ms, longer than the slowest IWDG timeout (about 151 ms). */
    for (i = 0; i < 30U; ++i) CHECK(!cycle());
    CHECK(rig.wdg_refresh_count == refresh_at_trigger);
    CHECK(faultInjectProbe.cycle > 30U);
    return 0;
}

static void cycles_until_fatal(void *argument)
{
    uint32_t i;
    (void)argument;
    for (i = 0; i < 2000U; ++i) (void)cycle();
}

static int detected_fatal(void)
{
    uint32_t refresh_before;
    start(ROBOT_FI_SCENARIO_DETECTED_FATAL, true);
    CHECK(hardware_test_run_callback(&rig, cycles_until_fatal, NULL));
    refresh_before = rig.wdg_refresh_count;
    CHECK(robot_hw_fault_latched() && rig.hw.en_mask == 0U);
    CHECK(marker_rise_count == 1U && en_at_marker_rise == 15U);
    CHECK(refresh_at_marker_rise == refresh_before); /* No feed in the fault cycle. */
    /* After PE7: the EN inhibit (one register write, recorded once per wheel) and
     * the fatal halt, and NO timer commit or wait. */
    CHECK(rig.trace_count == trace_at_marker_rise + 3U);
    CHECK(rig.trace[trace_at_marker_rise].kind == HW_TEST_INHIBIT);
    CHECK(rig.trace[trace_at_marker_rise + 1U].kind == HW_TEST_INHIBIT);
    CHECK(rig.trace[trace_at_marker_rise + 2U].kind == HW_TEST_FATAL);
    robot_hw_wdg_refresh(); /* Even a stray call must not feed after the fault. */
    CHECK(rig.wdg_refresh_count == refresh_before);
    return 0;
}

static int staging_fault_marks_origin(void)
{
    uint32_t i;
    hardware_test_init(&rig);
    g0Probe.run_fault = 1U;
    g0Probe.arm = ROBOT_G0_ARM_KEY;
    CHECK(hardware_test_run_callback(&rig, cycles_until_fatal, NULL));
    CHECK(robot_hw_fault_latched() && rig.hw.en_mask == 0U);
    CHECK(g0Probe.state == ROBOT_G0_FAULT_PENDING && marker_rise_count == 1U);
    /* Step 10 asks for BRAKE, so the first timer commit is the SAFE (zero PWM)
     * commit of the LEFT wheel. PE7 rose right after it, and no RIGHT commit and
     * no EN enable followed: the fatal path did not wait for the second timer. */
    CHECK(trace_at_marker_rise > 0U);
    CHECK(rig.trace[trace_at_marker_rise - 1U].kind == HW_TEST_SAFE_COMMIT);
    CHECK(rig.trace[trace_at_marker_rise - 1U].wheel == ROBOT_WHEEL_LEFT);
    for (i = trace_at_marker_rise; i < rig.trace_count; ++i) {
        CHECK(rig.trace[i].kind != HW_TEST_SAFE_COMMIT);
        CHECK(rig.trace[i].kind != HW_TEST_DRIVE_COMMIT);
        CHECK(rig.trace[i].kind != HW_TEST_ENABLE);
    }
    CHECK(rig.trace[rig.trace_count - 1U].kind == HW_TEST_FATAL);
    return 0;
}

int main(int argc, char **argv)
{
    static const struct { const char *name; int (*run)(void); } cases[] = {
        {"unarmed_feeds_every_cycle", unarmed_feeds_every_cycle},
        {"bad_scenario_fails_safe", bad_scenario_fails_safe},
        {"healthy_disabled", healthy_disabled},
        {"healthy_needs_disabled", healthy_needs_disabled},
        {"hang_needs_drive", hang_needs_drive},
        {"task_freeze", task_freeze},
        {"irq_off", irq_off},
        {"missing_refresh", missing_refresh},
        {"detected_fatal", detected_fatal},
        {"staging_fault_marks_origin", staging_fault_marks_origin}
    };
    size_t i;
    if (argc != 2) return 2;
    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        if (strcmp(argv[1], cases[i].name) == 0) return cases[i].run();
    }
    return 2;
}
