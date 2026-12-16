/* T032: PC tests for driving outputs: how a wheel percent becomes the two
 * PWM (pulse-width modulation) values of one BTS7960 motor driver.
 *
 * Rules checked here (contracts/hardware.md, "Electrical state contract"):
 *   - FORWARD: RPWM gets the duty, LPWM stays 0. REVERSE: the other way round.
 *     The two inputs of one driver are never both above 0.
 *   - Each wheel has its own sign: left forward and right reverse is fine.
 *   - A zero wheel is off: its EN (driver enable) pins stay low.
 *   - Duty in counts = period * percent / 100. 100 % is the full period
 *     (ARR + 1), so the output is high for the whole period.
 *   - Only a new duty in the same direction is changed with the drivers on
 *     (owner decision 2026-12-16). Every other change goes: EN low -> safe
 *     outputs -> new outputs confirmed -> EN high.
 *
 * What the tests do not prove: that both wheels change at the same moment
 * on the real board. That needs a measurement on the real signals (D-SKEW).
 *
 * Every test case is a function that returns 0 when it passes.
 */
#include "hardware_test_adapter.h"

#include <stdio.h>
#include <string.h>

/* Stop the test case and print the failed line when a condition is false. */
#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "line %d: %s\n", __LINE__, #condition); \
        return 1; \
    } \
} while (0)

/* Index of the two PWM inputs of one driver in FakeRobotHw. */
#define RPWM 0 /* forward input */
#define LPWM 1 /* reverse input */

/* EN pins of each wheel: left PD2/PD3, right PD0/PD1. */
#define LEFT_EN_PINS 12u
#define RIGHT_EN_PINS 3u

/* The rig is large, so it lives here and not on the stack. */
static HardwareTestRig rig;

static uint8_t en_pins_of(unsigned wheel)
{
    if (wheel == ROBOT_WHEEL_LEFT) {
        return LEFT_EN_PINS;
    }
    return RIGHT_EN_PINS;
}

/* One wheel request for a percent: plus forward, minus reverse, zero off. */
static RobotActuatorState wheel_request(int16_t percent)
{
    RobotActuatorState wheel;

    memset(&wheel, 0, sizeof(wheel));
    wheel.demand_percent = percent;
    if (percent > 0) {
        wheel.mode = ROBOT_MOTOR_FORWARD;
        wheel.enable_requested = true;
    } else if (percent < 0) {
        wheel.mode = ROBOT_MOTOR_REVERSE;
        wheel.enable_requested = true;
    } else {
        wheel.mode = ROBOT_MOTOR_DISABLED;
    }
    return wheel;
}

/* Ask the real hardware code for one pair of percents.
 * The step list (trace) is cleared first, so it shows only this call. */
static RobotHwResult drive(int16_t left_percent, int16_t right_percent)
{
    RobotActuatorPair pair;

    rig.initial_outputs = rig.hw;
    rig.trace_count = 0u;
    rig.trace_overflow = false;

    memset(&pair, 0, sizeof(pair));
    pair.wheel[ROBOT_WHEEL_LEFT] = wheel_request(left_percent);
    pair.wheel[ROBOT_WHEEL_RIGHT] = wheel_request(right_percent);
    return hardware_test_apply(&rig, &pair);
}

/* Check what one wheel really outputs now (applied values, not pending ones). */
static int check_output(unsigned wheel, uint32_t rpwm, uint32_t lpwm, bool enabled)
{
    uint8_t pins = en_pins_of(wheel);

    CHECK(rig.hw.pwm_applied[wheel][RPWM] == rpwm);
    CHECK(rig.hw.pwm_applied[wheel][LPWM] == lpwm);
    if (enabled) {
        CHECK((rig.hw.en_mask & pins) == pins);
    } else {
        CHECK((rig.hw.en_mask & pins) == 0u);
    }
    return 0;
}

/* Which input of one driver is above 0. */
typedef enum {
    INPUT_NONE,    /* both 0 */
    INPUT_FORWARD, /* RPWM */
    INPUT_REVERSE  /* LPWM */
} ActiveInput;

