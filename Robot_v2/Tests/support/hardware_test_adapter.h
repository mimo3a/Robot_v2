#ifndef HARDWARE_TEST_ADAPTER_H
#define HARDWARE_TEST_ADAPTER_H

#include "robot_hardware.h"
#include "fake_robot_hw.h"

#define HARDWARE_TEST_TRACE_CAPACITY 128U
typedef enum {
    HW_TEST_INHIBIT,
    HW_TEST_WRITE,
    HW_TEST_SAFE_COMMIT,
    HW_TEST_DRIVE_COMMIT,
    HW_TEST_ENABLE,
    HW_TEST_FATAL
} HardwareTestEventKind;

typedef struct {
    HardwareTestEventKind kind;
    RobotWheel wheel;
    uint32_t time_us; /* Modeled output-effect time, not register-write time. */
    FakeRobotHw outputs; /* Snapshot AFTER this event. */
} HardwareTestEvent;

typedef enum {
    HW_TEST_NO_FAULT,
    HW_TEST_FAULT_BEFORE_ENABLE,
    HW_TEST_FAULT_AFTER_FIRST_SAFE_COMMIT
} HardwareTestFaultPoint;

typedef struct {
    FakeRobotHw hw;
    FakeRobotHw initial_outputs;
    HardwareTestEvent trace[HARDWARE_TEST_TRACE_CAPACITY];
    uint32_t trace_count;
    bool trace_overflow;
    bool fatal_latched;
    HardwareTestFaultPoint inject_fault;
    bool config_valid;
    bool fail_commit;
    uint32_t fail_commit_wheel;
    uint32_t write_delay_us;
    /* Timer period in counts (ARR + 1) that the fake port reports for both
     * wheels. hardware_test_init sets 100, like the real TIM1/TIM3 setup
     * (ARR = 99). T032 tests change it to check other periods. */
    uint32_t period_counts;
    bool timing_valid;
    uint32_t clock_us;
    uint32_t commit_delay_us[ROBOT_WHEEL_COUNT];
    uint32_t delay_after_first_commit_us;
    uint32_t uif_poll_advance_us;
    uint32_t fault_on_uif_poll;
    uint32_t last_uif_poll_count;
    uint32_t commit_stage_started[ROBOT_WHEEL_COUNT];
    uint32_t commit_started_us;
    uint32_t current_uif_reads;
    RobotWheel pending_wheel;
    bool missing_uif;
    bool update_applied;
    /* Counts calls that reached the watchdog port. robot_hw_wdg_refresh() skips the
     * port after a fatal fault, so this shows whether the IWDG (independent
     * watchdog) would really have been refreshed. */
    uint32_t wdg_refresh_count;
} HardwareTestRig;

/* Host-only boundary. Future adapter must invoke real robot_hw_* code and
 * record fake peripheral operations, including intermediate output effects.
 * Never synthesize a correct trace or duplicate the production staging logic.
 * Init/seed clear trace and establish initial_outputs. Seed is fixture-only.
 * Fault injection observes production inhibit through an isolated/test boundary;
 * it must not turn the non-returning production fatal routine into a no-op.
 */
bool hardware_test_adapter_available(void);
void hardware_test_init(HardwareTestRig *rig);
void hardware_test_seed(HardwareTestRig *rig, RobotMotorMode mode);
RobotHwResult hardware_test_apply(HardwareTestRig *rig,
                                  const RobotActuatorPair *pair);
void hardware_test_trigger_fatal(HardwareTestRig *rig);
bool hardware_test_run_callback(HardwareTestRig *rig, void (*action)(void *), void *argument);

#endif
