#ifndef ROBOT_FAULT_INJECTION_H
#define ROBOT_FAULT_INJECTION_H

#include "robot_hardware.h"
#include <stdbool.h>
#include <stdint.h>

#if !defined(ROBOT_FAULT_INJECT) || ROBOT_FAULT_INJECT != 1
#error "Fault injection requires a separate ROBOT_FAULT_INJECT=1 test image."
#endif
/* The hang scenarios start while the G0 pair probe drives the outputs, so that the
 * EN (driver enable) pins are High when the fault starts. The probe is the only
 * owner of the outputs in this test image. */
#if !defined(ROBOT_G0_PAIR_PROBE) || ROBOT_G0_PAIR_PROBE != 1
#error "The fault-injection image also needs ROBOT_G0_PAIR_PROBE=1."
#endif

/* TEST IMAGE ONLY. Motor power must be physically disconnected.
 *
 * What this measures (FR-015 and FR-008 in spec.md):
 * - After the control task stops making progress, all four EN pins PD0-PD3 must be
 *   Low within 200 ms of the last completed healthy control cycle. Here this happens
 *   through the IWDG (independent watchdog) reset.
 * - After a detected fatal fault, EN must go Low at once, without waiting for the
 *   TIM1/TIM3 timers.
 *
 * Timing reference: the marker pin PE7 goes High right after the last watchdog
 * refresh (hang scenarios) or right before the fatal call (detected fault).
 * Connect PE7 to a free logic analyzer channel. PE0 is NOT used: on the
 * STM32F4 Discovery board PE0 is driven by the accelerometer interrupt output.
 *
 * How to run one scenario (debugger, CPU halted):
 *   1. faultInjectProbe.scenario = one of the values below
 *   2. faultInjectProbe.arm = ROBOT_FI_ARM_KEY
 *   3. for scenarios 2-5 also arm the G0 probe: g0Probe.arm = ROBOT_G0_ARM_KEY
 *   4. start the analyzer, then resume the CPU.
 * Each scenario runs once. Reset the board before the next one.
 */

#define ROBOT_FI_ARM_KEY UINT32_C(0x57444731)

/* How long the healthy DISABLED scenario feeds the watchdog: 500 cycles of 10 ms. */
#define ROBOT_FI_HEALTHY_CYCLES 500U
/* How long a hang scenario waits for the G0 probe to drive the outputs: 3 s. */
#define ROBOT_FI_WAIT_DRIVE_CYCLES 300U

typedef enum {
    ROBOT_FI_SCENARIO_NONE = 0,
    /* Control stays DISABLED and feeds the watchdog every cycle for 5 s.
     * Expected: no reset. PE7 is High while the scenario runs. */
    ROBOT_FI_SCENARIO_HEALTHY_DISABLED = 1,
    /* The motor task stops forever (it only sleeps). Other tasks and interrupts
     * keep running. Expected: IWDG reset, all EN Low within 200 ms of PE7 rising. */
    ROBOT_FI_SCENARIO_TASK_FREEZE = 2,
    /* Interrupts off and the CPU spins forever. Nothing else runs.
     * Expected: IWDG reset, all EN Low within 200 ms of PE7 rising. */
    ROBOT_FI_SCENARIO_IRQ_OFF = 3,
    /* The control task keeps running, but never feeds the watchdog again.
     * Expected: IWDG reset, all EN Low within 200 ms of PE7 rising. */
    ROBOT_FI_SCENARIO_MISSING_REFRESH = 4,
    /* A detected fatal fault while both wheels drive. Expected: all EN Low within
     * a few microseconds of PE7 rising; the PWM timers are not touched or waited for. */
    ROBOT_FI_SCENARIO_DETECTED_FATAL = 5,
    ROBOT_FI_SCENARIO_COUNT
} RobotFaultInjectScenario;

/* A fault in the middle of a pair update (between the left and the right timer
 * commit) is started through the G0 probe: g0Probe.run_fault = 1. In this image
 * the probe also raises PE7 at that fault, see robot_fault_inject_mark_origin(). */

typedef enum {
    ROBOT_FI_IDLE = 0,
    ROBOT_FI_WAIT_DRIVE,      /* Armed; waiting until the G0 probe drives both wheels. */
    ROBOT_FI_HEALTHY_RUNNING, /* Healthy DISABLED scenario is running. */
    ROBOT_FI_NO_REFRESH,      /* Missing-refresh scenario: control runs, no feeding. */
    ROBOT_FI_TRIGGERED,       /* A hang or fatal fault has started (not normally seen). */
    ROBOT_FI_DONE,
    ROBOT_FI_FAILED
} RobotFaultInjectState;

typedef struct {
    uint32_t arm;           /* Write ROBOT_FI_ARM_KEY to start. Cleared when done. */
    uint32_t scenario;      /* RobotFaultInjectScenario, read once when arming. */
    uint32_t state;         /* RobotFaultInjectState. */
    uint32_t cycle;         /* Control cycles seen by this module since boot. */
    uint32_t refresh_count; /* Watchdog refresh calls made by this module. */
    uint32_t origin_marked; /* 1 once PE7 has been raised. */
} RobotFaultInjectProbe;

extern volatile RobotFaultInjectProbe faultInjectProbe;

/* Called by the motor task at the end of every control cycle, INSTEAD of
 * robot_hw_wdg_refresh(). Feeds the watchdog like a normal healthy cycle unless a
 * scenario says otherwise. May never return (task freeze, IRQ off, fatal fault). */
void robot_fault_inject_cycle_end(void);

/* Raise the PE7 marker. Used by the G0 probe right before its staging fault. */
void robot_fault_inject_mark_origin(void);

/* Target boundary. The STM32 file implements these; host tests replace them. */
void robot_fi_port_marker(bool high);
_Noreturn void robot_fi_port_freeze_task(void);
_Noreturn void robot_fi_port_hang_irq_off(void);

#endif
