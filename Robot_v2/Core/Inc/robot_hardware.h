#ifndef ROBOT_HARDWARE_H
#define ROBOT_HARDWARE_H

#include <stdbool.h>
#include <stdint.h>

#define ROBOT_DEMAND_MIN_PERCENT (-100)
#define ROBOT_DEMAND_MAX_PERCENT 100
#define ROBOT_HW_MAX_PAIR_SKEW_US UINT32_C(1000)

typedef enum {
    ROBOT_WHEEL_LEFT = 0,
    ROBOT_WHEEL_RIGHT,
    ROBOT_WHEEL_COUNT
} RobotWheel;

typedef enum {
    ROBOT_MOTOR_DISABLED = 0,
    ROBOT_MOTOR_FORWARD,
    ROBOT_MOTOR_REVERSE,
    ROBOT_MOTOR_BRAKE
} RobotMotorMode;

typedef enum {
    ROBOT_FAULT_NONE = 0,
    ROBOT_FAULT_STARTUP,
    ROBOT_FAULT_CAPTURE,
    ROBOT_FAULT_LINK,
    ROBOT_FAULT_TIMEOUT,
    ROBOT_FAULT_ASSERT,
    ROBOT_FAULT_CPU_FAULT,
    ROBOT_FAULT_RESOURCE
} RobotFaultReason;

typedef struct {
    int16_t demand_percent; /* Signed propulsion request, inclusive -100..100. */
    RobotMotorMode mode;
    bool enable_requested;
    bool brake_requested;
    RobotFaultReason fault_reason;
} RobotActuatorState;

typedef struct {
    RobotActuatorState wheel[ROBOT_WHEEL_COUNT];
} RobotActuatorPair;

typedef enum {
    ROBOT_HW_OK = 0,
    ROBOT_HW_INVALID_REQUEST,
    ROBOT_HW_NOT_INITIALIZED,
    ROBOT_HW_FAULT_LATCHED,
    ROBOT_HW_COMMIT_FAILED
} RobotHwResult;

typedef enum {
    ROBOT_HW_DIAG_INIT = 0, ROBOT_HW_DIAG_SAFE, ROBOT_HW_DIAG_DRIVE,
    ROBOT_HW_DIAG_ENABLE
} RobotHwDiagnosticStage;
typedef enum {
    ROBOT_HW_DIAG_NO_FAILURE = 0,
    ROBOT_HW_DIAG_FAULT_BEFORE_COMMIT,
    ROBOT_HW_DIAG_BUDGET_BEFORE_COMMIT,
    ROBOT_HW_DIAG_UIF_NOT_CONFIRMED,
    ROBOT_HW_DIAG_BUDGET_AFTER_COMMIT,
    ROBOT_HW_DIAG_BUDGET_BEFORE_ENABLE
} RobotHwDiagnosticFailure;
typedef enum {
    ROBOT_HW_WAIT_NOT_STARTED = 0, ROBOT_HW_WAIT_UIF_READY,
    ROBOT_HW_WAIT_TIMING_REJECTED, ROBOT_HW_WAIT_FAULT,
    ROBOT_HW_WAIT_CLOCK_STALLED, ROBOT_HW_WAIT_READ_LIMIT
} RobotHwWaitOutcome;
typedef struct {
    uint32_t valid; /* Published last. First failure frozen until MCU reset. */
    RobotHwDiagnosticStage stage;
    RobotHwDiagnosticFailure failure;
    RobotWheel wheel; /* LEFT=0, RIGHT=1, COUNT=2 means pair/enable, no wheel. */
    uint32_t commit_attempted;
    uint32_t commit_ok;
    uint32_t uif_sampled;
    uint32_t uif_confirmed;
    uint32_t timer_sr_after_ug;
    uint32_t timer_cr1;
    uint32_t stage_started_cycles;
    uint32_t checked_cycles;
    uint32_t stage_elapsed_cycles;
    uint32_t commit_elapsed_cycles;
    uint32_t budget_cycles;
    uint32_t dwt_ctrl;
    uint32_t first_sr_after_ug;
    uint32_t uif_poll_count;
    RobotHwWaitOutcome wait_outcome;
} RobotHwCommitDiagnostic;

/* Read in a halted debugger after valid==1, not a live cross-task snapshot API.
 * Ordinary init/fail paths never clear or overwrite the first failure.
 */
extern volatile RobotHwCommitDiagnostic robotHwCommitDiagnostic;

/* Low-level staging implemented in T014; control integration is T015 and full
 * startup/CPU/assert fault hook coverage remains T019.
 * One control owner calls init/apply; diagnostics/transport never write outputs.
 * All pointers must be non-null. Invalid pairs are rejected as a whole before
 * touching outputs. No saturation or partial acceptance of an out-of-range wheel.
 *
 * Required invariants per wheel:
 * DISABLED: demand=0, enable=false, brake=false.
 * FORWARD: demand=1..100, enable=true, brake=false, fault=NONE.
 * REVERSE: demand=-100..-1, enable=true, brake=false, fault=NONE.
 * BRAKE: demand=0, enable=true, brake=true, fault=NONE.
 * Non-NONE fault requires DISABLED. Mode/flags describe requests/electrical
 * state only: they do not prove physical motion, standstill or holding torque.
 */

/* Establish both wheels DISABLED; failure must leave all EN inhibited.
 * Calling init never clears a fatal latch; only MCU reset may clear it.
 */
RobotHwResult robot_hw_init(void);

/* Bounded pair application: inhibit before direction/brake changes, commit
 * safe timer outputs before enabling, recheck fatal latch at every re-enable.
 * Whole-pair software validation is not simultaneous physical application.
 * Applicable physical TIM1/TIM3 PWM/EN stages must meet <=1000us skew, measured
 * on signals; a return code/register write cannot certify that requirement.
 * Each write/commit stage has an internal <=1000us execution guard (DWT on
 * STM32). Detected overrun aborts before enable with COMMIT_FAILED, both EN low.
 * That guard is NOT a measurement of tL/tR and cannot undo an already late
 * output edge. Physical FR-016 acceptance still requires instrumented traces.
 * Normal commits remain interruptible; fatal inhibit bypasses timing checks.
 * Staging failure/fatal inhibits BOTH wheels; no opposing direction drive.
 * Calls do not wait on UART, RTOS locks or an unbounded timer-update loop.
 */
RobotHwResult robot_hw_apply_pair(const RobotActuatorPair *requested);

/* Read-only latch query, not permission to re-enable without an atomic recheck. */
bool robot_hw_fault_latched(void);

/* Priority override from task/ISR/startup/fault context, non-returning.
 * Reset PD0..PD3 first when the GPIO clock is available; no scheduler, tick,
 * locks, I/O or timer-pair synchronization. Record reason best-effort after
 * inhibit and remain disabled until reset. No public clear-latch operation.
 */
_Noreturn void robot_hw_fatal_disable(RobotFaultReason reason);

/* Feed the independent watchdog. Must be called only at the end of a fully
 * completed healthy control cycle, including DISABLED state. Never from an
 * ISR, timer interrupt, or unconditional path. No-op if fault is latched.
 */
void robot_hw_wdg_refresh(void);

#endif
