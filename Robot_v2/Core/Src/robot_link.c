/* Portable part of the bench link: byte queues between the UART and tasks,
 * the CRC, and the frame parser.
 * No HAL and no registers here, so this file is also tested on the PC
 * (Tests/test_link_buffers.c, Tests/test_link_framing.c).
 * See robot_link.h for how the queues and the parser work. */

#include "robot_link.h"

#include <string.h>

/* ------------------------------------------------------------------------
 * RX queue
 * ------------------------------------------------------------------------ */

void robot_link_rx_init(RobotLinkRxQueue *queue)
{
    queue->write_count = 0u;
    queue->read_count = 0u;
    queue->overflow_count = 0u;
}

uint32_t robot_link_rx_waiting(const RobotLinkRxQueue *queue)
{
    /* Unsigned subtraction gives the right answer even after the counters
     * wrap from 4294967295 back to 0. */
    uint32_t waiting = queue->write_count - queue->read_count;
    return waiting;
}

bool robot_link_rx_put(RobotLinkRxQueue *queue, uint8_t byte, uint32_t tick_ms)
{
    uint32_t waiting = robot_link_rx_waiting(queue);

    if (waiting >= ROBOT_LINK_RX_BYTES) {
        /* Queue full: drop this byte and remember that a loss happened.
         * The control task treats any loss as a broken link (T030). */
        queue->overflow_count = queue->overflow_count + 1u;
        return false;
    }

    uint32_t position = queue->write_count % ROBOT_LINK_RX_BYTES;
    queue->byte[position] = byte;
    queue->tick_ms[position] = tick_ms;

    /* Move the counter only after the byte and its time are stored.
     * Then the reader never sees a slot that is only half written. */
    queue->write_count = queue->write_count + 1u;
    return true;
}

bool robot_link_rx_take(RobotLinkRxQueue *queue, uint8_t *byte, uint32_t *tick_ms)
{
    uint32_t waiting = robot_link_rx_waiting(queue);

    if (waiting == 0u) {
        return false;
    }

    uint32_t position = queue->read_count % ROBOT_LINK_RX_BYTES;
    *byte = queue->byte[position];
    *tick_ms = queue->tick_ms[position];

    /* Free the slot only after the byte was copied out. */
    queue->read_count = queue->read_count + 1u;
    return true;
}

/* ------------------------------------------------------------------------
 * TX queue
 * ------------------------------------------------------------------------ */

void robot_link_tx_init(RobotLinkTxQueue *queue)
{
    queue->write_count = 0u;
    queue->read_count = 0u;
    queue->dropped_frames = 0u;
}

uint32_t robot_link_tx_waiting(const RobotLinkTxQueue *queue)
{
    uint32_t waiting = queue->write_count - queue->read_count;
    return waiting;
}

uint32_t robot_link_tx_free(const RobotLinkTxQueue *queue)
{
    uint32_t free_bytes = ROBOT_LINK_TX_BYTES - robot_link_tx_waiting(queue);
    return free_bytes;
}

bool robot_link_tx_put_frame(RobotLinkTxQueue *queue, const uint8_t *frame, size_t length)
{
    /* Refuse frames that the contract does not allow. */
    if (length == 0u || length > ROBOT_LINK_MAX_WIRE_BYTES) {
        queue->dropped_frames = queue->dropped_frames + 1u;
        return false;
    }

    /* All or nothing: check the free room before storing any byte. */
    if (length > robot_link_tx_free(queue)) {
        queue->dropped_frames = queue->dropped_frames + 1u;
        return false;
    }

    uint32_t write_count = queue->write_count;
    for (size_t i = 0u; i < length; ++i) {
        uint32_t position = write_count % ROBOT_LINK_TX_BYTES;
        queue->byte[position] = frame[i];
        write_count = write_count + 1u;
    }

    /* Publish the whole frame at once, after all its bytes are stored. */
    queue->write_count = write_count;
    return true;
}

