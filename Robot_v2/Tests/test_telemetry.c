/* T036: PC tests for telemetry (robot_telemetry.h).
 *
 * Telemetry is the report the board sends every 100 ms: one STATE line and
 * one ENC line per wheel, all three with the same snapshot ID
 * (contracts/motor-link.md, section "Telemetry").
 *
 * Words used here:
 *   snapshot  - one copied report (RobotTelemetrySnapshot).
 *   set       - the three text lines made from one snapshot.
 *   boot ID   - random 32-digit number the MCU makes at every start.
 *
 * Written before the code (T036); the code is Core/Src/robot_telemetry.c (T037).
 * Every test case is a function that returns 0 when it passes.
 *
 * What is NOT tested here, and where it is:
 *   - "no complete set for more than 200 ms -> status unavailable" is a rule
 *     for the bench computer: Tools/test_motor_bench.py (T039).
 *   - no torn 64-bit values while the control task changes them: that needs
 *     two tasks on the board; T037 adds the lock and T040 checks it there.
 */
#include "control_test_adapter.h"
#include "robot_line.h"
#include "robot_link_service.h"
#include "robot_telemetry.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Stop the test case and print the failed line when a condition is false. */
#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "line %d: %s\n", __LINE__, #condition); \
        return 1; \
    } \
} while (0)

#define BOOT "0123456789ABCDEF0123456789ABCDEF"

/* Most fields a line can have, plus room for one more to catch extras. */
#define MAX_TEST_FIELDS 16u

static ControlTestRig rig;
static RobotSession session;
static RobotEncoder left_encoder;
static RobotEncoder right_encoder;
static RobotTelemetrySnapshot snapshot;
static RobotTelemetryCounters counters;
static char set_text[ROBOT_TELEMETRY_SET_MAX_BYTES + 1u];

/* The three lines of one set, each without its '\n', as separate strings. */
static char lines[3][ROBOT_LINK_MAX_WIRE_BYTES + 1u];
static size_t line_lengths[3];   /* with '\n' */

/* ------------------------------------------------------------------------
 * Small steps
 * ------------------------------------------------------------------------ */

/* Ready control, closed session, both encoders started. */
static void start(void)
{
    control_test_init(&rig);
    (void)control_test_ready(&rig);
    robot_session_init(&session, BOOT);
    robot_encoder_init(&left_encoder, 32u, 1, true, true);
    robot_encoder_init(&right_encoder, 16u, -1, true, true);
    memset(&snapshot, 0, sizeof(snapshot));
    memset(&counters, 0, sizeof(counters));
}

static void take(uint32_t snapshot_id, uint32_t now_ms)
{
    robot_telemetry_take(&snapshot, snapshot_id, now_ms, &rig.control, &session,
                         &left_encoder, &right_encoder, &counters);
}

/* Format the snapshot and split the result into three lines.
 * Returns false when the result is not exactly three '\n'-ended lines. */
static bool format_and_split(void)
{
    size_t total;
    size_t start_of_line = 0u;
    size_t line_count = 0u;

    memset(set_text, 0, sizeof(set_text));
    total = robot_telemetry_format_set(&snapshot, BOOT, set_text);
    if (total == 0u || total > ROBOT_TELEMETRY_SET_MAX_BYTES) {
        return false;
    }

    for (size_t i = 0u; i < total; ++i) {
        if (set_text[i] != '\n') {
            continue;
        }
        if (line_count == 3u) {
            return false;   /* more than three lines */
        }
        size_t length = i - start_of_line;   /* without '\n' */
        if (length > ROBOT_LINK_MAX_WIRE_BYTES - 1u) {
            return false;
        }
        memcpy(lines[line_count], &set_text[start_of_line], length);
        lines[line_count][length] = '\0';
        line_lengths[line_count] = length + 1u;
        line_count = line_count + 1u;
        start_of_line = i + 1u;
    }
    return line_count == 3u && start_of_line == total;
}

