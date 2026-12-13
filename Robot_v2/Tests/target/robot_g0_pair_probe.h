#ifndef ROBOT_G0_PAIR_PROBE_H
#define ROBOT_G0_PAIR_PROBE_H

#include "robot_hardware.h"

#if !defined(ROBOT_G0_PAIR_PROBE) || ROBOT_G0_PAIR_PROBE != 1
#error "G0 probe requires a separate explicitly enabled test image."
#endif

#define ROBOT_G0_ARM_KEY UINT32_C(0x47303031)
enum {
    ROBOT_G0_WAIT = 0, ROBOT_G0_RUNNING, ROBOT_G0_DONE,
    ROBOT_G0_ABORTED, ROBOT_G0_FAILED, ROBOT_G0_FAULT_PENDING
};
typedef struct {
    uint32_t arm;
    uint32_t run_fault; /* Set 0 or 1 BEFORE arming; captured once. */
    uint32_t state;
    uint32_t step;
    RobotHwResult last_result;
} RobotG0Probe;

extern volatile RobotG0Probe g0Probe;
/* Called only by motorTask, after checked hardware init. No separate writer. */
void robot_g0_probe_poll(uint32_t now_ms);
/* STM32 test port calls this after a confirmed commit, before the next timer. */
void robot_g0_probe_after_commit(RobotWheel wheel);

#endif
