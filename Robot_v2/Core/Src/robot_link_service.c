#include "robot_link_service.h"

#include "robot_link_stm32.h"

#include <string.h>

/* Bench link service (T033). See robot_link_service.h for the steps of one
 * cycle. Portable code: the UART is reached only through robot_link_stm32.h. */

/* ------------------------------------------------------------------------
 * Writing a reply as text
 *
 * The line is built step by step into out[]. Each step checks that there is
 * room left, so a line can never be longer than ROBOT_LINK_MAX_WIRE_BYTES.
 * snprintf() is not used: the small C library on the board (newlib-nano)
 * does not print 64-bit numbers by default.
 * ------------------------------------------------------------------------ */

typedef struct {
    char *out;
    size_t length;
    bool full; /* true after a step did not fit */
} LineBuilder;

/* Add one character. */
static void add_char(LineBuilder *line, char c)
{
    if (line->length >= ROBOT_LINK_MAX_WIRE_BYTES) {
        line->full = true;
        return;
    }
    line->out[line->length] = c;
    line->length = line->length + 1u;
}

/* Add a '\0'-terminated text. */
static void add_text(LineBuilder *line, const char *text)
{
    size_t i = 0u;
    while (text[i] != '\0') {
        add_char(line, text[i]);
        i = i + 1u;
    }
}

/* Add a space and then the text (one field). */
static void add_field(LineBuilder *line, const char *text)
{
    add_char(line, ' ');
    add_text(line, text);
}

/* Add a space and then a number in decimal, for example " 42".
 * The digits are made from the last one to the first one, then added
 * in the right order. uint64 has at most 20 digits. */
static void add_number_field(LineBuilder *line, uint64_t value)
{
    char digits[20];
    size_t count = 0u;

    do {
        uint64_t digit = value % 10u;
        digits[count] = (char)('0' + (char)digit);
        count = count + 1u;
        value = value / 10u;
    } while (value != 0u);

    add_char(line, ' ');
    while (count > 0u) {
        count = count - 1u;
        add_char(line, digits[count]);
    }
}

/* Add '*', the CRC-32 of everything written so far as 8 uppercase hex
 * digits, and the final LF (line feed). */
static void add_crc_and_end(LineBuilder *line)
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
}

/* Name of a control state, as data-model.md writes it. */
static const char *state_name(RobotControlState state)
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

size_t robot_link_service_format_reply(const RobotSessionReply *reply,
                                       char out[ROBOT_LINK_MAX_WIRE_BYTES])
{
    LineBuilder line;

    line.out = out;
    line.length = 0u;
    line.full = false;

    add_text(&line, "V1");

    switch (reply->kind) {
    case ROBOT_SESSION_REPLY_OFFER:
        /* V1 OFFER <boot_id> <peer_id> <open_ticket> */
        add_field(&line, "OFFER");
        add_field(&line, reply->boot_id);
        add_field(&line, reply->peer_id);
        add_number_field(&line, reply->open_ticket);
        break;
    case ROBOT_SESSION_REPLY_OPENED:
        /* V1 OPENED <boot_id> <peer_id> <session> */
        add_field(&line, "OPENED");
        add_field(&line, reply->boot_id);
        add_field(&line, reply->peer_id);
        add_number_field(&line, reply->session);
        break;
    case ROBOT_SESSION_REPLY_ACK:
    default:
        /* V1 ACK <boot_id> <session> <seq> <state> */
        add_field(&line, "ACK");
        add_field(&line, reply->boot_id);
        add_number_field(&line, reply->session);
        add_number_field(&line, reply->sequence);
        add_field(&line, state_name(reply->state));
        break;
    }

    add_crc_and_end(&line);

    if (line.full) {
        return 0u;
    }
    return line.length;
}

/* ------------------------------------------------------------------------
 * The steps of one cycle
 * ------------------------------------------------------------------------ */

/* Step 1: a new UART error or a lost received byte means a frame may be
 * broken or missing. Tell the session; it ends the session at once. */
static void check_board_errors(RobotLinkService *service)
{
    uint32_t rx_overflows = robot_link_board_rx_overflows();
    uint32_t uart_errors = robot_link_board_uart_errors();
    bool new_problem = false;

    if (rx_overflows != service->rx_overflows_seen) {
        service->rx_overflows_seen = rx_overflows;
        new_problem = true;
    }
    if (uart_errors != service->uart_errors_seen) {
        service->uart_errors_seen = uart_errors;
        new_problem = true;
    }
    if (new_problem) {
        robot_session_report_link_loss(&service->inbox);
    }
}

/* Step 2: all bytes that are waiting now go through the parser.
 * The loop is bounded: the RX queue never holds more than
 * ROBOT_LINK_RX_BYTES bytes, so we read at most that many. */
static void read_received_frames(RobotLinkService *service)
{
    uint32_t bytes_read = 0u;
    uint8_t byte;
    uint32_t byte_ms;
    RobotLinkFrame frame;

    while (bytes_read < ROBOT_LINK_RX_BYTES) {
        if (!robot_link_board_read_byte(&byte, &byte_ms)) {
            break;
        }
        bytes_read = bytes_read + 1u;

        if (robot_link_parse_byte(&service->parser, byte, byte_ms, &frame)) {
            /* A full inbox refuses a normal frame. A refused MOVE never
             * extends the lease, so this is safe; it is only counted. */
            if (!robot_session_push(&service->inbox, &frame)) {
                service->frames_refused = service->frames_refused + 1u;
            }
        }
    }
}

/* Step 4: send every reply of this cycle. A reply that does not fit into
 * the TX queue is lost and counted; the peer then sees no ACK and must not
 * assume the command was taken. */
static void send_replies(RobotLinkService *service, uint32_t reply_count)
{
    uint32_t i;

    for (i = 0u; i < reply_count; ++i) {
        size_t length = robot_link_service_format_reply(&service->replies[i], service->line);
        bool sent = false;

        if (length > 0u) {
            sent = robot_link_board_send_frame((const uint8_t *)service->line, length);
        }
        if (!sent) {
            service->replies_dropped = service->replies_dropped + 1u;
        }
    }
}

/* ------------------------------------------------------------------------
 * Public functions
 * ------------------------------------------------------------------------ */

void robot_link_service_init(RobotLinkService *service, const char *boot_id)
{
    memset(service, 0, sizeof(*service));
    robot_link_parser_init(&service->parser);
    robot_session_inbox_init(&service->inbox);
    robot_session_init(&service->session, boot_id);

    /* The "seen" error counters start at 0. If the board counted errors
     * before this start, the first cycle reports one link loss. That is
     * harmless: no session can be open yet in the first cycle. */
}

void robot_link_service_cycle(RobotLinkService *service, RobotControl *control,
                              uint32_t now_ms)
{
    uint32_t reply_count;

    check_board_errors(service);
    read_received_frames(service);

    /* Step 3. This also runs the fatal fault check and the 500 ms lease,
     * even when no frame came in. */
    reply_count = robot_session_cycle(&service->session, &service->inbox, control,
                                      now_ms, service->replies);

    send_replies(service, reply_count);
}
