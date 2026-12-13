#include "control_test_adapter.h"

#include <limits.h>
#include <stdio.h>
#include <string.h>

#define CHECK(c) do { if (!(c)) { \
    fprintf(stderr, "line %d: %s\n", __LINE__, #c); return 1; \
} } while (0)

static bool is_disabled(const ControlTestRig *rig)
{
    unsigned i;
    for (i = 0; i < ROBOT_WHEEL_COUNT; ++i) {
        const RobotActuatorState *w = &rig->control.outputs.wheel[i];
        if (w->mode != ROBOT_MOTOR_DISABLED || w->demand_percent != 0
            || w->enable_requested || w->brake_requested) return false;
    }
    return rig->hw.en_mask == 0U;
}

static bool is_braking(const ControlTestRig *rig)
{
    unsigned i;
    for (i = 0; i < ROBOT_WHEEL_COUNT; ++i) {
        const RobotActuatorState *w = &rig->control.outputs.wheel[i];
        if (w->mode != ROBOT_MOTOR_BRAKE || w->demand_percent != 0
            || !w->enable_requested || !w->brake_requested
            || w->fault_reason != ROBOT_FAULT_NONE
            || rig->hw.pwm_applied[i][0] != 0U
            || rig->hw.pwm_applied[i][1] != 0U) return false;
    }
    return rig->control.state == ROBOT_CONTROL_BRAKE && rig->hw.en_mask == 15U;
}

/* Lease of 500 ms must expire: DRIVE transitions to LINK_DISABLED. */
static int move_lease_expires(void)
{
    ControlTestRig r;
    control_test_init(&r);
    CHECK(control_test_ready(&r) == ROBOT_CONTROL_ACCEPTED);
    control_test_seed_drive(&r, 30, -20);
    CHECK(r.control.state == ROBOT_CONTROL_DRIVE);
    fake_robot_hw_advance(&r.hardware.hw, ROBOT_CONTROL_MOVE_LEASE_MS + 1U);
    control_test_tick(&r, r.hardware.hw.tick_ms);
    CHECK(r.control.state == ROBOT_CONTROL_LINK_DISABLED);
    CHECK(is_disabled(&r));
    CHECK(r.control.reason == ROBOT_FAULT_TIMEOUT);
    return 0;
}

/* BRAKE must not be disturbed by lease expiry tick. */
static int brake_survives_expiry(void)
{
    ControlTestRig r;
    ControlTestBatch b = {0};
    control_test_init(&r);
    CHECK(control_test_ready(&r) == ROBOT_CONTROL_ACCEPTED);
    b.stop_present = true; b.stop_valid = true;
    CHECK(control_test_cycle(&r, &b) == ROBOT_CONTROL_ACCEPTED);
    CHECK(is_braking(&r));
    fake_robot_hw_advance(&r.hardware.hw, ROBOT_CONTROL_MOVE_LEASE_MS + 1U);
    control_test_tick(&r, r.hardware.hw.tick_ms);
    CHECK(is_braking(&r) && r.control.state == ROBOT_CONTROL_BRAKE);
    return 0;
}

/* BRAKE must not be disturbed by a link-loss event. */
static int brake_survives_link_loss(void)
{
    ControlTestRig r;
    ControlTestBatch b = {0};
    control_test_init(&r);
    CHECK(control_test_ready(&r) == ROBOT_CONTROL_ACCEPTED);
    b.stop_present = true; b.stop_valid = true;
    CHECK(control_test_cycle(&r, &b) == ROBOT_CONTROL_ACCEPTED);
    CHECK(is_braking(&r));
    control_test_link_loss(&r);
    CHECK(is_braking(&r) && r.control.state == ROBOT_CONTROL_BRAKE);
    return 0;
}

/* Link loss from DRIVE must transition to LINK_DISABLED. */
static int link_loss_from_drive(void)
{
    ControlTestRig r;
    control_test_init(&r);
    CHECK(control_test_ready(&r) == ROBOT_CONTROL_ACCEPTED);
    control_test_seed_drive(&r, 30, -20);
    CHECK(r.control.state == ROBOT_CONTROL_DRIVE);
    control_test_link_loss(&r);
    CHECK(r.control.state == ROBOT_CONTROL_LINK_DISABLED);
    CHECK(is_disabled(&r));
    CHECK(r.control.reason == ROBOT_FAULT_LINK);
    return 0;
}

/* Lease expiry must work correctly with uint32_t wraparound. */
static int tick_wrap_lease(void)
{
    ControlTestRig r;
    control_test_init(&r);
    CHECK(control_test_ready(&r) == ROBOT_CONTROL_ACCEPTED);
    control_test_seed_drive(&r, 30, -20);
    CHECK(r.control.state == ROBOT_CONTROL_DRIVE);
    r.control.lease_accepted_ms = UINT32_MAX - 10U;
    /* now_ms = 501; age = 501 - (UINT32_MAX - 10) = 512 >= 500 via unsigned wrap. */
    control_test_tick(&r, 501U);
    CHECK(r.control.state == ROBOT_CONTROL_LINK_DISABLED);
    CHECK(is_disabled(&r));
    return 0;
}

