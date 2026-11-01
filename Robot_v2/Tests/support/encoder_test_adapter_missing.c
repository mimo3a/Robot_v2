#include "encoder_test_adapter.h"

/* Explicit RED-stage placeholder. No encoder algorithm or reference model. */
bool encoder_test_adapter_available(void)
{
    return false;
}

void encoder_test_init(EncoderTestState *state, uint8_t width, int8_t sign,
                       bool hardware_verified, bool rate_verified)
{
    (void)state;
    (void)width;
    (void)sign;
    (void)hardware_verified;
    (void)rate_verified;
}

void encoder_test_sample(EncoderTestState *state, uint32_t raw,
                         uint32_t tick_ms, bool capture_ok)
{
    (void)state;
    (void)raw;
    (void)tick_ms;
    (void)capture_ok;
}

bool encoder_test_is_stale(const EncoderTestState *state, uint32_t now_ms)
{
    (void)state;
    (void)now_ms;
    return false;
}
