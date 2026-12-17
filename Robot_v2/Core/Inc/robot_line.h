#ifndef ROBOT_LINE_H
#define ROBOT_LINE_H

/* Building one text line of the bench link, step by step:
 *   "V1", then fields, then '*', CRC and LF (line feed).
 * Used by the replies (robot_link_service.c) and by telemetry
 * (robot_telemetry.c), so both write numbers and CRC the same way.
 *
 * Each step checks that there is room left. If a step does not fit, the line
 * is marked full and robot_line_finish() returns 0, so a cut line is never sent.
 * snprintf() is not used: the small C library on the board (newlib-nano)
 * does not print 64-bit numbers by default.
 *
 * Portable code: no HAL, no registers.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "robot_control.h"

typedef struct {
    char *out;
    size_t capacity;   /* bytes that may be written into out */
    size_t length;     /* bytes written so far */
    bool full;         /* true after a step did not fit */
} RobotLine;

/* Start an empty line that may use at most capacity bytes of out. */
void robot_line_start(RobotLine *line, char *out, size_t capacity);

/* Add text as it is (no space before it). */
void robot_line_add_text(RobotLine *line, const char *text);

/* Add a space and then the text (one field). */
void robot_line_add_field(RobotLine *line, const char *text);

/* Add a space and then a number in decimal, for example " 42" or " -17". */
void robot_line_add_unsigned(RobotLine *line, uint64_t value);
void robot_line_add_signed(RobotLine *line, int64_t value);

/* Add '*', the CRC-32 of everything written so far as 8 uppercase hex
 * digits, and the final LF. Returns the line length, or 0 when it did not fit. */
size_t robot_line_finish(RobotLine *line);

/* Name of a control state, as data-model.md writes it. */
const char *robot_line_state_name(RobotControlState state);

#endif