static ActiveInput active_input(const uint32_t pwm[2])
{
    if (pwm[RPWM] != 0u) {
        return INPUT_FORWARD;
    }
    if (pwm[LPWM] != 0u) {
        return INPUT_REVERSE;
    }
    return INPUT_NONE;
}

/* Walk through every recorded step of the last call and check the safety rules:
 *   - the two inputs of one driver are never both above 0
 *     (neither the applied values nor the written, still pending ones);
 *   - while a wheel's EN stays high, its active input stays the same:
 *     only the duty may change. Turning round, starting from off and going to
 *     brake need EN low first;
 *   - when EN goes high, the applied outputs equal the written ones. */
static int check_every_step(void)
{
    FakeRobotHw before = rig.initial_outputs;

    CHECK(!rig.trace_overflow);
    for (uint32_t i = 0u; i < rig.trace_count; ++i) {
        const HardwareTestEvent *step = &rig.trace[i];
        unsigned wheel = (unsigned)step->wheel;

        for (unsigned w = 0u; w < ROBOT_WHEEL_COUNT; ++w) {
            uint8_t pins = en_pins_of(w);
            bool was_enabled = (before.en_mask & pins) == pins;
            bool is_enabled = (step->outputs.en_mask & pins) == pins;
            ActiveInput old_input = active_input(before.pwm_applied[w]);
            ActiveInput new_input = active_input(step->outputs.pwm_applied[w]);
            ActiveInput written_input = active_input(step->outputs.pwm_pending[w]);

            CHECK(!(step->outputs.pwm_applied[w][RPWM] != 0u
                    && step->outputs.pwm_applied[w][LPWM] != 0u));
            CHECK(!(step->outputs.pwm_pending[w][RPWM] != 0u
                    && step->outputs.pwm_pending[w][LPWM] != 0u));

            if (was_enabled && is_enabled) {
                CHECK(new_input == old_input);
                CHECK(written_input == new_input);
            }
        }

        if (step->kind == HW_TEST_ENABLE) {
            CHECK(step->outputs.pwm_applied[wheel][RPWM] == step->outputs.pwm_pending[wheel][RPWM]);
            CHECK(step->outputs.pwm_applied[wheel][LPWM] == step->outputs.pwm_pending[wheel][LPWM]);
        }
        before = step->outputs;
    }
    return 0;
}

/* True when the last call had an EN-low step (inhibit). */
static bool had_inhibit(void)
{
    for (uint32_t i = 0u; i < rig.trace_count; ++i) {
        if (rig.trace[i].kind == HW_TEST_INHIBIT) {
            return true;
        }
    }
    return false;
}

/* True when both wheels' EN stayed high in every step of the last call. */
static bool enable_stayed_high(void)
{
    if (rig.initial_outputs.en_mask != 15u) {
        return false;
    }
    for (uint32_t i = 0u; i < rig.trace_count; ++i) {
        if (rig.trace[i].outputs.en_mask != 15u) {
            return false;
        }
    }
    return true;
}

/* Start every case from a fresh rig: both wheels off, period 100 counts. */
static void start(void)
{
    hardware_test_init(&rig);
}


/* ------------------------------------------------------------------------
 * Signs and directions
 * ------------------------------------------------------------------------ */

/* Left forward and right reverse at the same time: each wheel uses only its
 * own direction input. */
static int signs_are_independent(void)
{
    start();

    CHECK(drive(60, -40) == ROBOT_HW_OK);
    CHECK(check_output(ROBOT_WHEEL_LEFT, 60u, 0u, true) == 0);
    CHECK(check_output(ROBOT_WHEEL_RIGHT, 0u, 40u, true) == 0);
    CHECK(check_every_step() == 0);

    CHECK(drive(-25, 75) == ROBOT_HW_OK);
    CHECK(check_output(ROBOT_WHEEL_LEFT, 0u, 25u, true) == 0);
    CHECK(check_output(ROBOT_WHEEL_RIGHT, 75u, 0u, true) == 0);
    CHECK(check_every_step() == 0);
    return 0;
}

