#ifndef ROBOT_FAULT_INJECTION_H
#define ROBOT_FAULT_INJECTION_H

#include "robot_hardware.h"
#include <stdbool.h>

#if !defined(ROBOT_FAULT_INJECT) || ROBOT_FAULT_INJECT != 1
#error "Fault injection requires a separate ROBOT_FAULT_INJECT=1 build configuration."
#endif

/* G0 ONLY: motor power must be physically removed. Never in a normal build.
 * Scenarios are armed via debugger; logic analyzer captures EN timing.
 * Measuring actual IWDG timeout + EN disable latency requires hardware.
 */

#define ROBOT_FI_ARM_KEY UINT32_C(0x57444731)

typedef enum {
    ROBOT_FI_IDLE = 0,
    ROBOT_FI_NORMAL_REFRESH,  /* 10 cycles with normal wdg_refresh; confirms path. */
    ROBOT_FI_SKIP_REFRESH,    /* Skip one refresh; IWDG fires within max 151 ms. */
    ROBOT_FI_DONE,
    ROBOT_FI_FAILED
} RobotFaultInjectState;

typedef struct {
    uint32_t arm;             /* Set to ROBOT_FI_ARM_KEY to begin. */
    uint32_t scenario;        /* One of ROBOT_FI_NORMAL_REFRESH, ROBOT_FI_SKIP_REFRESH. */
    volatile uint32_t state;
    volatile uint32_t cycle;  /* Counts completed control cycles since arm. */
} RobotFaultInjectProbe;

extern volatile RobotFaultInjectProbe faultInjectProbe;

/* Called from motorTask at end of each control cycle, after robot_control_tick().
 * Returns true if robot_hw_wdg_refresh() should be called this cycle; false to skip.
 * Skip-refresh scenario: skip exactly one refresh, then resume; IWDG fires if LSI
 * timeout expires before the next refresh, resetting the MCU and driving PD0-PD3
 * Low via external pull-downs. Logic analyzer captures the EN transition timing.
 */
bool robot_fault_inject_poll(void);

#endif
