#ifndef ROBOT_TELEMETRY_H
#define ROBOT_TELEMETRY_H

/* Telemetry: what the board reports about itself every 100 ms
 * (contracts/motor-link.md, section "Telemetry").
 *
 * One report ("snapshot") is three text lines with the same snapshot ID:
 *   V1 STATE <boot_id> <snap> <session> <state> <reason> <left_pct> <right_pct>
 *            <left_mode> <right_mode> <last_seq> <command_age_ms>*CRC
 *   V1 ENC <boot_id> <snap> L <raw> <delta> <position> <age_ms>
 *          <capture_valid> <continuity_valid> <reason>*CRC
 *   V1 ENC <boot_id> <snap> R ... (the same for the right wheel)
 *
 * Two steps, kept apart on purpose:
 *   1. robot_telemetry_take() copies all values into one snapshot. This is a
 *      plain value copy: later changes to control, session or encoders do not
 *      change a snapshot that was already taken.
 *   2. robot_telemetry_format_set() writes the three lines from that copy.
 *      Formatting never reads live data, so it may run outside any lock.
 *
 * Portable code: no HAL, no registers. Tested on the PC (Tests/test_telemetry.c).
 * State is the requested electrical state. BRAKE does not mean the wheels
 * stand still, and a valid encoder does not prove a healthy cable.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "robot_control.h"
#include "robot_encoder.h"
#include "robot_link.h"
#include "robot_session.h"

/* command_age_ms when no MOVE with a speed above 0 was accepted since start. */
#define ROBOT_TELEMETRY_NO_COMMAND_AGE UINT32_C(4294967295)

/* An encoder sample older than this is stale (data-model.md). The ENC line
 * shows the real age; the bench computer decides "stale" from it. */
#define ROBOT_TELEMETRY_STALE_MS UINT32_C(100)

/* Longest set of three lines, including room for an optional CR on each line
 * (contract bound). The longest possible set without CR is 468 bytes. */
#define ROBOT_TELEMETRY_SET_MAX_BYTES 480u

/* One wheel's encoder values inside a snapshot. */
typedef struct {
    uint32_t raw_count;
    int64_t delta_counts;
    int64_t position_counts;
    uint32_t age_ms;          /* snapshot time minus time of the last good sample */
    bool capture_valid;
    bool continuity_valid;
    RobotEncoderReason reason;
} RobotTelemetryWheel;

/* One complete report, copied by value. */
typedef struct {
    uint32_t snapshot_id;      /* goes up by 1 per report; wraps from 4294967295 to 0 */
    uint64_t session;          /* 0 = no open session */
    uint64_t last_sequence;    /* 0 = no MOVE/STOP accepted in this session */
    RobotControlState state;
    RobotFaultReason reason;
    RobotActuatorPair outputs; /* requested percent and mode per wheel */
    uint32_t command_age_ms;   /* ROBOT_TELEMETRY_NO_COMMAND_AGE = none */
    RobotTelemetryWheel wheel[ROBOT_WHEEL_COUNT];
} RobotTelemetrySnapshot;

/* Copy everything into *out at time now_ms. All pointers must be valid.
 * A closed session gives session 0 and last_sequence 0. */
void robot_telemetry_take(RobotTelemetrySnapshot *out, uint32_t snapshot_id, uint32_t now_ms,
                          const RobotControl *control, const RobotSession *session,
                          const RobotEncoder *left, const RobotEncoder *right);

/* Write the three lines (STATE, ENC L, ENC R), each with '*', CRC and '\n',
 * one after another into out. Returns the total number of bytes, or 0 when
 * boot_id is NULL (a link without boot ID sends no telemetry). Never writes a
 * part of a set. */
size_t robot_telemetry_format_set(const RobotTelemetrySnapshot *snapshot, const char *boot_id,
                                  char out[ROBOT_TELEMETRY_SET_MAX_BYTES]);

#endif