size_t robot_link_tx_take(RobotLinkTxQueue *queue, uint8_t *out, size_t max_bytes)
{
    uint32_t waiting = robot_link_tx_waiting(queue);
    size_t count = max_bytes;

    if (count > waiting) {
        count = waiting;
    }

    uint32_t read_count = queue->read_count;
    for (size_t i = 0u; i < count; ++i) {
        uint32_t position = read_count % ROBOT_LINK_TX_BYTES;
        out[i] = queue->byte[position];
        read_count = read_count + 1u;
    }

    /* Free the room only after the bytes were copied out. */
    queue->read_count = read_count;
    return count;
}

/* ------------------------------------------------------------------------
 * CRC (cyclic redundancy check)
 * ------------------------------------------------------------------------ */

uint32_t robot_link_crc32(const void *data, size_t length)
{
    const uint8_t *bytes = (const uint8_t *)data;
    uint32_t crc = 0xFFFFFFFFu; /* Start value of CRC-32/ISO-HDLC. */

    for (size_t i = 0u; i < length; ++i) {
        crc = crc ^ bytes[i];

        /* Process the 8 bits of this byte, lowest bit first. */
        for (int bit = 0; bit < 8; ++bit) {
            if ((crc & 1u) != 0u) {
                crc = (crc >> 1) ^ 0xEDB88320u; /* The CRC-32 polynomial, bit-reversed. */
            } else {
                crc = crc >> 1;
            }
        }
    }

    return crc ^ 0xFFFFFFFFu; /* Final step of CRC-32/ISO-HDLC: invert all bits. */
}

/* ------------------------------------------------------------------------
 * Small helpers for checking one field
 * ------------------------------------------------------------------------ */

/* One field of the body: where it starts and how long it is.
 * The text is not '\0'-terminated, so the length is always needed. */
typedef struct {
    const char *text;
    size_t length;
} Field;

/* The most fields any peer frame has (MOVE has 8). */
#define MAX_FIELDS 8u

/* CRC text after '*': exactly 8 hex digits. */
#define CRC_DIGITS 8u

static bool is_digit(char c)
{
    return c >= '0' && c <= '9';
}

static bool is_upper_hex(char c)
{
    return is_digit(c) || (c >= 'A' && c <= 'F');
}

/* Value of one uppercase hex digit (call only after is_upper_hex). */
static uint32_t hex_value(char c)
{
    if (is_digit(c)) {
        return (uint32_t)(c - '0');
    }
    return (uint32_t)(c - 'A' + 10);
}

/* True when the field is exactly the given word, for example "HELLO". */
static bool field_is(Field field, const char *word)
{
    size_t word_length = strlen(word);

    if (field.length != word_length) {
        return false;
    }
    return memcmp(field.text, word, word_length) == 0;
}

/* Boot ID or peer ID: exactly 32 uppercase hex digits. */
static bool read_id(Field field, char out[ROBOT_LINK_ID_CHARS + 1u])
{
    if (field.length != ROBOT_LINK_ID_CHARS) {
        return false;
    }
    for (size_t i = 0u; i < field.length; ++i) {
        if (!is_upper_hex(field.text[i])) {
            return false;
        }
    }
    memcpy(out, field.text, ROBOT_LINK_ID_CHARS);
    out[ROBOT_LINK_ID_CHARS] = '\0';
    return true;
}

/* Unsigned decimal number 0 .. 18446744073709551615 (uint64).
 * Only digits. No leading zeros: "0" is fine, "07" is not, so every number
 * has exactly one way to be written. A too large value is refused, never cut. */
static bool read_uint64(Field field, uint64_t *value)
{
    uint64_t result = 0u;

    if (field.length == 0u) {
        return false;
    }
    if (field.length > 1u && field.text[0] == '0') {
        return false; /* leading zero */
    }

    for (size_t i = 0u; i < field.length; ++i) {
        char c = field.text[i];
        if (!is_digit(c)) {
            return false;
        }
        uint64_t digit = (uint64_t)(c - '0');

        /* Would result * 10 + digit go above UINT64_MAX? Check before computing. */
        if (result > (UINT64_MAX - digit) / 10u) {
            return false;
        }
        result = result * 10u + digit;
    }

    *value = result;
    return true;
}

/* Wheel percent: -100 .. 100, written the normal way.
 * Zero is "0". No '+', no "-0", no leading zeros. */
