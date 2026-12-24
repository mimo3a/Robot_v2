#ifndef ENCODER_TEST_ADAPTER_H
#define ENCODER_TEST_ADAPTER_H

#include <stdbool.h>
#include <stdint.h>
#include "robot_encoder.h"

/* Test observation boundary, not the production API planned in T007. */
typedef struct {
    RobotEncoder implementation;
    int64_t delta_counts;
    int64_t position_counts;
    uint32_t sampled_tick_ms;
    bool capture_valid;
    bool continuity_valid;
} EncoderTestState;

bool encoder_test_adapter_available(void);
void encoder_test_init(EncoderTestState *state, uint8_t width, int8_t sign,
                       bool hardware_verified, bool rate_verified);
void encoder_test_sample(EncoderTestState *state, uint32_t raw,
                         uint32_t tick_ms, bool capture_ok);
bool encoder_test_is_stale(const EncoderTestState *state, uint32_t now_ms);

/* T007's adapter may own private per-instance state, but must not alias wheels.
 * Reinitializing one state resets its position and must not affect another.
 * Limits: 100000 decoded counts/s, gap <=20 ms, stale only when age >100 ms.
 * The first successful sample establishes a baseline without integrating raw.
 * Invalid continuity stays invalid until explicit init, preserving last position.
 */
#endif
