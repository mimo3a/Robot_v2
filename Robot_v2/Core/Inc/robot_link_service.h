#ifndef ROBOT_LINK_SERVICE_H
#define ROBOT_LINK_SERVICE_H

/* Bench link service (T033): joins the pieces of the link together.
 * Contract: specs/001-safe-motor-control/contracts/motor-link.md
 *
 * The control task (motorTask) calls robot_link_service_cycle() once per
 * 10 ms cycle. One call does these steps, in this order:
 *   1. Check the UART error and RX (receive) overflow counters of the board.
 *      A new error means bytes may be missing: report a link loss, which
 *      ends the session and turns DRIVE off (BRAKE stays).
 *   2. Take the received bytes, give them to the frame parser and put every
 *      complete, CRC-checked frame into the session inbox.
 *   3. Run one session cycle (robot_session_cycle). It handles STOP first,
 *      checks the 500 ms lease and handles HELLO, OPEN and MOVE.
 *   4. Turn each reply (OFFER, OPENED, ACK) into a text line with CRC and
 *      put it into the TX (transmit) queue. The UART sends it by interrupt;
 *      nothing here waits for the UART.
 *      ACK goes out whenever it fits. OFFER and OPENED are "extra" traffic
 *      (T038): at most 1000 bytes per second, and only if room for one full
 *      telemetry set stays free. A HELLO flood can therefore never push out
 *      the telemetry or an ACK.
 *   5. Every 100 ms (T038): take a telemetry snapshot (after the commands of
 *      this cycle, so it shows the new state) and send its three lines
 *      STATE, ENC L, ENC R together or not at all. If the TX queue has no room
 *      for the whole set, try again in the next 10 ms cycle.
 *      The link sends telemetry also without a session, so a bench computer
 *      can watch without taking control. No boot ID: no telemetry.
 *
 * Everything runs in the control task only. So the inbox is written and
 * read by the same task, and they can never run at the same time.
 *
 * This file holds only portable code: no HAL and no registers. It reaches
 * the UART only through the functions in robot_link_stm32.h. On the PC the
 * tests replace them with a fake board (Tests/support/fake_link_board.c).
 */

#include "robot_control.h"
#include "robot_encoder.h"
#include "robot_link.h"
#include "robot_session.h"
#include "robot_telemetry.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    RobotLinkParser parser;
    RobotSessionInbox inbox;
    RobotSession session;

    /* Room for the replies of one cycle and for one text line.
     * They live here (not on the stack) so the control task stack stays small. */
    RobotSessionReply replies[ROBOT_SESSION_MAX_REPLIES];
    char line[ROBOT_LINK_MAX_WIRE_BYTES];

    /* Board error counters already handled. */
    uint32_t rx_overflows_seen;
    uint32_t uart_errors_seen;

    /* For the debugger: complete frames refused because the inbox was full,
     * and replies that did not fit into the TX queue. */
    uint32_t frames_refused;
    uint32_t replies_dropped;

    /* Telemetry (T038). The snapshot and its text live here, not on the stack. */
    RobotTelemetrySnapshot snapshot;
    char telemetry_text[ROBOT_TELEMETRY_SET_MAX_BYTES];
    bool telemetry_sent_once;       /* false until the first set went out */
    uint32_t telemetry_sent_ms;     /* time of the last set that went out */
    uint32_t next_snapshot_id;      /* ID of the next set; wraps to 0 */
    uint32_t telemetry_waits;       /* times a set had to wait for TX room */

    /* Budget for OFFER and OPENED: bytes used in the current 1-second window. */
    uint32_t extra_window_start_ms;
    uint32_t extra_bytes_in_window;
    uint32_t extra_replies_dropped; /* OFFER/OPENED not sent because of the budget */
} RobotLinkService;

/* Telemetry period and the budget for extra replies (contract). */
#define ROBOT_LINK_SERVICE_TELEMETRY_PERIOD_MS 100u
#define ROBOT_LINK_SERVICE_EXTRA_WINDOW_MS 1000u
#define ROBOT_LINK_SERVICE_EXTRA_BYTES_PER_WINDOW 1000u

/* Start state: empty parser and inbox, no session.
 * boot_id is the 32-digit boot ID from the RNG (random number generator),
 * or NULL when the RNG failed or the link must stay closed: then no session
 * can be opened, but the lease check still runs every cycle. */
void robot_link_service_init(RobotLinkService *service, const char *boot_id);

/* One 10 ms cycle (steps 1-5 above). The encoders are only read, for the
 * telemetry snapshot. Call it only from the task that owns control and both
 * encoders (motorTask), so the snapshot never sees half-changed values. */
void robot_link_service_cycle(RobotLinkService *service, RobotControl *control,
                              const RobotEncoder *left, const RobotEncoder *right,
                              uint32_t now_ms);

/* Write one reply as a text line: body, '*', 8 hex digits of CRC-32, LF.
 * Returns the number of characters written (without a '\0'),
 * or 0 if the reply does not fit (cannot happen for valid replies).
 * Public so the tests can check single lines. */
size_t robot_link_service_format_reply(const RobotSessionReply *reply,
                                       char out[ROBOT_LINK_MAX_WIRE_BYTES]);

#endif
