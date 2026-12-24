#include "hardware_test_adapter.h"
#include "robot_g0_pair_probe.h"
#include <stdio.h>
#include <string.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr,"line %d: %s\n",__LINE__,#c); return 1; } } while (0)

static int unarmed(void)
{
    HardwareTestRig r;
    hardware_test_init(&r);
    robot_g0_probe_poll(0U);
    robot_g0_probe_poll(999U);
    CHECK(g0Probe.state == ROBOT_G0_WAIT && r.trace_count == 0U && r.hw.en_mask == 0U);
    g0Probe.run_fault = 2U;
    g0Probe.arm = ROBOT_G0_ARM_KEY;
    robot_g0_probe_poll(1000U);
    CHECK(g0Probe.state == ROBOT_G0_FAILED && r.hw.en_mask == 0U);
    return 0;
}

static int sequence(void)
{
    HardwareTestRig r;
    const unsigned masks[] = {0U,15U,15U,15U,15U,15U,12U,0U,15U,15U,0U};
    uint32_t i, count_after_brake = 0U;
    hardware_test_init(&r);
    g0Probe.arm = ROBOT_G0_ARM_KEY;
    robot_g0_probe_poll(0U);
    for (i = 1U; i <= 10U; ++i) {
        robot_g0_probe_poll(i * 100U);
        CHECK(r.hw.en_mask == masks[i]);
        CHECK(!r.trace_overflow);
        CHECK(!(r.hw.pwm_applied[0][0] && r.hw.pwm_applied[0][1]));
        CHECK(!(r.hw.pwm_applied[1][0] && r.hw.pwm_applied[1][1]));
        if (i == 2U) count_after_brake = r.trace_count;
        if (i == 3U) CHECK(r.trace_count == count_after_brake);
    }
    CHECK(g0Probe.state == ROBOT_G0_DONE && g0Probe.arm == 0U);
    i = r.trace_count;
    g0Probe.arm = ROBOT_G0_ARM_KEY;
    robot_g0_probe_poll(1200U);
    CHECK(r.trace_count == i && r.hw.en_mask == 0U); /* No auto-repeat/re-arm. */
    return 0;
}

static int abort_run(void)
{
    HardwareTestRig r;
    hardware_test_init(&r);
    g0Probe.arm = ROBOT_G0_ARM_KEY;
    robot_g0_probe_poll(0U);
    robot_g0_probe_poll(100U);
    CHECK(r.hw.en_mask == 15U);
    g0Probe.arm = 0U;
    robot_g0_probe_poll(110U);
    CHECK(g0Probe.state == ROBOT_G0_ABORTED && r.hw.en_mask == 0U);
    return 0;
}

static int timeout_run(void)
{
    HardwareTestRig r;
    hardware_test_init(&r);
    g0Probe.arm = ROBOT_G0_ARM_KEY;
    robot_g0_probe_poll(0U);
    robot_g0_probe_poll(100U);
    robot_g0_probe_poll(351U);
    CHECK(g0Probe.state == ROBOT_G0_FAILED && r.hw.en_mask == 0U);
    return 0;
}

static int tick_wrap(void)
{
    HardwareTestRig r;
    hardware_test_init(&r);
    g0Probe.arm = ROBOT_G0_ARM_KEY;
    robot_g0_probe_poll(UINT32_MAX - 50U);
    robot_g0_probe_poll(49U);
    CHECK(g0Probe.step == 1U && r.hw.en_mask == 15U);
    return 0;
}

static void poll_callback(void *argument) { robot_g0_probe_poll(*(uint32_t *)argument); }
static int fault_run(void)
{
    HardwareTestRig r;
    uint32_t now;
    hardware_test_init(&r);
    g0Probe.arm = ROBOT_G0_ARM_KEY;
    g0Probe.run_fault = 1U;
    robot_g0_probe_poll(0U);
    for (now = 100U; now < 1000U; now += 100U) robot_g0_probe_poll(now);
    CHECK(hardware_test_run_callback(&r, poll_callback, &now));
    CHECK(robot_hw_fault_latched() && r.hw.en_mask == 0U);
    CHECK(g0Probe.state == ROBOT_G0_FAULT_PENDING && !r.trace_overflow);
    CHECK(r.trace[r.trace_count-1U].kind == HW_TEST_FATAL);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc != 2) return 2;
    if (strcmp(argv[1],"unarmed") == 0) return unarmed();
    if (strcmp(argv[1],"sequence") == 0) return sequence();
    if (strcmp(argv[1],"abort") == 0) return abort_run();
    if (strcmp(argv[1],"timeout") == 0) return timeout_run();
    if (strcmp(argv[1],"tick_wrap") == 0) return tick_wrap();
    if (strcmp(argv[1],"fault") == 0) return fault_run();
    return 2;
}