/* A zero wheel is off: EN low, both inputs 0. The other wheel drives. */
static int zero_wheel_is_off(void)
{
    start();

    CHECK(drive(0, 80) == ROBOT_HW_OK);
    CHECK(check_output(ROBOT_WHEEL_LEFT, 0u, 0u, false) == 0);
    CHECK(check_output(ROBOT_WHEEL_RIGHT, 80u, 0u, true) == 0);

    CHECK(drive(-80, 0) == ROBOT_HW_OK);
    CHECK(check_output(ROBOT_WHEEL_LEFT, 0u, 80u, true) == 0);
    CHECK(check_output(ROBOT_WHEEL_RIGHT, 0u, 0u, false) == 0);
    CHECK(check_every_step() == 0);
    return 0;
}

/* Every percent from -100 to 100 on both wheels gives exactly that many counts
 * (period 100) on the right input, and 0 on the other one. */
static int every_percent_maps_to_counts(void)
{
    start();

    for (int percent = -100; percent <= 100; ++percent) {
        uint32_t counts;
        int16_t left = (int16_t)percent;
        int16_t right = (int16_t)(-percent);

        CHECK(drive(left, right) == ROBOT_HW_OK);
        CHECK(check_every_step() == 0);

        if (percent > 0) {
            counts = (uint32_t)percent;
            CHECK(check_output(ROBOT_WHEEL_LEFT, counts, 0u, true) == 0);
            CHECK(check_output(ROBOT_WHEEL_RIGHT, 0u, counts, true) == 0);
        } else if (percent < 0) {
            counts = (uint32_t)(-percent);
            CHECK(check_output(ROBOT_WHEEL_LEFT, 0u, counts, true) == 0);
            CHECK(check_output(ROBOT_WHEEL_RIGHT, counts, 0u, true) == 0);
        } else {
            CHECK(check_output(ROBOT_WHEEL_LEFT, 0u, 0u, false) == 0);
            CHECK(check_output(ROBOT_WHEEL_RIGHT, 0u, 0u, false) == 0);
        }
    }
    return 0;
}


/* ------------------------------------------------------------------------
 * Duty in counts for other timer periods
 * ------------------------------------------------------------------------ */

/* Period 168 counts (ARR = 167): 100 % is the whole period (ARR + 1),
 * 50 % is 84, 1 % is 1 (1.68 rounded down). */
static int full_scale_is_whole_period(void)
{
    start();
    rig.period_counts = 168u;

    CHECK(drive(100, -100) == ROBOT_HW_OK);
    CHECK(check_output(ROBOT_WHEEL_LEFT, 168u, 0u, true) == 0);
    CHECK(check_output(ROBOT_WHEEL_RIGHT, 0u, 168u, true) == 0);

    CHECK(drive(50, -50) == ROBOT_HW_OK);
    CHECK(check_output(ROBOT_WHEEL_LEFT, 84u, 0u, true) == 0);
    CHECK(check_output(ROBOT_WHEEL_RIGHT, 0u, 84u, true) == 0);

    CHECK(drive(1, -1) == ROBOT_HW_OK);
    CHECK(check_output(ROBOT_WHEEL_LEFT, 1u, 0u, true) == 0);
    CHECK(check_output(ROBOT_WHEEL_RIGHT, 0u, 1u, true) == 0);
    CHECK(check_every_step() == 0);
    return 0;
}

/* Period shorter than 100 counts: 1 % would become 0 counts. EN high with both
 * inputs at 0 is BRAKE on the BTS7960, not driving. So such a timer setup is
 * refused: both wheels off, nothing driven. */
