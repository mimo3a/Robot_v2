#include "encoder_test_adapter.h"

#include <stdio.h>
#include <string.h>

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "line %d: %s\n", __LINE__, #condition); \
        return 1; \
    } \
} while (0)

static int boot_zero(void)
{
    EncoderTestState s;
    encoder_test_init(&s, 16U, 1, true, true);
    CHECK(s.position_counts == 0 && s.delta_counts == 0);
    CHECK(!s.capture_valid && !s.continuity_valid);
    encoder_test_sample(&s, 43210U, 50U, true);
    CHECK(s.capture_valid && s.continuity_valid);
    CHECK(s.position_counts == 0 && s.delta_counts == 0);
    CHECK(s.sampled_tick_ms == 50U);
    return 0;
}

static int signed_wheels(void)
{
    EncoderTestState left, right;
    encoder_test_init(&left, 32U, 1, true, true);
    encoder_test_init(&right, 16U, -1, true, true);
    encoder_test_sample(&left, 100U, 0U, true);
    encoder_test_sample(&right, 300U, 0U, true);
    encoder_test_sample(&left, 110U, 10U, true);
    encoder_test_sample(&right, 320U, 10U, true);
    CHECK(left.delta_counts == 10 && left.position_counts == 10);
    CHECK(right.delta_counts == -20 && right.position_counts == -20);
    encoder_test_sample(&left, 105U, 20U, true);
    CHECK(left.delta_counts == -5 && left.position_counts == 5);
    CHECK(right.position_counts == -20);
    encoder_test_init(&left, 32U, 1, true, true);
    CHECK(left.position_counts == 0 && right.position_counts == -20);
    return 0;
}

static int wrap16(void)
{
    EncoderTestState forward, reverse;
    encoder_test_init(&forward, 16U, 1, true, true);
    encoder_test_init(&reverse, 16U, 1, true, true);
    encoder_test_sample(&forward, 65534U, 0U, true);
    encoder_test_sample(&reverse, 1U, 0U, true);
    encoder_test_sample(&forward, 1U, 10U, true);
    encoder_test_sample(&reverse, 65534U, 10U, true);
    CHECK(forward.continuity_valid && reverse.continuity_valid);
    CHECK(forward.delta_counts == 3 && forward.position_counts == 3);
    CHECK(reverse.delta_counts == -3 && reverse.position_counts == -3);
    return 0;
}

static int wrap32(void)
{
    EncoderTestState forward, reverse;
    encoder_test_init(&forward, 32U, 1, true, true);
    encoder_test_init(&reverse, 32U, 1, true, true);
    encoder_test_sample(&forward, UINT32_MAX - 1U, 0U, true);
    encoder_test_sample(&reverse, 1U, 0U, true);
    encoder_test_sample(&forward, 1U, 10U, true);
    encoder_test_sample(&reverse, UINT32_MAX - 1U, 10U, true);
    CHECK(forward.continuity_valid && reverse.continuity_valid);
    CHECK(forward.delta_counts == 3 && forward.position_counts == 3);
    CHECK(reverse.delta_counts == -3 && reverse.position_counts == -3);
    return 0;
}

static int half_range(void)
{
    EncoderTestState s16, s32;
    encoder_test_init(&s16, 16U, 1, true, true);
    encoder_test_init(&s32, 32U, 1, true, true);
    encoder_test_sample(&s16, 0U, 0U, true);
    encoder_test_sample(&s32, 0U, 0U, true);
    encoder_test_sample(&s16, 32768U, 10U, true);
    encoder_test_sample(&s32, UINT32_C(2147483648), 10U, true);
    CHECK(!s16.continuity_valid && !s32.continuity_valid);
    CHECK(s16.position_counts == 0 && s32.position_counts == 0);
    return 0;
}

