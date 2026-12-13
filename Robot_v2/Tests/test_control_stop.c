#include "control_test_adapter.h"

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

static bool same_state(const RobotControl *a, const RobotControl *b)
{
    unsigned i;
    if (a->state != b->state || a->reason != b->reason) return false;
    for (i = 0; i < ROBOT_WHEEL_COUNT; ++i) {
        const RobotActuatorState *x = &a->outputs.wheel[i];
        const RobotActuatorState *y = &b->outputs.wheel[i];
        if (x->mode != y->mode || x->demand_percent != y->demand_percent
            || x->enable_requested != y->enable_requested
            || x->brake_requested != y->brake_requested
            || x->fault_reason != y->fault_reason) return false;
    }
    return true;
}

static ControlTestBatch stop_batch(void)
{
    ControlTestBatch b = {0};
    b.stop_present = true;
    b.stop_valid = true;
    return b;
}

static ControlTestBatch move_batch(void)
{
    ControlTestBatch b = {0};
    b.move_present = true;
    b.move_valid = true;
    b.move_fresh = true;
    b.demand = (RobotDriveDemand){25, -40};
    return b;
}

static int boot_disabled(void)
{
    ControlTestRig r;
    control_test_init(&r);
    CHECK(r.control.state == ROBOT_CONTROL_INIT_DISABLED && is_disabled(&r));
    CHECK(r.drive_apply_count == 0U);
    CHECK(control_test_ready(&r) == ROBOT_CONTROL_ACCEPTED);
    CHECK(r.control.state == ROBOT_CONTROL_READY_DISABLED && is_disabled(&r));
    CHECK(r.drive_apply_count == 0U);
    return 0;
}

static int reject_before_ready(void)
{
    ControlTestRig r;
    ControlTestBatch b = stop_batch();
    RobotControl before;
    control_test_init(&r);
    before = r.control;
    CHECK(control_test_cycle(&r, &b) == ROBOT_CONTROL_REJECTED_NOT_READY);
    CHECK(same_state(&r.control, &before) && is_disabled(&r));
    b = move_batch();
    CHECK(control_test_cycle(&r, &b) == ROBOT_CONTROL_REJECTED_NOT_READY);
    CHECK(same_state(&r.control, &before) && r.drive_apply_count == 0U);
    return 0;
}

static int stop_before_move(void)
{
    ControlTestRig r;
    ControlTestBatch b = stop_batch();
    control_test_init(&r);
    CHECK(control_test_ready(&r) == ROBOT_CONTROL_ACCEPTED);
    CHECK(control_test_cycle(&r, &b) == ROBOT_CONTROL_ACCEPTED);
    CHECK(is_braking(&r) && r.drive_apply_count == 0U);
    return 0;
}

static int stop_from_drive(void)
{
    ControlTestRig r;
    ControlTestBatch b = stop_batch();
    uint32_t drive_count;
    control_test_init(&r);
    control_test_seed_drive(&r, 30, -20);
    CHECK(r.control.state == ROBOT_CONTROL_DRIVE);
    drive_count = r.drive_apply_count;
    CHECK(control_test_cycle(&r, &b) == ROBOT_CONTROL_ACCEPTED);
    CHECK(is_braking(&r) && r.drive_apply_count == drive_count);
    return 0;
}

static int repeated_stop(void)
{
    ControlTestRig r;
    ControlTestBatch b = stop_batch();
    unsigned i;
    control_test_init(&r);
    CHECK(control_test_ready(&r) == ROBOT_CONTROL_ACCEPTED);
    for (i = 0; i < 20U; ++i) {
        CHECK(control_test_cycle(&r, &b) == ROBOT_CONTROL_ACCEPTED);
        CHECK(is_braking(&r) && r.drive_apply_count == 0U);
    }
    return 0;
}

static int persistent_brake(void)
{
    ControlTestRig r;
    ControlTestBatch b = stop_batch();
    control_test_init(&r);
    CHECK(control_test_ready(&r) == ROBOT_CONTROL_ACCEPTED);
    CHECK(control_test_cycle(&r, &b) == ROBOT_CONTROL_ACCEPTED);
    r.hw.tick_ms = UINT32_MAX - 10U;
    fake_robot_hw_advance(&r.hw, 60001U);
    b = (ControlTestBatch){0};
    b.expiry = true;
    b.link_loss = true;
    (void)control_test_cycle(&r, &b);
    CHECK(is_braking(&r) && r.drive_apply_count == 0U);
    b = (ControlTestBatch){0};
    b.reconnect = true;
    (void)control_test_cycle(&r, &b);
    CHECK(is_braking(&r) && r.drive_apply_count == 0U);
    return 0;
}

