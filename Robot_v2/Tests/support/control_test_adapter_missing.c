#include "control_test_adapter.h"

/* Explicit RED boundary. No fake/reference implementation of control logic. */
bool control_test_adapter_available(void) { return false; }
bool control_test_case_available(const char *name) { (void)name; return false; }
void control_test_init(ControlTestRig *rig) { (void)rig; }
RobotControlResult control_test_ready(ControlTestRig *rig)
{
    (void)rig;
    return ROBOT_CONTROL_REJECTED_NOT_READY;
}
RobotControlResult control_test_cycle(ControlTestRig *rig,
                                     const ControlTestBatch *batch)
{
    (void)rig;
    (void)batch;
    return ROBOT_CONTROL_REJECTED_NOT_READY;
}
void control_test_seed_drive(ControlTestRig *rig, int16_t left, int16_t right)
{
    (void)rig;
    (void)left;
    (void)right;
}
void control_test_tick(ControlTestRig *rig, uint32_t now_ms) { (void)rig; (void)now_ms; }
void control_test_link_loss(ControlTestRig *rig) { (void)rig; }
void control_test_link_reconnect(ControlTestRig *rig) { (void)rig; }