static int short_period_refused(void)
{
    start();
    rig.period_counts = 99u;

    CHECK(drive(1, 1) != ROBOT_HW_OK);
    CHECK(check_output(ROBOT_WHEEL_LEFT, 0u, 0u, false) == 0);
    CHECK(check_output(ROBOT_WHEEL_RIGHT, 0u, 0u, false) == 0);
    CHECK(check_every_step() == 0);
    return 0;
}

/* Period 65536 counts: 100 % (ARR + 1 = 65536) does not fit into the 16-bit
 * compare register, so the setup is refused too. */
static int period_too_long_refused(void)
{
    start();
    rig.period_counts = 65536u;

    CHECK(drive(100, 100) != ROBOT_HW_OK);
    CHECK(check_output(ROBOT_WHEEL_LEFT, 0u, 0u, false) == 0);
    CHECK(check_output(ROBOT_WHEEL_RIGHT, 0u, 0u, false) == 0);
    return 0;
}


/* ------------------------------------------------------------------------
 * Changes while driving
 * ------------------------------------------------------------------------ */

/* Same direction, new duty (owner decision 2026-12-16): the drivers stay on.
 * EN never goes low; only the duty changes; the other input stays 0. */
static int same_direction_keeps_enable(void)
{
    start();

    CHECK(drive(30, -30) == ROBOT_HW_OK);

    CHECK(drive(70, -55) == ROBOT_HW_OK);
    CHECK(rig.trace_count > 0u);
    CHECK(!had_inhibit());
    CHECK(enable_stayed_high());
    CHECK(check_every_step() == 0);
    CHECK(check_output(ROBOT_WHEEL_LEFT, 70u, 0u, true) == 0);
    CHECK(check_output(ROBOT_WHEEL_RIGHT, 0u, 55u, true) == 0);

    /* Slower again, still the same directions. */
    CHECK(drive(1, -100) == ROBOT_HW_OK);
    CHECK(!had_inhibit());
    CHECK(enable_stayed_high());
    CHECK(check_every_step() == 0);
    CHECK(check_output(ROBOT_WHEEL_LEFT, 1u, 0u, true) == 0);
    CHECK(check_output(ROBOT_WHEEL_RIGHT, 0u, 100u, true) == 0);
    return 0;
}

/* The timer does not confirm the new duty while the drivers stay on:
 * both drivers are turned off (EN low). */
static int duty_change_commit_failure(void)
{
    start();

    CHECK(drive(30, 30) == ROBOT_HW_OK);
    rig.fail_commit = true;
    CHECK(drive(60, 60) != ROBOT_HW_OK);
    CHECK(rig.hw.en_mask == 0u);
    CHECK(check_every_step() == 0);
    return 0;
}

/* A fatal fault while the new duty is being committed: both drivers off. */
static int duty_change_fatal_fault(void)
{
    start();

    CHECK(drive(30, 30) == ROBOT_HW_OK);
    rig.fault_on_uif_poll = 1u;
    CHECK(drive(60, 60) == ROBOT_HW_FAULT_LATCHED);
    CHECK(rig.hw.en_mask == 0u);
    CHECK(robot_hw_fault_latched());
    return 0;
}

/* One wheel keeps its direction, the other turns round in the same call:
 * the turning wheel needs the safe order, so both EN go low first. */
static int mixed_change_uses_safe_order(void)
{
    start();

    CHECK(drive(40, 40) == ROBOT_HW_OK);
    CHECK(drive(60, -40) == ROBOT_HW_OK);
    CHECK(had_inhibit());
    CHECK(rig.trace[0].kind == HW_TEST_INHIBIT);
    CHECK(check_every_step() == 0);
    CHECK(check_output(ROBOT_WHEEL_LEFT, 60u, 0u, true) == 0);
    CHECK(check_output(ROBOT_WHEEL_RIGHT, 0u, 40u, true) == 0);
    return 0;
}

/* One wheel starts from off while the other changes its duty: the starting
 * wheel needs the safe order, so EN go low first. */