/* Fatal latch detected on tick must set FAULT_DISABLED. */
static int fault_check_on_tick(void)
{
    ControlTestRig r;
    control_test_init(&r);
    CHECK(control_test_ready(&r) == ROBOT_CONTROL_ACCEPTED);
    control_test_seed_drive(&r, 30, -20);
    CHECK(r.control.state == ROBOT_CONTROL_DRIVE);
    hardware_test_trigger_fatal(&r.hardware);
    control_test_tick(&r, r.hardware.hw.tick_ms);
    CHECK(r.fatal_latched && r.control.state == ROBOT_CONTROL_FAULT_DISABLED);
    CHECK(is_disabled(&r));
    return 0;
}

/* robot_hw_wdg_refresh must succeed in READY_DISABLED without fault. */
static int wdg_refresh_no_fault(void)
{
    ControlTestRig r;
    control_test_init(&r);
    CHECK(control_test_ready(&r) == ROBOT_CONTROL_ACCEPTED);
    CHECK(r.control.state == ROBOT_CONTROL_READY_DISABLED);
    robot_hw_wdg_refresh(); /* Healthy DISABLED cycle: the watchdog must be fed. */
    CHECK(r.hardware.wdg_refresh_count == 1U);
    CHECK(!robot_hw_fault_latched());
    CHECK(r.control.state == ROBOT_CONTROL_READY_DISABLED);
    return 0;
}

/* robot_hw_wdg_refresh must be a no-op once a fatal latch is set. */
static int wdg_no_refresh_after_fatal(void)
{
    ControlTestRig r;
    control_test_init(&r);
    CHECK(control_test_ready(&r) == ROBOT_CONTROL_ACCEPTED);
    hardware_test_trigger_fatal(&r.hardware);
    CHECK(robot_hw_fault_latched()); /* Fatal latch confirmed. */
    robot_hw_wdg_refresh(); /* Must check latch and skip port call. */
    CHECK(r.hardware.wdg_refresh_count == 0U); /* No feed after a fatal fault. */
    CHECK(robot_hw_fault_latched()); /* Latch must not be cleared by refresh. */
    return 0;
}

/* robot_hw_wdg_refresh must succeed in BRAKE state. */
static int wdg_refresh_in_brake(void)
{
    ControlTestRig r;
    ControlTestBatch b = {0};
    control_test_init(&r);
    CHECK(control_test_ready(&r) == ROBOT_CONTROL_ACCEPTED);
    b.stop_present = true; b.stop_valid = true;
    CHECK(control_test_cycle(&r, &b) == ROBOT_CONTROL_ACCEPTED);
    CHECK(r.control.state == ROBOT_CONTROL_BRAKE);
    robot_hw_wdg_refresh(); /* BRAKE is healthy; refresh must succeed. */
    CHECK(r.hardware.wdg_refresh_count == 1U);
    CHECK(!robot_hw_fault_latched());
    CHECK(r.control.state == ROBOT_CONTROL_BRAKE);
    return 0;
}

/* robot_control_init must reset state to INIT_DISABLED. */
static int control_reinit_clears_state(void)
{
    ControlTestRig r;
    control_test_init(&r);
    CHECK(control_test_ready(&r) == ROBOT_CONTROL_ACCEPTED);
    control_test_seed_drive(&r, 30, -20);
    CHECK(r.control.state == ROBOT_CONTROL_DRIVE);
    robot_control_init(&r.control);
    CHECK(r.control.state == ROBOT_CONTROL_INIT_DISABLED);
    CHECK(r.control.lease_accepted_ms == 0U);
    return 0;
}

int main(int argc, char **argv)
{
    static const struct { const char *name; int (*run)(void); } cases[] = {
        {"move_lease_expires", move_lease_expires},
        {"brake_survives_expiry", brake_survives_expiry},
        {"brake_survives_link_loss", brake_survives_link_loss},
        {"link_loss_from_drive", link_loss_from_drive},
        {"tick_wrap_lease", tick_wrap_lease},
        {"fault_check_on_tick", fault_check_on_tick},
        {"control_reinit_clears_state", control_reinit_clears_state},
        {"wdg_refresh_no_fault", wdg_refresh_no_fault},
        {"wdg_no_refresh_after_fatal", wdg_no_refresh_after_fatal},
        {"wdg_refresh_in_brake", wdg_refresh_in_brake}
    };
    size_t i;
    if (argc != 2) return 2;
    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        if (strcmp(argv[1], cases[i].name) == 0) {
            if (!control_test_adapter_available()) {
                fputs("Control implementation adapter missing: intentional RED.\n",
                      stderr);
                return 1;
            }
            if (!control_test_case_available(cases[i].name)) {
                fputs("Control fault scenario capability missing: intentional RED; "
                      "requires T020 tick/link/lease implementation.\n", stderr);
                return 1;
            }
            return cases[i].run();
        }
    }
    return 2;
}
