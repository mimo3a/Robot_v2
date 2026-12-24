#ifndef ROBOT_ENCODER_H
#define ROBOT_ENCODER_H

#include <stdbool.h>
#include <stdint.h>

#define ROBOT_ENCODER_MAX_GAP_MS UINT32_C(20)
#define ROBOT_ENCODER_STALE_MS UINT32_C(100)
#define ROBOT_ENCODER_MAX_COUNTS_PER_SECOND UINT32_C(100000)
/* User-reported approximate metadata only; no left-wheel scale is assumed. */
#define ROBOT_ENCODER_RIGHT_APPROX_COUNTS_PER_OUTPUT_REV UINT32_C(1320)

typedef enum {
    ROBOT_ENCODER_INITIALIZING,
    ROBOT_ENCODER_OK,
    ROBOT_ENCODER_GAP,
    ROBOT_ENCODER_RATE_BOUND,
    ROBOT_ENCODER_CAPTURE_FAILURE,
    ROBOT_ENCODER_POSITION_OVERFLOW,
    ROBOT_ENCODER_UNVERIFIED_HARDWARE,
    ROBOT_ENCODER_HALF_RANGE,
    ROBOT_ENCODER_INVALID_CONFIG
} RobotEncoderReason;

typedef struct {
    /* uint32 storage; 16-bit counters are masked to their unsigned width. */
    uint32_t raw_count;
    uint32_t previous_count;
    uint32_t sampled_tick_ms; /* Last successful, verified hardware capture. */
    int64_t delta_counts;
    int64_t position_counts;
    uint8_t timer_width;
    int8_t polarity;
    bool hardware_verified;
    bool rate_verified;
    bool capture_valid;
    bool continuity_valid;
    bool initialized;
    bool continuity_lost;
    bool config_valid;
    RobotEncoderReason reason;
} RobotEncoder;

/* Caller owns one instance per wheel. No HAL, allocation, globals or locks.
 * Explicit init resets position and the latched continuity failure.
 * Verified flags require external evidence, not an unchanged counter.
 * Caller synchronizes copies/updates, especially int64 fields on STM32.
 */
void robot_encoder_init(RobotEncoder *encoder, uint8_t timer_width,
                        int8_t polarity, bool hardware_verified,
                        bool rate_verified);
void robot_encoder_sample(RobotEncoder *encoder, uint32_t raw_count,
                          uint32_t tick_ms, bool capture_ok);
/* Unsigned tick arithmetic assumes observation within one uint32 tick period. */
uint32_t robot_encoder_age_ms(const RobotEncoder *encoder, uint32_t now_ms);
bool robot_encoder_is_stale(const RobotEncoder *encoder, uint32_t now_ms);

#endif
