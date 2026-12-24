#include "robot_telemetry.h"

#include "robot_line.h"

/* Telemetry snapshot and its three text lines (T037). See robot_telemetry.h.
 * Portable code: no HAL, no registers. */

/* ------------------------------------------------------------------------
 * Names, as data-model.md writes them
 * ------------------------------------------------------------------------ */

static const char *fault_reason_name(RobotFaultReason reason)
{
    switch (reason) {
    case ROBOT_FAULT_NONE:
        return "NONE";
    case ROBOT_FAULT_STARTUP:
        return "STARTUP";
    case ROBOT_FAULT_CAPTURE:
        return "CAPTURE";
    case ROBOT_FAULT_LINK:
        return "LINK";
    case ROBOT_FAULT_TIMEOUT:
        return "TIMEOUT";
    case ROBOT_FAULT_ASSERT:
        return "ASSERT";
    case ROBOT_FAULT_CPU_FAULT:
        return "CPU_FAULT";
    case ROBOT_FAULT_RESOURCE:
    default:
        return "RESOURCE";
    }
}

static const char *motor_mode_name(RobotMotorMode mode)
{
    switch (mode) {
    case ROBOT_MOTOR_FORWARD:
        return "FORWARD";
    case ROBOT_MOTOR_REVERSE:
        return "REVERSE";
    case ROBOT_MOTOR_BRAKE:
        return "BRAKE";
    case ROBOT_MOTOR_DISABLED:
    default:
        return "DISABLED";
    }
}

static const char *encoder_reason_name(RobotEncoderReason reason)
{
    switch (reason) {
    case ROBOT_ENCODER_INITIALIZING:
        return "INITIALIZING";
    case ROBOT_ENCODER_OK:
        return "OK";
    case ROBOT_ENCODER_GAP:
        return "GAP";
    case ROBOT_ENCODER_RATE_BOUND:
        return "RATE_BOUND";
    case ROBOT_ENCODER_CAPTURE_FAILURE:
        return "CAPTURE_FAILURE";
    case ROBOT_ENCODER_POSITION_OVERFLOW:
        return "POSITION_OVERFLOW";
    case ROBOT_ENCODER_UNVERIFIED_HARDWARE:
        return "UNVERIFIED_HARDWARE";
    case ROBOT_ENCODER_HALF_RANGE:
        return "HALF_RANGE";
    case ROBOT_ENCODER_INVALID_CONFIG:
    default:
        return "INVALID_CONFIG";
    }
}

/* ------------------------------------------------------------------------
 * Taking a snapshot
 * ------------------------------------------------------------------------ */

static void copy_wheel(RobotTelemetryWheel *out, const RobotEncoder *encoder, uint32_t now_ms)
{
    out->raw_count = encoder->raw_count;
    out->delta_counts = encoder->delta_counts;
    out->position_counts = encoder->position_counts;
    out->age_ms = robot_encoder_age_ms(encoder, now_ms);
    out->capture_valid = encoder->capture_valid;
    out->continuity_valid = encoder->continuity_valid;
    out->reason = encoder->reason;
}

void robot_telemetry_take(RobotTelemetrySnapshot *out, uint32_t snapshot_id, uint32_t now_ms,
                          const RobotControl *control, const RobotSession *session,
                          const RobotEncoder *left, const RobotEncoder *right,
                          const RobotTelemetryCounters *counters)
{
    out->snapshot_id = snapshot_id;

    /* A closed session is reported as "none" (0), even if old numbers remain. */
    if (session->session_open) {
        out->session = session->session;
        out->last_sequence = session->last_sequence;
    } else {
        out->session = 0u;
        out->last_sequence = 0u;
    }

    out->state = control->state;
    out->reason = control->reason;
    out->outputs = control->outputs;

    /* Unsigned subtraction also works when the millisecond tick wrapped. */
    if (control->move_seen) {
        out->command_age_ms = now_ms - control->lease_accepted_ms;
    } else {
        out->command_age_ms = ROBOT_TELEMETRY_NO_COMMAND_AGE;
    }

    copy_wheel(&out->wheel[ROBOT_WHEEL_LEFT], left, now_ms);
    copy_wheel(&out->wheel[ROBOT_WHEEL_RIGHT], right, now_ms);

    out->counters = *counters;
}

/* ------------------------------------------------------------------------
 * Writing the three lines
 * ------------------------------------------------------------------------ */