/* True when the line ends with '*' and the right 8-digit CRC of the text before it. */
static bool crc_is_right(const char *line)
{
    const char *star = strrchr(line, '*');
    char expected[9];
    uint32_t crc;

    if (star == NULL || strlen(star + 1) != 8u) {
        return false;
    }
    crc = robot_link_crc32(line, (size_t)(star - line));
    snprintf(expected, sizeof(expected), "%08lX", (unsigned long)crc);
    return strcmp(star + 1, expected) == 0;
}

/* Copy field number `index` (0 = "V1") of a line into out, without the CRC
 * part. Returns false when the line has fewer fields. */
static bool field_of(const char *line, size_t index, char *out, size_t out_size)
{
    size_t field = 0u;
    size_t used = 0u;

    for (size_t i = 0u; line[i] != '\0' && line[i] != '*'; ++i) {
        if (line[i] == ' ') {
            if (field == index) {
                break;
            }
            field = field + 1u;
            continue;
        }
        if (field == index) {
            if (used + 1u >= out_size) {
                return false;
            }
            out[used] = line[i];
            used = used + 1u;
        }
    }
    out[used] = '\0';
    return field == index && used > 0u;
}

/* True when field `index` of the line is exactly `expected`. */
static bool field_is(const char *line, size_t index, const char *expected)
{
    char text[64];

    if (!field_of(line, index, text, sizeof(text))) {
        return false;
    }
    return strcmp(text, expected) == 0;
}

/* Number of fields before the CRC. */
static size_t field_count(const char *line)
{
    size_t count = 1u;

    for (size_t i = 0u; line[i] != '\0' && line[i] != '*'; ++i) {
        if (line[i] == ' ') {
            count = count + 1u;
        }
    }
    return count;
}

/* A snapshot with chosen values, without going through control. */
static void fill_snapshot(void)
{
    memset(&snapshot, 0, sizeof(snapshot));
    snapshot.snapshot_id = 42u;
    snapshot.session = 7u;
    snapshot.last_sequence = 12u;
    snapshot.state = ROBOT_CONTROL_DRIVE;
    snapshot.reason = ROBOT_FAULT_NONE;
    snapshot.outputs.wheel[ROBOT_WHEEL_LEFT].demand_percent = 30;
    snapshot.outputs.wheel[ROBOT_WHEEL_LEFT].mode = ROBOT_MOTOR_FORWARD;
    snapshot.outputs.wheel[ROBOT_WHEEL_RIGHT].demand_percent = -45;
    snapshot.outputs.wheel[ROBOT_WHEEL_RIGHT].mode = ROBOT_MOTOR_REVERSE;
    snapshot.command_age_ms = 20u;

    snapshot.wheel[ROBOT_WHEEL_LEFT].raw_count = 4000000000u;
    snapshot.wheel[ROBOT_WHEEL_LEFT].delta_counts = 25;
    snapshot.wheel[ROBOT_WHEEL_LEFT].position_counts = 1000;
    snapshot.wheel[ROBOT_WHEEL_LEFT].age_ms = 3u;
    snapshot.wheel[ROBOT_WHEEL_LEFT].capture_valid = true;
    snapshot.wheel[ROBOT_WHEEL_LEFT].continuity_valid = false;
    snapshot.wheel[ROBOT_WHEEL_LEFT].reason = ROBOT_ENCODER_UNVERIFIED_HARDWARE;

    snapshot.wheel[ROBOT_WHEEL_RIGHT].raw_count = 65535u;
    snapshot.wheel[ROBOT_WHEEL_RIGHT].delta_counts = -17;
    snapshot.wheel[ROBOT_WHEEL_RIGHT].position_counts = -2500;
    snapshot.wheel[ROBOT_WHEEL_RIGHT].age_ms = 4u;
    snapshot.wheel[ROBOT_WHEEL_RIGHT].capture_valid = true;
    snapshot.wheel[ROBOT_WHEEL_RIGHT].continuity_valid = true;
    snapshot.wheel[ROBOT_WHEEL_RIGHT].reason = ROBOT_ENCODER_OK;
}

/* ------------------------------------------------------------------------
 * Test cases: text lines
 * ------------------------------------------------------------------------ */