static int start_from_off_uses_safe_order(void)
{
    start();

    CHECK(drive(0, 30) == ROBOT_HW_OK);
    CHECK(drive(20, 50) == ROBOT_HW_OK);
    CHECK(had_inhibit());
    CHECK(check_every_step() == 0);
    CHECK(check_output(ROBOT_WHEEL_LEFT, 20u, 0u, true) == 0);
    CHECK(check_output(ROBOT_WHEEL_RIGHT, 50u, 0u, true) == 0);
    return 0;
}

/* One wheel turns round (+50 -> -50) while the other keeps +30. The turning
 * wheel never has both inputs on; the other wheel ends with its old value. */
static int one_wheel_turns_round(void)
{
    start();

    CHECK(drive(50, 30) == ROBOT_HW_OK);
    CHECK(drive(-50, 30) == ROBOT_HW_OK);
    CHECK(had_inhibit());
    CHECK(check_every_step() == 0);
    CHECK(check_output(ROBOT_WHEEL_LEFT, 0u, 50u, true) == 0);
    CHECK(check_output(ROBOT_WHEEL_RIGHT, 30u, 0u, true) == 0);
    return 0;
}

/* The same pair again changes nothing: no EN pulse, no new steps. */
static int same_pair_no_pulse(void)
{
    start();

    CHECK(drive(40, -40) == ROBOT_HW_OK);
    CHECK(drive(40, -40) == ROBOT_HW_OK);
    CHECK(rig.trace_count == 0u);
    CHECK(check_output(ROBOT_WHEEL_LEFT, 40u, 0u, true) == 0);
    CHECK(check_output(ROBOT_WHEEL_RIGHT, 0u, 40u, true) == 0);
    return 0;
}

/* Driving, then both wheels zero: both EN low, all inputs 0. */
static int drive_to_off(void)
{
    start();

    CHECK(drive(90, -90) == ROBOT_HW_OK);
    CHECK(drive(0, 0) == ROBOT_HW_OK);
    CHECK(check_output(ROBOT_WHEEL_LEFT, 0u, 0u, false) == 0);
    CHECK(check_output(ROBOT_WHEEL_RIGHT, 0u, 0u, false) == 0);
    CHECK(rig.hw.en_mask == 0u);
    CHECK(check_every_step() == 0);
    return 0;
}


/* ------------------------------------------------------------------------
 * Test runner: CTest passes the case name as the only argument.
 * ------------------------------------------------------------------------ */

typedef struct {
    const char *name;
    int (*run)(void);
} TestCase;

static const TestCase test_cases[] = {
    {"signs_are_independent", signs_are_independent},
    {"zero_wheel_is_off", zero_wheel_is_off},
    {"every_percent_maps_to_counts", every_percent_maps_to_counts},
    {"full_scale_is_whole_period", full_scale_is_whole_period},
    {"short_period_refused", short_period_refused},
    {"period_too_long_refused", period_too_long_refused},
    {"same_direction_keeps_enable", same_direction_keeps_enable},
    {"duty_change_commit_failure", duty_change_commit_failure},
    {"duty_change_fatal_fault", duty_change_fatal_fault},
    {"mixed_change_uses_safe_order", mixed_change_uses_safe_order},
    {"start_from_off_uses_safe_order", start_from_off_uses_safe_order},
    {"one_wheel_turns_round", one_wheel_turns_round},
    {"same_pair_no_pulse", same_pair_no_pulse},
    {"drive_to_off", drive_to_off},
};

int main(int argc, char **argv)
{
    const size_t case_count = sizeof(test_cases) / sizeof(test_cases[0]);

    if (argc != 2) {
        fputs("Give one hardware drive case name.\n", stderr);
        return 2;
    }
    if (!hardware_test_adapter_available()) {
        fputs("Hardware test adapter missing.\n", stderr);
        return 1;
    }
    for (size_t i = 0u; i < case_count; ++i) {
        if (strcmp(argv[1], test_cases[i].name) == 0) {
            return test_cases[i].run();
        }
    }
    fputs("Unknown hardware drive case.\n", stderr);
    return 2;
}