static int position_limits(void)
{
    EncoderTestState high, low;
    encoder_test_init(&high, 32U, 1, true, true);
    encoder_test_init(&low, 16U, 1, true, true);
    encoder_test_sample(&high, 100U, 0U, true);
    encoder_test_sample(&low, 100U, 0U, true);
    /* Inject the accumulator boundary; do not loop for 2^63 counts. */
    high.position_counts = INT64_MAX - 1;
    low.position_counts = INT64_MIN + 1;
    encoder_test_sample(&high, 101U, 10U, true);
    encoder_test_sample(&low, 99U, 10U, true);
    CHECK(high.continuity_valid && low.continuity_valid);
    CHECK(high.position_counts == INT64_MAX && low.position_counts == INT64_MIN);
    encoder_test_sample(&high, 102U, 20U, true);
    encoder_test_sample(&low, 98U, 20U, true);
    CHECK(!high.continuity_valid && !low.continuity_valid);
    CHECK(high.position_counts == INT64_MAX && low.position_counts == INT64_MIN);
    return 0;
}

static int gap_continuity(void)
{
    EncoderTestState s;
    encoder_test_init(&s, 16U, 1, true, true);
    encoder_test_sample(&s, 10U, 0U, true);
    encoder_test_sample(&s, 30U, 20U, true);
    CHECK(s.capture_valid && s.continuity_valid && s.position_counts == 20);
    encoder_test_sample(&s, 40U, 41U, true);
    CHECK(!s.continuity_valid && s.position_counts == 20);
    encoder_test_sample(&s, 41U, 42U, true);
    CHECK(!s.continuity_valid && s.position_counts == 20);
    encoder_test_init(&s, 16U, 1, true, true);
    encoder_test_sample(&s, 41U, 42U, true);
    CHECK(s.continuity_valid && s.position_counts == 0);
    return 0;
}

static int stale_boundary(void)
{
    EncoderTestState s;
    encoder_test_init(&s, 16U, 1, true, true);
    encoder_test_sample(&s, 10U, UINT32_MAX - 50U, true);
    CHECK(!encoder_test_is_stale(&s, 49U)); /* age exactly 100 ms */
    CHECK(encoder_test_is_stale(&s, 50U));  /* age 101 ms */
    return 0;
}

static int tick_wrap(void)
{
    EncoderTestState s;
    encoder_test_init(&s, 32U, 1, true, true);
    encoder_test_sample(&s, 10U, UINT32_MAX - 5U, true);
    encoder_test_sample(&s, 20U, 4U, true); /* 10 ms, not a huge gap */
    CHECK(s.capture_valid && s.continuity_valid);
    CHECK(s.delta_counts == 10 && s.position_counts == 10);
    CHECK(!encoder_test_is_stale(&s, 4U));
    return 0;
}

static int capture_failure(void)
{
    EncoderTestState bad, good;
    encoder_test_init(&bad, 16U, 1, true, true);
    encoder_test_init(&good, 32U, 1, true, true);
    encoder_test_sample(&bad, 10U, 0U, true);
    encoder_test_sample(&good, 10U, 0U, true);
    encoder_test_sample(&bad, 11U, 10U, false);
    encoder_test_sample(&good, 12U, 10U, true);
    CHECK(!bad.capture_valid && !bad.continuity_valid);
    CHECK(bad.position_counts == 0);
    CHECK(good.capture_valid && good.continuity_valid && good.position_counts == 2);
    return 0;
}

static int unverified(void)
{
    EncoderTestState missing, unbounded;
    encoder_test_init(&missing, 32U, 1, false, true);
    encoder_test_init(&unbounded, 16U, 1, true, false);
    encoder_test_sample(&missing, 0U, 0U, true);
    encoder_test_sample(&unbounded, 0U, 0U, true);
    CHECK(!missing.capture_valid && !missing.continuity_valid);
    CHECK(!unbounded.continuity_valid);
    CHECK(missing.position_counts == 0 && unbounded.position_counts == 0);
    return 0;
}

