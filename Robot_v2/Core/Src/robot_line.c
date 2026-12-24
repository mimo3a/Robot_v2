#include "robot_line.h"

#include "robot_link.h"

/* See robot_line.h. Moved here from robot_link_service.c (T037), so that
 * telemetry writes its lines with the same code as the replies. */

/* Add one character, if there is room. */
static void add_char(RobotLine *line, char c)
{
    if (line->length >= line->capacity) {
        line->full = true;
        return;
    }
    line->out[line->length] = c;
    line->length = line->length + 1u;
}

/* Add the decimal digits of value, without a space.
 * The digits are made from the last one to the first one, then added
 * in the right order. uint64 has at most 20 digits. */
static void add_digits(RobotLine *line, uint64_t value)
{
    char digits[20];
    size_t count = 0u;

    do {
        uint64_t digit = value % 10u;
        digits[count] = (char)('0' + (char)digit);
        count = count + 1u;
        value = value / 10u;
    } while (value != 0u);

    while (count > 0u) {
        count = count - 1u;
        add_char(line, digits[count]);
    }
}

void robot_line_start(RobotLine *line, char *out, size_t capacity)
{
    line->out = out;
    line->capacity = capacity;
    line->length = 0u;
    line->full = false;
}

void robot_line_add_text(RobotLine *line, const char *text)
{
    size_t i = 0u;
    while (text[i] != '\0') {
        add_char(line, text[i]);
        i = i + 1u;
    }
}

void robot_line_add_field(RobotLine *line, const char *text)
{
    add_char(line, ' ');
    robot_line_add_text(line, text);
}

void robot_line_add_unsigned(RobotLine *line, uint64_t value)
{
    add_char(line, ' ');
    add_digits(line, value);
}

void robot_line_add_signed(RobotLine *line, int64_t value)
{
    uint64_t size_of_value;

    add_char(line, ' ');
    if (value >= 0) {
        add_digits(line, (uint64_t)value);
        return;
    }

    /* Negative: write '-' and then the size of the number.
     * -value would overflow for the smallest int64 (-9223372036854775808),
     * so take -(value + 1) first (always fits) and add 1 as uint64. */
    add_char(line, '-');
    size_of_value = (uint64_t)(-(value + 1));
    size_of_value = size_of_value + 1u;
    add_digits(line, size_of_value);
}

size_t robot_line_finish(RobotLine *line)
{
    static const char hex[] = "0123456789ABCDEF";
    uint32_t crc = robot_link_crc32(line->out, line->length);
    int shift;

    add_char(line, '*');
    for (shift = 28; shift >= 0; shift = shift - 4) {
        uint32_t nibble = (crc >> (uint32_t)shift) & 0xFu;
        add_char(line, hex[nibble]);
    }
    add_char(line, '\n');

    if (line->full) {
        return 0u;
    }
    return line->length;
}

const char *robot_line_state_name(RobotControlState state)
{
    switch (state) {
    case ROBOT_CONTROL_INIT_DISABLED:
        return "INIT_DISABLED";
    case ROBOT_CONTROL_READY_DISABLED:
        return "READY_DISABLED";
    case ROBOT_CONTROL_DRIVE:
        return "DRIVE";
    case ROBOT_CONTROL_BRAKE:
        return "BRAKE";
    case ROBOT_CONTROL_LINK_DISABLED:
        return "LINK_DISABLED";
    case ROBOT_CONTROL_FAULT_DISABLED:
    default:
        return "FAULT_DISABLED";
    }
}
