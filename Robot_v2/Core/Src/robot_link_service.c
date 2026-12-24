#include "robot_link_service.h"

#include "robot_line.h"
#include "robot_link_stm32.h"
#if defined(ROBOT_LOAD_MEASURE) && ROBOT_LOAD_MEASURE == 1
#include "robot_load_measure.h"
#endif

#include <string.h>

/* Bench link service (T033). See robot_link_service.h for the steps of one
 * cycle. Portable code: the UART is reached only through robot_link_stm32.h. */

/* ------------------------------------------------------------------------
 * Writing a reply as text (with the shared line builder, robot_line.c)
 * ------------------------------------------------------------------------ */

size_t robot_link_service_format_reply(const RobotSessionReply *reply,
                                       char out[ROBOT_LINK_MAX_WIRE_BYTES])
{
    RobotLine line;

    robot_line_start(&line, out, ROBOT_LINK_MAX_WIRE_BYTES);
    robot_line_add_text(&line, "V1");

    switch (reply->kind) {
    case ROBOT_SESSION_REPLY_OFFER:
        /* V1 OFFER <boot_id> <peer_id> <open_ticket> */
        robot_line_add_field(&line, "OFFER");
        robot_line_add_field(&line, reply->boot_id);
        robot_line_add_field(&line, reply->peer_id);
        robot_line_add_unsigned(&line, reply->open_ticket);
        break;
    case ROBOT_SESSION_REPLY_OPENED:
        /* V1 OPENED <boot_id> <peer_id> <session> */
        robot_line_add_field(&line, "OPENED");
        robot_line_add_field(&line, reply->boot_id);
        robot_line_add_field(&line, reply->peer_id);
        robot_line_add_unsigned(&line, reply->session);
        break;
    case ROBOT_SESSION_REPLY_ACK:
    default:
        /* V1 ACK <boot_id> <session> <seq> <state> */
        robot_line_add_field(&line, "ACK");
        robot_line_add_field(&line, reply->boot_id);
        robot_line_add_unsigned(&line, reply->session);
        robot_line_add_unsigned(&line, reply->sequence);
        robot_line_add_field(&line, robot_line_state_name(reply->state));
        break;
    }

    return robot_line_finish(&line);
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
#if defined(ROBOT_LOAD_MEASURE) && ROBOT_LOAD_MEASURE == 1
        /* Load measurement test image only: count bytes and keep broken lines. */
        robot_load_measure_byte(byte);
#endif

        if (robot_link_parse_byte(&service->parser, byte, byte_ms, &frame)) {
#if defined(ROBOT_LOAD_MEASURE) && ROBOT_LOAD_MEASURE == 1
            robot_load_measure_good_line();
#endif
            /* A full inbox refuses a normal frame. A refused MOVE never
             * extends the lease, so this is safe; it is only counted. */
            if (!robot_session_push(&service->inbox, &frame)) {
                service->frames_refused = service->frames_refused + 1u;
            }
        }
    }
}

/* True for OFFER and OPENED. They are "extra" traffic with a byte budget;
 * ACK is not, because the peer needs it to drive. */
static bool is_extra_reply(const RobotSessionReply *reply)
{
    if (reply->kind == ROBOT_SESSION_REPLY_ACK) {
        return false;
    }
    return true;
}

/* May an extra reply of this length go out now? Two rules:
 *   - the 1-second budget of ROBOT_LINK_SERVICE_EXTRA_BYTES_PER_WINDOW bytes;
 *   - after it, room for one full telemetry set must stay free. */
static bool extra_reply_allowed(RobotLinkService *service, size_t length, uint32_t now_ms)
{
    size_t free_room = robot_link_board_tx_free();

    /* A new 1-second window starts: the budget is full again. */
    if (now_ms - service->extra_window_start_ms >= ROBOT_LINK_SERVICE_EXTRA_WINDOW_MS) {
        service->extra_window_start_ms = now_ms;
        service->extra_bytes_in_window = 0u;
    }

    if (service->extra_bytes_in_window + length > ROBOT_LINK_SERVICE_EXTRA_BYTES_PER_WINDOW) {
        return false;
    }
    if (free_room < length + ROBOT_TELEMETRY_SET_MAX_BYTES) {
        return false;
    }
    return true;
}

/* Step 4: send every reply of this cycle. A reply that does not fit into
 * the TX queue is lost and counted; the peer then sees no ACK and must not
 * assume the command was taken. An extra reply over its budget is dropped
 * and counted separately; the peer simply sends HELLO or OPEN again. */