/* The STATE line carries every field in the contract order. */
static int state_line_fields(void)
{
    fill_snapshot();
    CHECK(format_and_split());

    CHECK(field_count(lines[0]) == 13u);
    CHECK(field_is(lines[0], 0u, "V1"));
    CHECK(field_is(lines[0], 1u, "STATE"));
    CHECK(field_is(lines[0], 2u, BOOT));
    CHECK(field_is(lines[0], 3u, "42"));
    CHECK(field_is(lines[0], 4u, "7"));
    CHECK(field_is(lines[0], 5u, "DRIVE"));
    CHECK(field_is(lines[0], 6u, "NONE"));
    CHECK(field_is(lines[0], 7u, "30"));
    CHECK(field_is(lines[0], 8u, "-45"));
    CHECK(field_is(lines[0], 9u, "FORWARD"));
    CHECK(field_is(lines[0], 10u, "REVERSE"));
    CHECK(field_is(lines[0], 11u, "12"));
    CHECK(field_is(lines[0], 12u, "20"));
    return 0;
}

/* Left and right are separate lines with their own values and signs. */
static int encoder_lines_independent(void)
{
    fill_snapshot();
    CHECK(format_and_split());

    CHECK(field_count(lines[1]) == 12u);
    CHECK(field_is(lines[1], 0u, "V1"));
    CHECK(field_is(lines[1], 1u, "ENC"));
    CHECK(field_is(lines[1], 2u, BOOT));
    CHECK(field_is(lines[1], 3u, "42"));
    CHECK(field_is(lines[1], 4u, "L"));
    CHECK(field_is(lines[1], 5u, "4000000000"));
    CHECK(field_is(lines[1], 6u, "25"));
    CHECK(field_is(lines[1], 7u, "1000"));
    CHECK(field_is(lines[1], 8u, "3"));
    CHECK(field_is(lines[1], 9u, "1"));
    CHECK(field_is(lines[1], 10u, "0"));
    CHECK(field_is(lines[1], 11u, "UNVERIFIED_HARDWARE"));

    CHECK(field_count(lines[2]) == 12u);
    CHECK(field_is(lines[2], 1u, "ENC"));
    CHECK(field_is(lines[2], 4u, "R"));
    CHECK(field_is(lines[2], 5u, "65535"));
    CHECK(field_is(lines[2], 6u, "-17"));
    CHECK(field_is(lines[2], 7u, "-2500"));
    CHECK(field_is(lines[2], 8u, "4"));
    CHECK(field_is(lines[2], 9u, "1"));
    CHECK(field_is(lines[2], 10u, "1"));
    CHECK(field_is(lines[2], 11u, "OK"));
    return 0;
}

/* Every line has a right CRC and fits in 256 bytes. */
static int lines_have_crc(void)
{
    fill_snapshot();
    CHECK(format_and_split());

    for (size_t i = 0u; i < 3u; ++i) {
        CHECK(crc_is_right(lines[i]));
        CHECK(line_lengths[i] <= ROBOT_LINK_MAX_WIRE_BYTES);
    }
    return 0;
}

/* All three lines carry the same boot ID and snapshot ID, also at the
 * largest ID, and the ID after it (0) is written as 0. */
static int snapshot_id_groups_lines(void)
{
    fill_snapshot();
    snapshot.snapshot_id = 4294967295u;
    CHECK(format_and_split());
    for (size_t i = 0u; i < 3u; ++i) {
        CHECK(field_is(lines[i], 2u, BOOT));
        CHECK(field_is(lines[i], 3u, "4294967295"));
    }

    snapshot.snapshot_id = 0u;
    CHECK(format_and_split());
    for (size_t i = 0u; i < 3u; ++i) {
        CHECK(field_is(lines[i], 3u, "0"));
    }
    return 0;
}

/* The longest values of every field still fit the contract bounds:
 * each line <= 256 bytes, the set <= 480 bytes even with a CR per line. */
