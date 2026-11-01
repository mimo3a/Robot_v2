#include "fake_robot_hw.h"

#include <string.h>

void fake_robot_hw_reset(FakeRobotHw *hw)
{
    memset(hw, 0, sizeof(*hw));
}

void fake_robot_hw_advance(FakeRobotHw *hw, uint32_t elapsed_ms)
{
    hw->tick_ms += elapsed_ms;
}

void fake_robot_hw_commit_pwm(FakeRobotHw *hw)
{
    memcpy(hw->pwm_applied, hw->pwm_pending, sizeof(hw->pwm_applied));
}
