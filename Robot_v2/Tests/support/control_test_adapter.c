#include "control_test_adapter.h"

#include <stdlib.h>
#include <string.h>

void control_test_observe(ControlTestRig *rig)
{
    uint32_t i;
    for (i = rig->observed_trace_count; i < rig->hardware.trace_count; ++i) {
        const HardwareTestEvent *e = &rig->hardware.trace[i];
        if (e->kind == HW_TEST_ENABLE
            && (e->outputs.pwm_applied[e->wheel][0] != 0U
                || e->outputs.pwm_applied[e->wheel][1] != 0U)) ++rig->drive_apply_count;
    }
    rig->observed_trace_count = rig->hardware.trace_count;
    rig->hw = rig->hardware.hw;
    rig->fatal_latched = robot_hw_fault_latched();
}

bool control_test_adapter_available(void) { return true; }
bool control_test_case_available(const char *name)
{
    static const char *supported[] = {
        /* T015 cases */
        "boot_disabled", "stop_before_move", "stop_from_drive", "repeated_stop",
        "pre_ready_stop", "readiness_preserves_brake", "snapshot_copy",
        "stop_hw_failure", "latched_fault_rejected",
        /* T020 cases also gating existing test_control_stop.c tests */
        "reject_before_ready", "persistent_brake", "fresh_move_exits_brake",
        "invalid_preserves_state", "fatal_wins", "stop_wins", "expiry_wins",
        "invalid_stop_does_not_mask_move",
        /* T018/T020 fault cases */
        "move_lease_expires", "brake_survives_expiry", "brake_survives_link_loss",
        "link_loss_from_drive", "tick_wrap_lease", "fault_check_on_tick",
        "control_reinit_clears_state",
        /* T023 WDG refresh logic cases */
        "wdg_refresh_no_fault", "wdg_no_refresh_after_fatal", "wdg_refresh_in_brake"
    };
    size_t i;
    for (i = 0; i < sizeof(supported) / sizeof(supported[0]); ++i) {
        if (strcmp(name, supported[i]) == 0) return true;
    }
    return false; /* Missing capabilities stay RED, never silently skipped. */
}

void control_test_init(ControlTestRig *rig)
{
    memset(rig, 0, sizeof(*rig));
    hardware_test_init(&rig->hardware);
    robot_control_init(&rig->control);
    control_test_observe(rig);
}

RobotControlResult control_test_ready(ControlTestRig *rig)
{
    RobotControlResult result = robot_control_set_ready(&rig->control);
    control_test_observe(rig);
    return result;
}

static void trigger_fatal_action(void *arg)
{
    (void)arg;
    robot_hw_fatal_disable(ROBOT_FAULT_CPU_FAULT);
}

