#include "robot_link_service.h"

#include "robot_line.h"
#include "robot_link_stm32.h"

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
