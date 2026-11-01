#include "encoder_test_adapter.h"

static void observe(EncoderTestState *state)
{
    state->delta_counts = state->implementation.delta_counts;
    state->position_counts = state->implementation.position_counts;
    state->sampled_tick_ms = state->implementation.sampled_tick_ms;
    state->capture_valid = state->implementation.capture_valid;
    state->continuity_valid = state->implementation.continuity_valid;
}

bool encoder_test_adapter_available(void) { return true; }

void encoder_test_init(EncoderTestState *state, uint8_t width, int8_t sign,
                       bool hardware_verified, bool rate_verified)
{
    robot_encoder_init(&state->implementation, width, sign,
                       hardware_verified, rate_verified);
    observe(state);
}

void encoder_test_sample(EncoderTestState *state, uint32_t raw,
                         uint32_t tick_ms, bool capture_ok)
{
    /* Allow the explicit INT64 boundary injection in the scenario. */
    state->implementation.position_counts = state->position_counts;
    robot_encoder_sample(&state->implementation, raw, tick_ms, capture_ok);
    observe(state);
}

bool encoder_test_is_stale(const EncoderTestState *state, uint32_t now_ms)
{
    return robot_encoder_is_stale(&state->implementation, now_ms);
}
