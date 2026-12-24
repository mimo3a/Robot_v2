#include "fake_robot_hw.h"

#include <stdio.h>

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
        return 1; \
    } \
} while (0)

int main(void)
{
    FakeRobotHw hw;
    fake_robot_hw_reset(&hw);
    CHECK(hw.en_mask == 0U);
    CHECK(hw.tick_ms == 0U);
    CHECK(hw.encoder_count[0] == 0U && hw.encoder_count[1] == 0U);

    hw.tick_ms = UINT32_MAX;
    fake_robot_hw_advance(&hw, 1U);
    CHECK(hw.tick_ms == 0U);

    hw.en_mask = 0x0FU;
    hw.encoder_count[1] = 1320U;
    hw.pwm_pending[0][0] = 30U;
    CHECK(hw.pwm_applied[0][0] == 0U);
    fake_robot_hw_commit_pwm(&hw);
    CHECK(hw.pwm_applied[0][0] == 30U);
    CHECK(hw.pwm_applied[1][0] == 0U);
    CHECK(hw.encoder_count[0] == 0U && hw.encoder_count[1] == 1320U);
    CHECK(hw.en_mask == 0x0FU);

    puts("Host harness smoke check passed; no firmware behavior was tested.");
    return 0;
}
