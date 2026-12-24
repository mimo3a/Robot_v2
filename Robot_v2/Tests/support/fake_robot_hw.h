#ifndef FAKE_ROBOT_HW_H
#define FAKE_ROBOT_HW_H

#include <stdint.h>

/* Test-only state; no HAL, RTOS or access to physical hardware. */
typedef struct {
    uint32_t tick_ms;
    uint8_t en_mask; /* PD0..PD3 represented by bits 0..3. */
    uint32_t encoder_count[2]; /* Left, right; no claimed encoder health. */
    uint32_t pwm_pending[2][2];
    uint32_t pwm_applied[2][2];
} FakeRobotHw;

void fake_robot_hw_reset(FakeRobotHw *hw);
void fake_robot_hw_advance(FakeRobotHw *hw, uint32_t elapsed_ms);
void fake_robot_hw_commit_pwm(FakeRobotHw *hw);

#endif