/* Turn a bool into the 0/1 field the contract asks for. */
static uint64_t bool_number(bool value)
{
    if (value) {
        return 1u;
    }
    return 0u;
}

/* V1 STATE <boot_id> <snap> <session> <state> <reason> <left_pct> <right_pct>
 *          <left_mode> <right_mode> <last_seq> <command_age_ms>
 * Returns the length, or 0 when it did not fit. */
static size_t write_state_line(const RobotTelemetrySnapshot *snapshot, const char *boot_id,
                               char *out, size_t capacity)
{
    const RobotActuatorState *left = &snapshot->outputs.wheel[ROBOT_WHEEL_LEFT];
    const RobotActuatorState *right = &snapshot->outputs.wheel[ROBOT_WHEEL_RIGHT];
    RobotLine line;

    robot_line_start(&line, out, capacity);
    robot_line_add_text(&line, "V1");
    robot_line_add_field(&line, "STATE");
    robot_line_add_field(&line, boot_id);
    robot_line_add_unsigned(&line, snapshot->snapshot_id);
    robot_line_add_unsigned(&line, snapshot->session);
    robot_line_add_field(&line, robot_line_state_name(snapshot->state));
    robot_line_add_field(&line, fault_reason_name(snapshot->reason));
    robot_line_add_signed(&line, left->demand_percent);
    robot_line_add_signed(&line, right->demand_percent);
    robot_line_add_field(&line, motor_mode_name(left->mode));
    robot_line_add_field(&line, motor_mode_name(right->mode));
    robot_line_add_unsigned(&line, snapshot->last_sequence);
    robot_line_add_unsigned(&line, snapshot->command_age_ms);
    return robot_line_finish(&line);
}

/* V1 ENC <boot_id> <snap> <L|R> <raw> <delta> <position> <age_ms>
 *        <capture_valid> <continuity_valid> <reason>
 * Returns the length, or 0 when it did not fit. */
static size_t write_encoder_line(const RobotTelemetrySnapshot *snapshot, const char *boot_id,
                                 RobotWheel wheel, char *out, size_t capacity)
{
    const RobotTelemetryWheel *values = &snapshot->wheel[wheel];
    RobotLine line;

    robot_line_start(&line, out, capacity);
    robot_line_add_text(&line, "V1");
    robot_line_add_field(&line, "ENC");
    robot_line_add_field(&line, boot_id);
    robot_line_add_unsigned(&line, snapshot->snapshot_id);
    if (wheel == ROBOT_WHEEL_LEFT) {
        robot_line_add_field(&line, "L");
    } else {
        robot_line_add_field(&line, "R");
    }
    robot_line_add_unsigned(&line, values->raw_count);
    robot_line_add_signed(&line, values->delta_counts);
    robot_line_add_signed(&line, values->position_counts);
    robot_line_add_unsigned(&line, values->age_ms);
    robot_line_add_unsigned(&line, bool_number(values->capture_valid));
    robot_line_add_unsigned(&line, bool_number(values->continuity_valid));
    robot_line_add_field(&line, encoder_reason_name(values->reason));
    return robot_line_finish(&line);
}

/* Room for the next line: what is left of the set buffer, but never more than
 * one line may have. */
static size_t room_for_next_line(size_t used)
{
    size_t left = ROBOT_TELEMETRY_SET_MAX_BYTES - used;

    if (left > ROBOT_LINK_MAX_WIRE_BYTES) {
        return ROBOT_LINK_MAX_WIRE_BYTES;
    }
    return left;
}

size_t robot_telemetry_format_set(const RobotTelemetrySnapshot *snapshot, const char *boot_id,
                                  char out[ROBOT_TELEMETRY_SET_MAX_BYTES])
{
    size_t used = 0u;
    size_t length;

    if (boot_id == NULL) {
        return 0u;
    }

    length = write_state_line(snapshot, boot_id, &out[used], room_for_next_line(used));
    if (length == 0u) {
        return 0u;
    }
    used = used + length;

    length = write_encoder_line(snapshot, boot_id, ROBOT_WHEEL_LEFT,
                                &out[used], room_for_next_line(used));
    if (length == 0u) {
        return 0u;
    }
    used = used + length;

    length = write_encoder_line(snapshot, boot_id, ROBOT_WHEEL_RIGHT,
                                &out[used], room_for_next_line(used));
    if (length == 0u) {
        return 0u;
    }
    used = used + length;

    return used;
}