static int largest_set_fits(void)
{
    size_t total;

    fill_snapshot();
    snapshot.snapshot_id = 4294967295u;
    snapshot.session = UINT64_MAX;
    snapshot.last_sequence = UINT64_MAX;
    snapshot.state = ROBOT_CONTROL_READY_DISABLED;      /* longest state name */
    snapshot.reason = ROBOT_FAULT_CPU_FAULT;             /* longest reason name */
    snapshot.outputs.wheel[ROBOT_WHEEL_LEFT].demand_percent = -100;
    snapshot.outputs.wheel[ROBOT_WHEEL_LEFT].mode = ROBOT_MOTOR_DISABLED;
    snapshot.outputs.wheel[ROBOT_WHEEL_RIGHT].demand_percent = -100;
    snapshot.outputs.wheel[ROBOT_WHEEL_RIGHT].mode = ROBOT_MOTOR_DISABLED;
    snapshot.command_age_ms = ROBOT_TELEMETRY_NO_COMMAND_AGE;
    for (size_t i = 0u; i < ROBOT_WHEEL_COUNT; ++i) {
        snapshot.wheel[i].raw_count = 4294967295u;
        snapshot.wheel[i].delta_counts = INT64_MIN;
        snapshot.wheel[i].position_counts = INT64_MIN;
        snapshot.wheel[i].age_ms = 4294967295u;
        snapshot.wheel[i].reason = ROBOT_ENCODER_UNVERIFIED_HARDWARE;
    }

    total = robot_telemetry_format_set(&snapshot, BOOT, set_text);
    CHECK(format_and_split());
    CHECK(total == 468u);                                   /* counted by hand */
    CHECK(total + 3u <= ROBOT_TELEMETRY_SET_MAX_BYTES);     /* + optional CR per line */
    for (size_t i = 0u; i < 3u; ++i) {
        CHECK(line_lengths[i] + 1u <= ROBOT_LINK_MAX_WIRE_BYTES);
    }
    CHECK(field_is(lines[0], 4u, "18446744073709551615"));
    CHECK(field_is(lines[0], 11u, "18446744073709551615"));
    CHECK(field_is(lines[0], 12u, "4294967295"));
    return 0;
}

/* 64-bit values are written in full, at both ends of their range. */
static int int64_extremes(void)
{
    fill_snapshot();
    snapshot.wheel[ROBOT_WHEEL_LEFT].position_counts = INT64_MIN;
    snapshot.wheel[ROBOT_WHEEL_RIGHT].position_counts = INT64_MAX;
    snapshot.wheel[ROBOT_WHEEL_LEFT].delta_counts = 0;
    CHECK(format_and_split());

    CHECK(field_is(lines[1], 7u, "-9223372036854775808"));
    CHECK(field_is(lines[2], 7u, "9223372036854775807"));
    CHECK(field_is(lines[1], 6u, "0"));
    return 0;
}

/* Without a boot ID nothing is written: never a part of a set. */
static int no_boot_id_no_lines(void)
{
    fill_snapshot();
    memset(set_text, 'x', sizeof(set_text));

    CHECK(robot_telemetry_format_set(&snapshot, NULL, set_text) == 0u);
    for (size_t i = 0u; i < sizeof(set_text); ++i) {
        CHECK(set_text[i] == 'x');
    }
    return 0;
}

/* The longest ACK fits the 210-byte bound, even with an optional CR. */
static int ack_fits_bound(void)
{
    RobotSessionReply reply;
    char out[ROBOT_LINK_MAX_WIRE_BYTES];
    size_t length;

    memset(&reply, 0, sizeof(reply));
    reply.kind = ROBOT_SESSION_REPLY_ACK;
    memcpy(reply.boot_id, BOOT, sizeof(BOOT));   /* sizeof also counts the end zero byte */
    reply.session = UINT64_MAX;
    reply.sequence = UINT64_MAX;
    reply.state = ROBOT_CONTROL_READY_DISABLED;

    length = robot_link_service_format_reply(&reply, out);
    CHECK(length > 0u);
    CHECK(length + 1u <= 210u);
    return 0;
}

/* ------------------------------------------------------------------------
 * Test cases: taking a snapshot from the live parts
 * ------------------------------------------------------------------------ */