static bool read_percent(Field field, int16_t *value)
{
    bool negative = false;
    const char *digits = field.text;
    size_t digit_count = field.length;
    int number = 0;

    if (digit_count > 0u && digits[0] == '-') {
        negative = true;
        digits = digits + 1;
        digit_count = digit_count - 1u;
    }

    /* 1 to 3 digits ("0" .. "100"). */
    if (digit_count == 0u || digit_count > 3u) {
        return false;
    }
    if (digits[0] == '0' && digit_count > 1u) {
        return false; /* leading zero, like "05" */
    }
    if (digits[0] == '0' && negative) {
        return false; /* "-0" */
    }

    for (size_t i = 0u; i < digit_count; ++i) {
        if (!is_digit(digits[i])) {
            return false;
        }
        number = number * 10 + (digits[i] - '0');
    }

    if (number > 100) {
        return false;
    }
    if (negative) {
        number = -number;
    }
    *value = (int16_t)number;
    return true;
}

/* Split the body into fields at single spaces.
 * Returns the number of fields, or 0 when the spacing is wrong
 * (two spaces in a row, a space at the start or the end) or there are
 * more than MAX_FIELDS fields. */
static size_t split_fields(const char *body, size_t body_length, Field fields[MAX_FIELDS])
{
    size_t count = 0u;
    size_t field_start = 0u;

    for (size_t i = 0u; i <= body_length; ++i) {
        bool at_end = (i == body_length);
        if (!at_end && body[i] != ' ') {
            continue;
        }

        /* A field ends here (at a space or at the end of the body). */
        size_t field_length = i - field_start;
        if (field_length == 0u) {
            return 0u; /* empty field: wrong spacing */
        }
        if (count == MAX_FIELDS) {
            return 0u; /* too many fields */
        }
        fields[count].text = body + field_start;
        fields[count].length = field_length;
        count = count + 1u;
        field_start = i + 1u;
    }
    return count;
}

/* Read the fields of one command into *frame.
 * Returns false when the command name or the number of fields is unknown,
 * or when any field is invalid. On false, *frame may be partly filled,
 * so the caller passes a scratch copy. */
static bool read_command(const Field fields[MAX_FIELDS], size_t count, RobotLinkFrame *frame)
{
    /* fields[0] is "V1" (checked by the caller), fields[1] is the command name. */
    Field name = fields[1];

    if (field_is(name, "HELLO") && count == 3u) {
        frame->command = ROBOT_LINK_HELLO;
        return read_id(fields[2], frame->peer_id);
    }

    if (field_is(name, "OPEN") && count == 5u) {
        frame->command = ROBOT_LINK_OPEN;
        return read_id(fields[2], frame->boot_id)
            && read_id(fields[3], frame->peer_id)
            && read_uint64(fields[4], &frame->ticket);
    }

    if (field_is(name, "TICKET") && count == 4u) {
        frame->command = ROBOT_LINK_TICKET;
        return read_id(fields[2], frame->boot_id)
            && read_uint64(fields[3], &frame->session);
    }

    if (field_is(name, "MOVE") && count == 8u) {
        frame->command = ROBOT_LINK_MOVE;
        return read_id(fields[2], frame->boot_id)
            && read_uint64(fields[3], &frame->session)
            && read_uint64(fields[4], &frame->sequence)
            && read_uint64(fields[5], &frame->ticket)
            && read_percent(fields[6], &frame->left_percent)
            && read_percent(fields[7], &frame->right_percent);
    }

    if (field_is(name, "STOP") && count == 5u) {
        frame->command = ROBOT_LINK_STOP;
        return read_id(fields[2], frame->boot_id)
            && read_uint64(fields[3], &frame->session)
            && read_uint64(fields[4], &frame->sequence);
    }

    /* Unknown name, a frame only the MCU sends (ACK, GRANT, ...),
     * or the wrong number of fields. */
    return false;
}

/* Check one complete line (without its LF) and fill *frame when it is valid.
 * *frame is changed only when the whole line is valid. */