static int fresh_move_exits_brake(void)
{
    ControlTestRig r;
    ControlTestBatch b = stop_batch();
    control_test_init(&r);
    CHECK(control_test_ready(&r) == ROBOT_CONTROL_ACCEPTED);
    CHECK(control_test_cycle(&r, &b) == ROBOT_CONTROL_ACCEPTED);
    b = move_batch();
    b.move_fresh = false;
    CHECK(control_test_cycle(&r, &b) == ROBOT_CONTROL_REJECTED_INVALID);
    CHECK(is_braking(&r));
    b.move_fresh = true; /* New validated command, never a replay. */
    CHECK(control_test_cycle(&r, &b) == ROBOT_CONTROL_ACCEPTED);
    CHECK(r.control.state == ROBOT_CONTROL_DRIVE);
    CHECK(r.control.outputs.wheel[0].demand_percent == 25);
    CHECK(r.control.outputs.wheel[1].demand_percent == -40);
    CHECK(r.control.outputs.wheel[0].mode == ROBOT_MOTOR_FORWARD);
    CHECK(r.control.outputs.wheel[1].mode == ROBOT_MOTOR_REVERSE);
    CHECK(!r.control.outputs.wheel[0].brake_requested);
    CHECK(!r.control.outputs.wheel[1].brake_requested);
    CHECK(r.drive_apply_count > 0U);
    return 0;
}

static int invalid_preserves_state(void)
{
    ControlTestRig r;
    RobotControl before;
    FakeRobotHw hw_before;
    ControlTestBatch b = move_batch();
    unsigned i;
    control_test_init(&r);
    CHECK(control_test_ready(&r) == ROBOT_CONTROL_ACCEPTED);
    before = r.control;
    hw_before = r.hw;
    for (i = 0; i < 3U; ++i) {
        b = move_batch();
        if (i == 0U) b.demand.left_percent = -101;
        if (i == 1U) b.demand.right_percent = 101;
        if (i == 2U) { b = stop_batch(); b.stop_valid = false; }
        CHECK(control_test_cycle(&r, &b) == ROBOT_CONTROL_REJECTED_INVALID);
        CHECK(same_state(&before, &r.control));
        CHECK(r.hw.en_mask == hw_before.en_mask && r.drive_apply_count == 0U);
        CHECK(memcmp(r.hw.pwm_applied, hw_before.pwm_applied,
                     sizeof(r.hw.pwm_applied)) == 0);
        CHECK(memcmp(r.hw.pwm_pending, hw_before.pwm_pending,
                     sizeof(r.hw.pwm_pending)) == 0);
    }
    return 0;
}

static int fatal_wins(void)
{
    ControlTestRig r;
    ControlTestBatch b = move_batch();
    control_test_init(&r);
    control_test_seed_drive(&r, 10, 10);
    b.fatal = true; b.stop_present = true; b.stop_valid = true; b.expiry = true;
    (void)control_test_cycle(&r, &b);
    CHECK(r.fatal_latched && r.control.state == ROBOT_CONTROL_FAULT_DISABLED);
    CHECK(is_disabled(&r));
    CHECK(control_test_ready(&r) == ROBOT_CONTROL_REJECTED_FAULT);
    b = stop_batch();
    CHECK(control_test_cycle(&r, &b) == ROBOT_CONTROL_REJECTED_FAULT);
    CHECK(is_disabled(&r));
    return 0;
}

static int stop_wins(void)
{
    ControlTestRig r;
    ControlTestBatch b = move_batch();
    uint32_t count;
    control_test_init(&r);
    control_test_seed_drive(&r, 10, 10);
    count = r.drive_apply_count;
    b.stop_present = true; b.stop_valid = true; b.expiry = true;
    CHECK(control_test_cycle(&r, &b) == ROBOT_CONTROL_ACCEPTED);
    CHECK(is_braking(&r) && r.drive_apply_count == count);
    return 0;
}

static int expiry_wins(void)
{
    ControlTestRig r;
    ControlTestBatch b = move_batch();
    uint32_t count;
    control_test_init(&r);
    control_test_seed_drive(&r, 10, 10);
    count = r.drive_apply_count;
    b.expiry = true;
    (void)control_test_cycle(&r, &b);
    CHECK(r.control.state == ROBOT_CONTROL_LINK_DISABLED && is_disabled(&r));
    CHECK(r.drive_apply_count == count);
    return 0;
}

static int invalid_stop_does_not_mask_move(void)
{
    ControlTestRig r;
    ControlTestBatch b = move_batch();
    control_test_init(&r);
    CHECK(control_test_ready(&r) == ROBOT_CONTROL_ACCEPTED);
    b.stop_present = true; b.stop_valid = false;
    CHECK(control_test_cycle(&r, &b) == ROBOT_CONTROL_ACCEPTED);
    CHECK(r.control.state == ROBOT_CONTROL_DRIVE);
    CHECK(r.control.outputs.wheel[0].demand_percent == 25);
    CHECK(r.control.outputs.wheel[1].demand_percent == -40);
    return 0;
}

static int pre_ready_stop(void)
{
    ControlTestRig r;
    ControlTestBatch b = stop_batch();
    RobotControl before;
    control_test_init(&r);
    before = r.control;
    CHECK(control_test_cycle(&r, &b) == ROBOT_CONTROL_REJECTED_NOT_READY);
    CHECK(same_state(&r.control, &before) && is_disabled(&r));
    return 0;
}