/* The snapshot copies the values that are there when it is taken. */
static int take_copies_values(void)
{
    RobotDriveDemand demand = {30, -45};

    start();
    session.session_open = true;
    session.session = 7u;
    session.last_sequence = 12u;
    robot_encoder_sample(&left_encoder, 100u, 990u, true);
    robot_encoder_sample(&left_encoder, 125u, 1000u, true);
    robot_encoder_sample(&right_encoder, 500u, 990u, true);
    robot_encoder_sample(&right_encoder, 480u, 1000u, true);
    CHECK(robot_control_move(&rig.control, demand, 1000u) == ROBOT_CONTROL_ACCEPTED);

    take(42u, 1003u);

    CHECK(snapshot.snapshot_id == 42u);
    CHECK(snapshot.session == 7u);
    CHECK(snapshot.last_sequence == 12u);
    CHECK(snapshot.state == ROBOT_CONTROL_DRIVE);
    CHECK(snapshot.reason == rig.control.reason);
    CHECK(snapshot.outputs.wheel[ROBOT_WHEEL_LEFT].demand_percent == 30);
    CHECK(snapshot.outputs.wheel[ROBOT_WHEEL_RIGHT].demand_percent == -45);
    CHECK(snapshot.outputs.wheel[ROBOT_WHEEL_LEFT].mode
          == rig.control.outputs.wheel[ROBOT_WHEEL_LEFT].mode);
    CHECK(snapshot.outputs.wheel[ROBOT_WHEEL_RIGHT].mode
          == rig.control.outputs.wheel[ROBOT_WHEEL_RIGHT].mode);
    CHECK(snapshot.command_age_ms == 3u);

    CHECK(snapshot.wheel[ROBOT_WHEEL_LEFT].raw_count == left_encoder.raw_count);
    CHECK(snapshot.wheel[ROBOT_WHEEL_LEFT].delta_counts == left_encoder.delta_counts);
    CHECK(snapshot.wheel[ROBOT_WHEEL_LEFT].position_counts == left_encoder.position_counts);
    CHECK(snapshot.wheel[ROBOT_WHEEL_LEFT].capture_valid == left_encoder.capture_valid);
    CHECK(snapshot.wheel[ROBOT_WHEEL_LEFT].continuity_valid == left_encoder.continuity_valid);
    CHECK(snapshot.wheel[ROBOT_WHEEL_LEFT].reason == left_encoder.reason);
    CHECK(snapshot.wheel[ROBOT_WHEEL_LEFT].age_ms == 3u);

    CHECK(snapshot.wheel[ROBOT_WHEEL_RIGHT].raw_count == right_encoder.raw_count);
    CHECK(snapshot.wheel[ROBOT_WHEEL_RIGHT].delta_counts == right_encoder.delta_counts);
    CHECK(snapshot.wheel[ROBOT_WHEEL_RIGHT].position_counts == right_encoder.position_counts);
    CHECK(snapshot.wheel[ROBOT_WHEEL_RIGHT].reason == right_encoder.reason);
    CHECK(snapshot.wheel[ROBOT_WHEEL_RIGHT].age_ms == 3u);

    /* The two wheels moved in opposite directions; the copy keeps that. */
    CHECK(left_encoder.delta_counts != right_encoder.delta_counts);
    return 0;
}

/* A snapshot is a value: later changes do not reach it. */
static int snapshot_is_a_copy(void)
{
    char before[ROBOT_TELEMETRY_SET_MAX_BYTES + 1u];
    RobotDriveDemand demand = {30, 30};
    RobotDriveDemand other = {-60, 10};

    start();
    session.session_open = true;
    session.session = 3u;
    robot_encoder_sample(&left_encoder, 10u, 1000u, true);
    robot_encoder_sample(&right_encoder, 10u, 1000u, true);
    CHECK(robot_control_move(&rig.control, demand, 1000u) == ROBOT_CONTROL_ACCEPTED);
    take(1u, 1005u);
    CHECK(format_and_split());
    memcpy(before, set_text, sizeof(before));

    /* Everything changes after the snapshot was taken. */
    CHECK(robot_control_move(&rig.control, other, 1010u) == ROBOT_CONTROL_ACCEPTED);
    session.session = 4u;
    session.last_sequence = 99u;
    robot_encoder_sample(&left_encoder, 900u, 1010u, true);
    robot_encoder_sample(&right_encoder, 5u, 1010u, true);

    CHECK(format_and_split());
    CHECK(memcmp(before, set_text, sizeof(before)) == 0);
    return 0;
}

