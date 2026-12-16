#ifndef CONTROL_TEST_ADAPTER_H
#define CONTROL_TEST_ADAPTER_H

#include "robot_control.h"
#include "fake_robot_hw.h"
#include "hardware_test_adapter.h"

/* Test-only observation/input boundary, not a production MOVE endpoint.
 * Later adapters must call actual control code, not duplicate its state machine.
 */
typedef struct {
    RobotControl control;
    FakeRobotHw hw;
    uint32_t drive_apply_count; /* Observed nonzero propulsion applications. */
    bool fatal_latched;
    HardwareTestRig hardware;
    uint32_t observed_trace_count;
} ControlTestRig;

typedef struct {
    bool fatal;
    bool stop_present;
    bool stop_valid;
    bool expiry;
    bool link_loss;
    bool reconnect;
    bool move_present;
    bool move_valid;
    bool move_fresh;
    RobotDriveDemand demand;
} ControlTestBatch;

bool control_test_adapter_available(void);
bool control_test_case_available(const char *name);
void control_test_init(ControlTestRig *rig);
RobotControlResult control_test_ready(ControlTestRig *rig);
/* One cycle's selected events. Flags represent semantic preconditions, not CRC,
 * sessions or ticket validation tests; those remain later link-suite work.
 * Advance fake time before invoking when testing elapsed-time persistence.
 */
RobotControlResult control_test_cycle(ControlTestRig *rig,
                                     const ControlTestBatch *batch);
/* Fixture-only DRIVE setup; must never be linked into a firmware target. */
void control_test_seed_drive(ControlTestRig *rig, int16_t left, int16_t right);

/* Copy what the fake hardware saw into the rig: drive_apply_count, hw,
 * fatal_latched. Call it after any real control function (also used by the
 * T030 session adapter). */
void control_test_observe(ControlTestRig *rig);

/* T020 helpers: invoke real control functions and observe. */
void control_test_tick(ControlTestRig *rig, uint32_t now_ms);
void control_test_link_loss(ControlTestRig *rig);
void control_test_link_reconnect(ControlTestRig *rig);

#endif