static int rate_and_zero(void)
{
    EncoderTestState moving, stationary;
    encoder_test_init(&moving, 16U, 1, true, true);
    encoder_test_init(&stationary, 16U, 1, true, true);
    encoder_test_sample(&moving, 0U, 0U, true);
    encoder_test_sample(&stationary, 0U, 0U, true);
    encoder_test_sample(&moving, 1000U, 10U, true); /* 100000 counts/s */
    encoder_test_sample(&stationary, 0U, 10U, true);
    CHECK(moving.continuity_valid && moving.position_counts == 1000);
    CHECK(stationary.capture_valid && stationary.continuity_valid);
    CHECK(stationary.delta_counts == 0 && stationary.position_counts == 0);
    /* Zero pulses certify only capture/continuity, NOT cable health or standstill. */
    encoder_test_sample(&moving, 2001U, 20U, true); /* 1001 counts in 10 ms */
    CHECK(!moving.continuity_valid && moving.position_counts == 1000);
    CHECK(stationary.continuity_valid);
    return 0;
}

static int config_and_capture_age(void)
{
    RobotEncoder bad_width, bad_sign, s;
    robot_encoder_init(&bad_width, 8U, 1, true, true);
    robot_encoder_init(&bad_sign, 16U, 0, true, true);
    robot_encoder_sample(&bad_width, 1U, 0U, true);
    robot_encoder_sample(&bad_sign, 1U, 0U, true);
    CHECK(!bad_width.capture_valid && !bad_sign.capture_valid);
    CHECK(bad_width.reason == ROBOT_ENCODER_INVALID_CONFIG);
    robot_encoder_init(&s, 16U, 1, true, true);
    CHECK(robot_encoder_is_stale(&s, 0U));
    robot_encoder_sample(&s, UINT32_C(0x1000A), 10U, true);
    CHECK(s.raw_count == 10U && s.previous_count == 10U);
    robot_encoder_sample(&s, 11U, 20U, false);
    CHECK(s.reason == ROBOT_ENCODER_CAPTURE_FAILURE);
    CHECK(robot_encoder_age_ms(&s, 110U) == 100U);
    CHECK(!robot_encoder_is_stale(&s, 110U));
    CHECK(robot_encoder_is_stale(&s, 111U));
    robot_encoder_sample(&s, 12U, 30U, true);
    CHECK(s.capture_valid && !s.continuity_valid && s.position_counts == 0);
    CHECK(s.reason == ROBOT_ENCODER_CAPTURE_FAILURE);
    robot_encoder_init(&s, 16U, 1, true, true);
    robot_encoder_sample(&s, 12U, 30U, true);
    robot_encoder_sample(&s, 12U, 30U, true);
    CHECK(s.continuity_valid);
    robot_encoder_sample(&s, 13U, 30U, true);
    CHECK(!s.continuity_valid && s.reason == ROBOT_ENCODER_RATE_BOUND);
    return 0;
}

int main(int argc, char **argv)
{
    static const struct {
        const char *name;
        int (*run)(void);
    } cases[] = {
        {"boot_zero", boot_zero}, {"signed_wheels", signed_wheels},
        {"wrap16", wrap16}, {"wrap32", wrap32}, {"half_range", half_range},
        {"position_limits", position_limits}, {"gap_continuity", gap_continuity},
        {"stale_boundary", stale_boundary}, {"tick_wrap", tick_wrap},
        {"capture_failure", capture_failure}, {"unverified", unverified},
        {"rate_and_zero", rate_and_zero},
        {"config_and_capture_age", config_and_capture_age}
    };
    size_t i;
    if (argc != 2) {
        fputs("Specify an encoder case name.\n", stderr);
        return 2;
    }
    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        if (strcmp(argv[1], cases[i].name) == 0) {
            if (!encoder_test_adapter_available()) {
                fputs("T007 encoder implementation adapter missing: intentional RED stage, "
                      "not a passing encoder test.\n", stderr);
                return 1;
            }
            return cases[i].run();
        }
    }
    fputs("Unknown encoder case.\n", stderr);
    return 2;
}
