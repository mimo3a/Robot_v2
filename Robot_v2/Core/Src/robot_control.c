#include "robot_control.h"

static void fault_state(RobotControl *control, RobotFaultReason reason)
{
    unsigned i;
    *control = (RobotControl){0};
    control->state = ROBOT_CONTROL_FAULT_DISABLED;
    control->reason = reason;
    for (i = 0; i < ROBOT_WHEEL_COUNT; ++i) {
        control->outputs.wheel[i].fault_reason = reason;
    }
}

static RobotControlResult hardware_failure(RobotControl *control, RobotHwResult result)
{
    /* Init always inhibits first, never enables, and never clears a fatal latch.
     * Also fail closed for NOT_INITIALIZED, rather than claim an accepted state.
     * The control fault is sticky for readiness/STOP; no normal recovery API.
     */
    (void)robot_hw_init();
    fault_state(control, result == ROBOT_HW_FAULT_LATCHED
                         ? ROBOT_FAULT_CPU_FAULT : ROBOT_FAULT_RESOURCE);
    return result == ROBOT_HW_FAULT_LATCHED ? ROBOT_CONTROL_REJECTED_FAULT
                                          : ROBOT_CONTROL_HARDWARE_FAILURE;
}

void robot_control_init(RobotControl *control)
{
    *control = (RobotControl){0}; /* Caller establishes disabled hardware first. */
    if (robot_hw_fault_latched()) fault_state(control, ROBOT_FAULT_CPU_FAULT);
}

RobotControlResult robot_control_set_ready(RobotControl *control)
{
    RobotHwResult result;
    const RobotActuatorPair disabled = {0};
    if (control == 0) return ROBOT_CONTROL_REJECTED_INVALID;
    if (robot_hw_fault_latched()) {
        fault_state(control, ROBOT_FAULT_CPU_FAULT);
        return ROBOT_CONTROL_REJECTED_FAULT;
    }
    if (control->state == ROBOT_CONTROL_FAULT_DISABLED) return ROBOT_CONTROL_REJECTED_FAULT;
    if (control->state != ROBOT_CONTROL_INIT_DISABLED
        && control->state != ROBOT_CONTROL_READY_DISABLED) return ROBOT_CONTROL_REJECTED_INVALID;
    result = robot_hw_apply_pair(&disabled);
    if (result != ROBOT_HW_OK) return hardware_failure(control, result);
    control->outputs = disabled;
    control->reason = ROBOT_FAULT_NONE;
    control->state = ROBOT_CONTROL_READY_DISABLED;
    return ROBOT_CONTROL_ACCEPTED;
}

RobotControlResult robot_control_stop(RobotControl *control)
{
    RobotActuatorPair brake = {0};
    RobotHwResult result;
    unsigned i;
    if (control == 0) return ROBOT_CONTROL_REJECTED_INVALID;
    if (robot_hw_fault_latched()) {
        fault_state(control, ROBOT_FAULT_CPU_FAULT);
        return ROBOT_CONTROL_REJECTED_FAULT;
    }
    if (control->state == ROBOT_CONTROL_FAULT_DISABLED) return ROBOT_CONTROL_REJECTED_FAULT;
    if (control->state == ROBOT_CONTROL_INIT_DISABLED) return ROBOT_CONTROL_REJECTED_NOT_READY;
    switch (control->state) {
    case ROBOT_CONTROL_READY_DISABLED:
    case ROBOT_CONTROL_DRIVE:
    case ROBOT_CONTROL_BRAKE:
    case ROBOT_CONTROL_LINK_DISABLED:
        break;
    default:
        return ROBOT_CONTROL_REJECTED_INVALID;
    }
    for (i = 0; i < ROBOT_WHEEL_COUNT; ++i) {
        brake.wheel[i].mode = ROBOT_MOTOR_BRAKE;
        brake.wheel[i].enable_requested = true;
        brake.wheel[i].brake_requested = true;
    }
    result = robot_hw_apply_pair(&brake);
    if (result != ROBOT_HW_OK) return hardware_failure(control, result);
    /* Publish acceptance only after hardware staging succeeds. No brake timer. */
    control->outputs = brake;
    control->reason = ROBOT_FAULT_NONE;
    control->state = ROBOT_CONTROL_BRAKE;
    return ROBOT_CONTROL_ACCEPTED;
}

void robot_control_copy_state(const RobotControl *control, RobotControl *snapshot)
{
    *snapshot = *control;
}

void robot_control_tick(RobotControl *control, uint32_t now_ms)
{
    RobotActuatorPair disabled = {0};
    RobotHwResult result;
    if (robot_hw_fault_latched()) {
        fault_state(control, ROBOT_FAULT_CPU_FAULT);
        return;
    }
    if (control->state == ROBOT_CONTROL_DRIVE) {
        uint32_t age = now_ms - control->lease_accepted_ms; /* unsigned wrap-safe */
        if (age >= ROBOT_CONTROL_MOVE_LEASE_MS) {
            result = robot_hw_apply_pair(&disabled);
            if (result != ROBOT_HW_OK) { (void)hardware_failure(control, result); return; }
            control->outputs = disabled;
            control->state = ROBOT_CONTROL_LINK_DISABLED;
            control->reason = ROBOT_FAULT_TIMEOUT;
        }
    }
}

void robot_control_link_event(RobotControl *control, RobotLinkEvent event)
{
    RobotActuatorPair disabled = {0};
    RobotHwResult result;
    if (robot_hw_fault_latched()) {
        fault_state(control, ROBOT_FAULT_CPU_FAULT);
        return;
    }
    switch (event) {
    case ROBOT_LINK_EVENT_LOSS:
        if (control->state == ROBOT_CONTROL_DRIVE) {
            result = robot_hw_apply_pair(&disabled);
            if (result != ROBOT_HW_OK) { (void)hardware_failure(control, result); return; }
            control->outputs = disabled;
            control->state = ROBOT_CONTROL_LINK_DISABLED;
            control->reason = ROBOT_FAULT_LINK;
        }
        break;
    case ROBOT_LINK_EVENT_RECONNECT:
        break;
    default:
        break;
    }
}