static int readiness_preserves_brake(void)
{
    ControlTestRig r;
    ControlTestBatch b = stop_batch();
    control_test_init(&r);
    CHECK(control_test_ready(&r) == ROBOT_CONTROL_ACCEPTED);
    CHECK(control_test_ready(&r) == ROBOT_CONTROL_ACCEPTED);
    CHECK(control_test_cycle(&r, &b) == ROBOT_CONTROL_ACCEPTED);
    CHECK(control_test_ready(&r) == ROBOT_CONTROL_REJECTED_INVALID);
    CHECK(is_braking(&r) && r.drive_apply_count == 0U);
    return 0;
}

static int snapshot_copy(void)
{
    ControlTestRig r;
    RobotControl copy;
    ControlTestBatch b = stop_batch();
    control_test_init(&r);
    CHECK(control_test_ready(&r) == ROBOT_CONTROL_ACCEPTED);
    CHECK(control_test_cycle(&r, &b) == ROBOT_CONTROL_ACCEPTED);
    robot_control_copy_state(&r.control, &copy);
    CHECK(same_state(&r.control, &copy));
    copy.outputs.wheel[0].demand_percent = 99;
    CHECK(r.control.outputs.wheel[0].demand_percent == 0);
    return 0;
}

static int stop_hw_failure(void)
{
    ControlTestRig r;
    ControlTestBatch b = stop_batch();
    control_test_init(&r);
    CHECK(control_test_ready(&r) == ROBOT_CONTROL_ACCEPTED);
    r.hardware.fail_commit = true;
    CHECK(control_test_cycle(&r, &b) == ROBOT_CONTROL_HARDWARE_FAILURE);
    CHECK(r.control.state == ROBOT_CONTROL_FAULT_DISABLED && is_disabled(&r));
    CHECK(r.control.reason == ROBOT_FAULT_RESOURCE);
    r.hardware.fail_commit = false;
    CHECK(control_test_ready(&r) == ROBOT_CONTROL_REJECTED_FAULT);
    CHECK(control_test_cycle(&r, &b) == ROBOT_CONTROL_REJECTED_FAULT);
    CHECK(is_disabled(&r));
    return 0;
}

static int latched_fault_rejected(void)
{
    ControlTestRig r;
    ControlTestBatch b = stop_batch();
    RobotActuatorPair brake = {0};
    unsigned i;
    control_test_init(&r);
    for (i = 0; i < ROBOT_WHEEL_COUNT; ++i) {
        brake.wheel[i].mode = ROBOT_MOTOR_BRAKE;
        brake.wheel[i].enable_requested = true;
        brake.wheel[i].brake_requested = true;
    }
    r.hardware.inject_fault = HW_TEST_FAULT_BEFORE_ENABLE;
    CHECK(hardware_test_apply(&r.hardware, &brake) == ROBOT_HW_FAULT_LATCHED);
    CHECK(control_test_ready(&r) == ROBOT_CONTROL_REJECTED_FAULT);
    CHECK(control_test_cycle(&r, &b) == ROBOT_CONTROL_REJECTED_FAULT);
    CHECK(r.fatal_latched && r.control.state == ROBOT_CONTROL_FAULT_DISABLED);
    CHECK(is_disabled(&r));
    return 0;
}

int main(int argc, char **argv)
{
    static const struct { const char *name; int (*run)(void); } cases[] = {
        {"boot_disabled", boot_disabled}, {"reject_before_ready", reject_before_ready},
        {"stop_before_move", stop_before_move}, {"stop_from_drive", stop_from_drive},
        {"repeated_stop", repeated_stop}, {"persistent_brake", persistent_brake},
        {"fresh_move_exits_brake", fresh_move_exits_brake},
        {"invalid_preserves_state", invalid_preserves_state},
        {"fatal_wins", fatal_wins}, {"stop_wins", stop_wins},
        {"expiry_wins", expiry_wins},
        {"invalid_stop_does_not_mask_move", invalid_stop_does_not_mask_move},
        {"pre_ready_stop", pre_ready_stop},
        {"readiness_preserves_brake", readiness_preserves_brake},
        {"snapshot_copy", snapshot_copy}, {"stop_hw_failure", stop_hw_failure},
        {"latched_fault_rejected", latched_fault_rejected}
    };
    size_t i;
    if (argc != 2) return 2;
    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        if (strcmp(argv[1], cases[i].name) == 0) {
            if (!control_test_adapter_available()) {
                fputs("Control implementation adapter missing: intentional T012 RED; "
                      "not a passing control test.\n", stderr);
                return 1;
            }
            if (!control_test_case_available(cases[i].name)) {
                fputs("Control scenario capability missing: intentional RED; "
                      "requires later MOVE/link/priority implementation.\n", stderr);
                return 1;
            }
            return cases[i].run();
        }
    }
    return 2;
}