/* A closed session is reported as session 0 and sequence 0. */
static int closed_session_is_zero(void)
{
    start();
    session.session_open = false;
    session.session = 5u;
    session.last_sequence = 8u;

    take(1u, 1000u);

    CHECK(snapshot.session == 0u);
    CHECK(snapshot.last_sequence == 0u);
    return 0;
}

/* command_age_ms is "none" until a MOVE with a speed above 0 is accepted.
 * Then it counts from that MOVE; MOVE 0 0 does not restart it. */
static int command_age_after_move(void)
{
    RobotDriveDemand drive = {20, 0};
    RobotDriveDemand zero = {0, 0};

    start();
    take(1u, 500u);
    CHECK(snapshot.command_age_ms == ROBOT_TELEMETRY_NO_COMMAND_AGE);

    CHECK(robot_control_move(&rig.control, zero, 600u) == ROBOT_CONTROL_ACCEPTED);
    take(2u, 700u);
    CHECK(snapshot.command_age_ms == ROBOT_TELEMETRY_NO_COMMAND_AGE);

    CHECK(robot_control_move(&rig.control, drive, 1000u) == ROBOT_CONTROL_ACCEPTED);
    take(3u, 1250u);
    CHECK(snapshot.command_age_ms == 250u);

    CHECK(robot_control_move(&rig.control, zero, 1300u) == ROBOT_CONTROL_ACCEPTED);
    take(4u, 1400u);
    CHECK(snapshot.command_age_ms == 400u);
    return 0;
}

/* An old encoder sample is shown with its real age (here 101 ms, stale).
 * The board does not hide it or mark it invalid; the bench computer decides
 * "stale" from the age. */
static int stale_sample_shows_real_age(void)
{
    start();
    robot_encoder_sample(&left_encoder, 50u, 1000u, true);
    robot_encoder_sample(&left_encoder, 60u, 1010u, true);
    robot_encoder_sample(&right_encoder, 50u, 1000u, true);
    robot_encoder_sample(&right_encoder, 40u, 1010u, true);

    take(9u, 1111u);
    CHECK(snapshot.wheel[ROBOT_WHEEL_LEFT].age_ms == 101u);
    CHECK(snapshot.wheel[ROBOT_WHEEL_LEFT].age_ms > ROBOT_TELEMETRY_STALE_MS);
    CHECK(robot_encoder_is_stale(&left_encoder, 1111u));
    CHECK(snapshot.wheel[ROBOT_WHEEL_LEFT].capture_valid == left_encoder.capture_valid);

    CHECK(format_and_split());
    CHECK(field_is(lines[1], 8u, "101"));
    CHECK(field_is(lines[2], 8u, "101"));
    return 0;
}

/* BRAKE is an electrical state, not proof of standstill: the STATE line says
 * BRAKE, and the ENC lines still show the wheels' real movement. */
static int brake_is_not_standstill(void)
{
    RobotDriveDemand drive = {40, 40};

    start();
    session.session_open = true;
    session.session = 2u;
    robot_encoder_sample(&left_encoder, 1000u, 990u, true);
    robot_encoder_sample(&right_encoder, 1000u, 990u, true);
    CHECK(robot_control_move(&rig.control, drive, 1000u) == ROBOT_CONTROL_ACCEPTED);
    CHECK(robot_control_stop(&rig.control) == ROBOT_CONTROL_ACCEPTED);

    /* The wheels still roll a little after the brake started. */
    robot_encoder_sample(&left_encoder, 1007u, 1010u, true);
    robot_encoder_sample(&right_encoder, 994u, 1010u, true);
    take(5u, 1012u);
    CHECK(format_and_split());

    CHECK(field_is(lines[0], 5u, "BRAKE"));
    CHECK(field_is(lines[0], 9u, "BRAKE"));
    CHECK(field_is(lines[0], 10u, "BRAKE"));
    CHECK(left_encoder.delta_counts != 0);
    CHECK(right_encoder.delta_counts != 0);
    CHECK(!field_is(lines[1], 6u, "0"));
    CHECK(!field_is(lines[2], 6u, "0"));
    return 0;
}

