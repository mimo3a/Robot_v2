#include "robot_encoder.h"

static void lose_continuity(RobotEncoder *encoder, RobotEncoderReason reason)
{
    if (!encoder->continuity_lost) {
        encoder->reason = reason;
    }
    encoder->continuity_lost = true;
    encoder->continuity_valid = false;
    encoder->delta_counts = 0;
}

void robot_encoder_init(RobotEncoder *encoder, uint8_t timer_width,
                        int8_t polarity, bool hardware_verified,
                        bool rate_verified)
{
    *encoder = (RobotEncoder){0};
    encoder->timer_width = timer_width;
    encoder->polarity = polarity;
    encoder->hardware_verified = hardware_verified;
    encoder->rate_verified = rate_verified;
    encoder->config_valid = (timer_width == 16U || timer_width == 32U)
                            && (polarity == 1 || polarity == -1);
    encoder->reason = encoder->config_valid ? ROBOT_ENCODER_INITIALIZING
                                           : ROBOT_ENCODER_INVALID_CONFIG;
}

void robot_encoder_sample(RobotEncoder *encoder, uint32_t raw_count,
                          uint32_t tick_ms, bool capture_ok)
{
    uint32_t mask, difference, elapsed;
    uint64_t modulus, half_range;
    int64_t delta, magnitude;

    encoder->delta_counts = 0;
    encoder->capture_valid = false;
    if (!encoder->config_valid) {
        lose_continuity(encoder, ROBOT_ENCODER_INVALID_CONFIG);
        return;
    }
    if (!encoder->hardware_verified || !capture_ok) {
        lose_continuity(encoder, !encoder->hardware_verified
                         ? ROBOT_ENCODER_UNVERIFIED_HARDWARE
                         : ROBOT_ENCODER_CAPTURE_FAILURE);
        return;
    }

    mask = encoder->timer_width == 16U ? UINT32_C(0xFFFF) : UINT32_MAX;
    modulus = UINT64_C(1) << encoder->timer_width;
    half_range = modulus / 2U;
    raw_count &= mask;
    encoder->raw_count = raw_count;
    encoder->capture_valid = true;
    elapsed = tick_ms - encoder->sampled_tick_ms;
    encoder->sampled_tick_ms = tick_ms;

    if (!encoder->rate_verified) {
        lose_continuity(encoder, ROBOT_ENCODER_RATE_BOUND);
    }
    if (!encoder->initialized) {
        encoder->initialized = true;
        encoder->previous_count = raw_count;
        if (!encoder->continuity_lost) {
            encoder->continuity_valid = true;
            encoder->reason = ROBOT_ENCODER_OK;
        }
        return;
    }
    difference = (raw_count - encoder->previous_count) & mask;
    encoder->previous_count = raw_count;
    if (encoder->continuity_lost) {
        return;
    }
    if (elapsed > ROBOT_ENCODER_MAX_GAP_MS) {
        lose_continuity(encoder, ROBOT_ENCODER_GAP);
        return;
    }
    if ((uint64_t)difference == half_range) {
        lose_continuity(encoder, ROBOT_ENCODER_HALF_RANGE);
        return;
    }
    /* Avoid implementation-defined unsigned-to-signed narrowing. */
    delta = (uint64_t)difference < half_range ? (int64_t)difference
                : (int64_t)difference - (int64_t)modulus;
    magnitude = delta < 0 ? -delta : delta;
    if ((uint64_t)magnitude * UINT64_C(1000)
        > (uint64_t)ROBOT_ENCODER_MAX_COUNTS_PER_SECOND * elapsed) {
        lose_continuity(encoder, ROBOT_ENCODER_RATE_BOUND);
        return;
    }
    delta *= encoder->polarity;
    if ((delta > 0 && encoder->position_counts > INT64_MAX - delta)
        || (delta < 0 && encoder->position_counts < INT64_MIN - delta)) {
        lose_continuity(encoder, ROBOT_ENCODER_POSITION_OVERFLOW);
        return;
    }
    encoder->delta_counts = delta;
    encoder->position_counts += delta;
    encoder->continuity_valid = true;
    encoder->reason = ROBOT_ENCODER_OK;
}

uint32_t robot_encoder_age_ms(const RobotEncoder *encoder, uint32_t now_ms)
{
    return encoder->initialized ? now_ms - encoder->sampled_tick_ms : UINT32_MAX;
}

bool robot_encoder_is_stale(const RobotEncoder *encoder, uint32_t now_ms)
{
    return robot_encoder_age_ms(encoder, now_ms) > ROBOT_ENCODER_STALE_MS;
}