static bool check_line(const char *line, size_t length, uint32_t now_ms, RobotLinkFrame *frame)
{
    /* Step 1: one CR is allowed right before the LF. Remove it. */
    if (length > 0u && line[length - 1u] == '\r') {
        length = length - 1u;
    }

    /* Step 2: only printable ASCII (space .. '~'). This also refuses any
     * other CR, tabs and bytes above 127. */
    for (size_t i = 0u; i < length; ++i) {
        uint8_t c = (uint8_t)line[i];
        if (c < 0x20u || c > 0x7Eu) {
            return false;
        }
    }

    /* Step 3: the line must end with '*' and 8 hex digits. */
    if (length < CRC_DIGITS + 1u) {
        return false;
    }
    size_t body_length = length - (CRC_DIGITS + 1u);
    if (line[body_length] != '*') {
        return false;
    }

    uint32_t received_crc = 0u;
    for (size_t i = 0u; i < CRC_DIGITS; ++i) {
        char c = line[body_length + 1u + i];
        if (!is_upper_hex(c)) {
            return false;
        }
        received_crc = (received_crc << 4) | hex_value(c);
    }

    /* Step 4: the CRC of the body must match. */
    if (robot_link_crc32(line, body_length) != received_crc) {
        return false;
    }

    /* Step 5: split into fields and check the version. */
    Field fields[MAX_FIELDS];
    size_t count = split_fields(line, body_length, fields);
    if (count < 2u) {
        return false;
    }
    if (!field_is(fields[0], "V1")) {
        return false;
    }

    /* Step 6: read the command into a scratch copy. Only a fully valid
     * frame is copied out, so a bad frame never changes *frame. */
    RobotLinkFrame result = *frame;
    if (!read_command(fields, count, &result)) {
        return false;
    }
    result.received_ms = now_ms;
    *frame = result;
    return true;
}

/* ------------------------------------------------------------------------
 * Parser
 * ------------------------------------------------------------------------ */

void robot_link_parser_init(RobotLinkParser *parser)
{
    parser->length = 0u;
    parser->last_byte_ms = 0u;
    parser->skipping_long_line = false;
}

bool robot_link_parse_byte(RobotLinkParser *parser, uint8_t byte, uint32_t now_ms,
                           RobotLinkFrame *frame)
{
    /* Pause rule: more than 50 ms since the previous byte of an unfinished
     * line throws that partial line away. The new byte starts a new line.
     * Unsigned subtraction also works when the ms clock wraps to 0. */
    if (parser->length > 0u && !parser->skipping_long_line) {
        uint32_t pause_ms = now_ms - parser->last_byte_ms;
        if (pause_ms > ROBOT_LINK_MAX_GAP_MS) {
            parser->length = 0u;
        }
    }
    parser->last_byte_ms = now_ms;

    /* LF ends the line. */
    if (byte == '\n') {
        bool valid = false;
        if (!parser->skipping_long_line) {
            valid = check_line(parser->line, parser->length, now_ms, frame);
        }
        /* Start fresh after every LF, valid or not. */
        parser->length = 0u;
        parser->skipping_long_line = false;
        return valid;
    }

    /* Inside a too long line: ignore everything until the LF. */
    if (parser->skipping_long_line) {
        return false;
    }

    /* The line may hold at most 255 bytes before the LF (256 with it).
     * One more byte makes it too long: drop it and skip to the next LF. */
    if (parser->length >= ROBOT_LINK_MAX_WIRE_BYTES - 1u) {
        parser->length = 0u;
        parser->skipping_long_line = true;
        return false;
    }

    parser->line[parser->length] = (char)byte;
    parser->length = parser->length + 1u;
    return false;
}

/* ------------------------------------------------------------------------
 * IDs
 * ------------------------------------------------------------------------ */

void robot_link_format_id(const uint32_t words[4], char out[ROBOT_LINK_ID_CHARS + 1u])
{
    static const char hex_digits[] = "0123456789ABCDEF";
    size_t position = 0u;

    for (size_t word = 0u; word < 4u; ++word) {
        /* 8 hex digits per 32-bit word, highest digit first. */
        for (int shift = 28; shift >= 0; shift = shift - 4) {
            uint32_t digit = (words[word] >> shift) & 0xFu;
            out[position] = hex_digits[digit];
            position = position + 1u;
        }
    }
    out[ROBOT_LINK_ID_CHARS] = '\0';
}