/* A MOVE at tick 0 still counts: "never" is not the same as "at time 0". */
static int command_age_from_tick_zero(void)
{
    RobotDriveDemand drive = {20, 0};

    start();
    CHECK(robot_control_move(&rig.control, drive, 0u) == ROBOT_CONTROL_ACCEPTED);
    take(1u, 30u);
    CHECK(snapshot.command_age_ms == 30u);
    return 0;
}

/* The line builder never writes past its room: a line that does not fit
 * gives 0, so it is never sent. Real telemetry lines are far shorter than
 * 256 bytes, so this is checked here with a small room of 12 bytes. */
static int line_too_long_gives_zero(void)
{
    char out[64];
    RobotLine line;

    memset(out, 'x', sizeof(out));
    robot_line_start(&line, out, 12u);
    robot_line_add_text(&line, "V1");
    robot_line_add_field(&line, "STATE");
    CHECK(robot_line_finish(&line) == 0u);   /* "V1 STATE*" + 8 + LF = 18 > 12 */
    for (size_t i = 12u; i < sizeof(out); ++i) {
        CHECK(out[i] == 'x');                  /* nothing written past the room */
    }

    robot_line_start(&line, out, 18u);
    robot_line_add_text(&line, "V1");
    robot_line_add_field(&line, "STATE");
    CHECK(robot_line_finish(&line) == 18u);  /* exactly fits */
    return 0;
}

/* The link error counters are copied into the snapshot. */
static int counters_copied(void)
{
    start();
    counters.rx_overflows = 1u;
    counters.uart_errors = 2u;
    counters.frames_refused = 3u;
    counters.replies_dropped = 4294967295u;

    take(1u, 1000u);

    CHECK(snapshot.counters.rx_overflows == 1u);
    CHECK(snapshot.counters.uart_errors == 2u);
    CHECK(snapshot.counters.frames_refused == 3u);
    CHECK(snapshot.counters.replies_dropped == 4294967295u);
    return 0;
}

/* ------------------------------------------------------------------------
 * Case table
 * ------------------------------------------------------------------------ */

typedef struct {
    const char *name;
    int (*run)(void);
} TestCase;

static const TestCase test_cases[] = {
    {"state_line_fields", state_line_fields},
    {"encoder_lines_independent", encoder_lines_independent},
    {"lines_have_crc", lines_have_crc},
    {"snapshot_id_groups_lines", snapshot_id_groups_lines},
    {"largest_set_fits", largest_set_fits},
    {"int64_extremes", int64_extremes},
    {"no_boot_id_no_lines", no_boot_id_no_lines},
    {"ack_fits_bound", ack_fits_bound},
    {"take_copies_values", take_copies_values},
    {"snapshot_is_a_copy", snapshot_is_a_copy},
    {"closed_session_is_zero", closed_session_is_zero},
    {"command_age_after_move", command_age_after_move},
    {"stale_sample_shows_real_age", stale_sample_shows_real_age},
    {"brake_is_not_standstill", brake_is_not_standstill},
    {"command_age_from_tick_zero", command_age_from_tick_zero},
    {"counters_copied", counters_copied},
    {"line_too_long_gives_zero", line_too_long_gives_zero},
};

int main(int argc, char **argv)
{
    const size_t case_count = sizeof(test_cases) / sizeof(test_cases[0]);

    if (argc != 2) {
        fputs("Give one telemetry case name.\n", stderr);
        return 2;
    }
    for (size_t i = 0u; i < case_count; ++i) {
        if (strcmp(argv[1], test_cases[i].name) == 0) {
            return test_cases[i].run();
        }
    }
    fputs("Unknown telemetry case.\n", stderr);
    return 2;
}