RobotControlResult control_test_cycle(ControlTestRig *rig, const ControlTestBatch *batch)
{
    RobotControlResult result = ROBOT_CONTROL_REJECTED_INVALID;
    bool stop_processed = false;
    bool blocked_by_disable = false;

    /* Priority: fatal > expiry/link > stop > move. */

    if (batch->fatal) {
        hardware_test_run_callback(&rig->hardware, trigger_fatal_action, NULL);
        robot_control_tick(&rig->control, rig->hardware.hw.tick_ms);
    }

    if (!robot_hw_fault_latched() && batch->expiry) {
        fake_robot_hw_advance(&rig->hardware.hw, ROBOT_CONTROL_MOVE_LEASE_MS + 1U);
        robot_control_tick(&rig->control, rig->hardware.hw.tick_ms);
        if (rig->control.state == ROBOT_CONTROL_LINK_DISABLED
            || rig->control.state == ROBOT_CONTROL_FAULT_DISABLED)
            blocked_by_disable = true;
    }

    if (!robot_hw_fault_latched()) {
        if (batch->link_loss) {
            robot_control_link_event(&rig->control, ROBOT_LINK_EVENT_LOSS);
            if (rig->control.state == ROBOT_CONTROL_LINK_DISABLED)
                blocked_by_disable = true;
        }
        if (batch->reconnect)
            robot_control_link_event(&rig->control, ROBOT_LINK_EVENT_RECONNECT);
    }

    /* Command dispatch: valid STOP first, then MOVE if no stop consumed the slot. */
    if (batch->stop_present && batch->stop_valid) {
        result = robot_control_stop(&rig->control);
        stop_processed = true;
    }

    if (batch->move_present && !stop_processed && !blocked_by_disable) {
        if (!batch->move_valid || !batch->move_fresh) {
            result = ROBOT_CONTROL_REJECTED_INVALID;
        } else if (batch->demand.left_percent < ROBOT_DEMAND_MIN_PERCENT
                   || batch->demand.left_percent > ROBOT_DEMAND_MAX_PERCENT
                   || batch->demand.right_percent < ROBOT_DEMAND_MIN_PERCENT
                   || batch->demand.right_percent > ROBOT_DEMAND_MAX_PERCENT) {
            result = ROBOT_CONTROL_REJECTED_INVALID;
        } else if (rig->control.state == ROBOT_CONTROL_INIT_DISABLED) {
            result = ROBOT_CONTROL_REJECTED_NOT_READY;
        } else if (robot_hw_fault_latched()
                   || rig->control.state == ROBOT_CONTROL_FAULT_DISABLED) {
            result = ROBOT_CONTROL_REJECTED_FAULT;
        } else {
            RobotActuatorPair pair = {0};
            RobotHwResult hw;
            const int16_t demands[ROBOT_WHEEL_COUNT] = {
                batch->demand.left_percent, batch->demand.right_percent
            };
            unsigned w;
            for (w = 0; w < ROBOT_WHEEL_COUNT; ++w) {
                pair.wheel[w].demand_percent = demands[w];
                pair.wheel[w].enable_requested = demands[w] != 0;
                pair.wheel[w].mode = demands[w] > 0 ? ROBOT_MOTOR_FORWARD
                                     : demands[w] < 0 ? ROBOT_MOTOR_REVERSE
                                     : ROBOT_MOTOR_DISABLED;
            }
            hw = robot_hw_apply_pair(&pair);
            if (hw != ROBOT_HW_OK) {
                result = ROBOT_CONTROL_HARDWARE_FAILURE;
            } else {
                rig->control.outputs = pair;
                rig->control.state = ROBOT_CONTROL_DRIVE;
                rig->control.reason = ROBOT_FAULT_NONE;
                rig->control.lease_accepted_ms = rig->hardware.hw.tick_ms;
                result = ROBOT_CONTROL_ACCEPTED;
            }
        }
    } else if (batch->stop_present && !batch->stop_valid && !stop_processed) {
        result = ROBOT_CONTROL_REJECTED_INVALID;
    }

    control_test_observe(rig);
    return result;
}

void control_test_seed_drive(ControlTestRig *rig, int16_t left, int16_t right)
{
    RobotActuatorPair pair = {0};
    int16_t demand[2] = {left, right};
    unsigned i;
    for (i = 0; i < ROBOT_WHEEL_COUNT; ++i) {
        pair.wheel[i].demand_percent = demand[i];
        pair.wheel[i].enable_requested = demand[i] != 0;
        pair.wheel[i].mode = demand[i] > 0 ? ROBOT_MOTOR_FORWARD
                             : demand[i] < 0 ? ROBOT_MOTOR_REVERSE : ROBOT_MOTOR_DISABLED;
    }
    if (hardware_test_apply(&rig->hardware, &pair) != ROBOT_HW_OK) abort();
    /* Explicit host fixture setup, not a production control MOVE shortcut. */
    rig->control.state = ROBOT_CONTROL_DRIVE;
    rig->control.outputs = pair;
    rig->control.reason = ROBOT_FAULT_NONE;
    rig->control.lease_accepted_ms = rig->hardware.hw.tick_ms;
    control_test_observe(rig);
}

void control_test_tick(ControlTestRig *rig, uint32_t now_ms)
{
    robot_control_tick(&rig->control, now_ms);
    control_test_observe(rig);
}

void control_test_link_loss(ControlTestRig *rig)
{
    robot_control_link_event(&rig->control, ROBOT_LINK_EVENT_LOSS);
    control_test_observe(rig);
}

void control_test_link_reconnect(ControlTestRig *rig)
{
    robot_control_link_event(&rig->control, ROBOT_LINK_EVENT_RECONNECT);
    control_test_observe(rig);
}