static void send_replies(RobotLinkService *service, uint32_t reply_count, uint32_t now_ms)
{
    uint32_t i;

    for (i = 0u; i < reply_count; ++i) {
        const RobotSessionReply *reply = &service->replies[i];
        size_t length = robot_link_service_format_reply(reply, service->line);
        bool sent = false;

        if (length == 0u) {
            service->replies_dropped = service->replies_dropped + 1u;
            continue;
        }

        if (is_extra_reply(reply)) {
            if (!extra_reply_allowed(service, length, now_ms)) {
                service->extra_replies_dropped = service->extra_replies_dropped + 1u;
                continue;
            }
            sent = robot_link_board_send_frame((const uint8_t *)service->line, length);
            if (sent) {
                service->extra_bytes_in_window = service->extra_bytes_in_window + (uint32_t)length;
            }
        } else {
            sent = robot_link_board_send_frame((const uint8_t *)service->line, length);
        }

        if (!sent) {
            service->replies_dropped = service->replies_dropped + 1u;
        }
    }
}

/* True when the next telemetry set is due: the first one at once, then
 * every ROBOT_LINK_SERVICE_TELEMETRY_PERIOD_MS. */
static bool telemetry_due(const RobotLinkService *service, uint32_t now_ms)
{
    if (!service->telemetry_sent_once) {
        return true;
    }
    return now_ms - service->telemetry_sent_ms >= ROBOT_LINK_SERVICE_TELEMETRY_PERIOD_MS;
}

/* Send the three lines of telemetry_text (total bytes), one frame per line.
 * The caller already checked that all of them fit. */
static void send_telemetry_lines(RobotLinkService *service, size_t total)
{
    size_t line_start = 0u;
    size_t i;

    for (i = 0u; i < total; ++i) {
        if (service->telemetry_text[i] != '\n') {
            continue;
        }
        size_t length = i + 1u - line_start;   /* with the LF */
        (void)robot_link_board_send_frame((const uint8_t *)&service->telemetry_text[line_start],
                                          length);
        line_start = i + 1u;
    }
}

/* Step 5: telemetry every 100 ms, all three lines or none. */
static void send_telemetry(RobotLinkService *service, const RobotControl *control,
                           const RobotEncoder *left, const RobotEncoder *right,
                           uint32_t now_ms)
{
    RobotTelemetryCounters counters;
    const char *boot_id = NULL;
    size_t total;

    if (!telemetry_due(service, now_ms)) {
        return;
    }

    /* A link without boot ID (RNG failure, test image) sends nothing. */
    if (service->session.link_ready) {
        boot_id = service->session.boot_id;
    }

    counters.rx_overflows = service->rx_overflows_seen;
    counters.uart_errors = service->uart_errors_seen;
    counters.frames_refused = service->frames_refused;
    counters.replies_dropped = service->replies_dropped;

    robot_telemetry_take(&service->snapshot, service->next_snapshot_id, now_ms,
                         control, &service->session, left, right, &counters);
    total = robot_telemetry_format_set(&service->snapshot, boot_id, service->telemetry_text);
    if (total == 0u) {
        return;
    }

    /* All three lines or none: wait for room, never send a part of a set. */
    if (robot_link_board_tx_free() < total) {
        service->telemetry_waits = service->telemetry_waits + 1u;
        return;
    }

    send_telemetry_lines(service, total);
    service->telemetry_sent_once = true;
    service->telemetry_sent_ms = now_ms;
    service->next_snapshot_id = service->next_snapshot_id + 1u;   /* wraps to 0 */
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

    /* The budget window for OFFER/OPENED starts with the first cycle: until
     * then extra_window_start_ms is 0, and the first check starts a new one
     * as soon as 1000 ms have passed since tick 0. */

    /* The "seen" error counters start at 0. If the board counted errors
     * before this start, the first cycle reports one link loss. That is
     * harmless: no session can be open yet in the first cycle. */
}

void robot_link_service_cycle(RobotLinkService *service, RobotControl *control,
                              const RobotEncoder *left, const RobotEncoder *right,
                              uint32_t now_ms)
{
    uint32_t reply_count;

    check_board_errors(service);
    read_received_frames(service);

    /* Step 3. This also runs the fatal fault check and the 500 ms lease,
     * even when no frame came in. */
    reply_count = robot_session_cycle(&service->session, &service->inbox, control,
                                      now_ms, service->replies);

    send_replies(service, reply_count, now_ms);
    send_telemetry(service, control, left, right, now_ms);
}
