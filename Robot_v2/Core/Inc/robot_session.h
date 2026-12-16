#ifndef ROBOT_SESSION_H
#define ROBOT_SESSION_H

/* Bench link sessions, tickets and MOVE/STOP commands (T030).
 * Contract: specs/001-safe-motor-control/contracts/motor-link.md
 *
 * Who does what:
 *   - The communication side (parser, T029) checks only the frame format and
 *     the CRC (cyclic redundancy check). It puts each checked frame into the
 *     inbox below and never decides anything about sessions.
 *   - The control task calls robot_session_cycle() once per 10 ms cycle.
 *     Only this code checks boot ID, session, sequence numbers and tickets,
 *     and only it calls robot_control_stop() / robot_control_move().
 *
 * Words:
 *   boot ID      - random 32-digit number the MCU makes at every start (RNG).
 *   open ticket  - one-use number from OFFER, needed once for OPEN.
 *   session      - number from OPENED; every later frame must carry it.
 *   ticket       - one-use number from GRANT, needed for exactly one MOVE.
 *   sequence     - MOVE/STOP number from the peer; must go up in a session.
 *   lease        - an accepted MOVE keeps the motors running for 500 ms only.
 *
 * This file holds only portable code: no HAL and no registers, so it is
 * tested on the PC (Tests/test_link_sessions.c, Tests/test_control_move.c).
 */

#include "robot_control.h"
#include "robot_link.h"

#include <stdbool.h>
#include <stdint.h>

/* An open ticket or a movement ticket is valid for 100 ms after it was given. */
#define ROBOT_SESSION_TICKET_LIFETIME_MS 100u

/* A frame that waited longer than 100 ms before the control cycle saw it
 * is refused. */
#define ROBOT_SESSION_MAX_FRAME_AGE_MS 100u

/* Places in the inbox. Both are powers of two, so "count % size" stays right
 * when the counters wrap from 4294967295 to 0.
 *   - Normal frames (HELLO, OPEN, TICKET, MOVE): 4, the most one cycle handles.
 *   - STOP frames have their own 4 places, so a STOP is never lost behind
 *     waiting MOVE frames. */
#define ROBOT_SESSION_NORMAL_SLOTS ROBOT_LINK_EVENTS_PER_CYCLE
#define ROBOT_SESSION_STOP_SLOTS 4u

/* The most replies one cycle can make: one per handled frame. */
#define ROBOT_SESSION_MAX_REPLIES (ROBOT_SESSION_NORMAL_SLOTS + ROBOT_SESSION_STOP_SLOTS)

/* ------------------------------------------------------------------------
 * Inbox: checked frames from the communication side to the control task.
 *
 * One writer (communication side) and one reader (control task).
 * The writer only changes the *_written counters and the *_count counters,
 * the reader only changes the *_read counters.
 *
 * Note for T033 (firmware use): the frame copy and the counter update are
 * two steps. When writer and reader run in different tasks, T033 must call
 * robot_session_push() and robot_session_cycle() so that they cannot run at
 * the same time on the inbox (for example both inside the same short
 * critical section, or both from the control task).
 * ------------------------------------------------------------------------ */
typedef struct {
    RobotLinkFrame normal[ROBOT_SESSION_NORMAL_SLOTS];
    volatile uint32_t normal_written;
    volatile uint32_t normal_read;

    RobotLinkFrame stop[ROBOT_SESSION_STOP_SLOTS];
    volatile uint32_t stop_written;
    volatile uint32_t stop_read;

    /* STOP frames that found all STOP places full. Each one ends the session
     * and turns DRIVE off at the next cycle (BRAKE stays). */
    volatile uint32_t stop_overflow_count;

    /* Link losses reported by the communication side (UART error, RX queue
     * overflow). Each one ends the session at the next cycle. */
    volatile uint32_t link_loss_count;
} RobotSessionInbox;

/* Make the inbox empty. */
void robot_session_inbox_init(RobotSessionInbox *inbox);

/* Writer side: hand over one checked frame (received_ms = time of its LF).
 * A normal frame is refused (false) when its 4 places are full; a refused
 * MOVE never extends the lease.
 * A STOP is always taken (true). If its places are full, it is counted in
 * stop_overflow_count instead, and the next cycle ends the session. */
bool robot_session_push(RobotSessionInbox *inbox, const RobotLinkFrame *frame);

/* Writer side: report a link loss. */
void robot_session_report_link_loss(RobotSessionInbox *inbox);

/* ------------------------------------------------------------------------
 * Replies from the MCU to the bench computer, as values.
 * Turning them into text lines is a later task (T033).
 * ------------------------------------------------------------------------ */
typedef enum {
    ROBOT_SESSION_REPLY_OFFER,   /* V1 OFFER <boot_id> <peer_id> <open_ticket> */
    ROBOT_SESSION_REPLY_OPENED,  /* V1 OPENED <boot_id> <peer_id> <session> */
    ROBOT_SESSION_REPLY_GRANT,   /* V1 GRANT <boot_id> <session> <ticket> */
    ROBOT_SESSION_REPLY_ACK      /* V1 ACK <boot_id> <session> <seq> <state> */
} RobotSessionReplyKind;

/* One reply. Fields that a reply kind does not carry are 0 or empty. */
typedef struct {
    RobotSessionReplyKind kind;
    char boot_id[ROBOT_LINK_ID_CHARS + 1u];
    char peer_id[ROBOT_LINK_ID_CHARS + 1u];
    uint64_t session;
    uint64_t sequence;
    uint64_t ticket;          /* open ticket in OFFER, movement ticket in GRANT */
    RobotControlState state;  /* control state after the command, in ACK */
} RobotSessionReply;

/* ------------------------------------------------------------------------
 * Session state. Only the control task owns and changes it.
 * ------------------------------------------------------------------------ */
typedef struct {
    /* False when the RNG (random number generator) failed at start.
     * Then there is no boot ID and the link stays closed. */
    bool link_ready;
    char boot_id[ROBOT_LINK_ID_CHARS + 1u];

    /* Counters for new numbers. They only go up and never wrap:
     * when one reaches the largest uint64 value, no more numbers are given
     * (sessions: no more OPEN; tickets: no more OFFER/GRANT) until restart. */
    uint64_t next_session;
    uint64_t next_ticket;

    /* The newest open ticket (from OFFER) and the peer it was given to. */
    bool offer_valid;
    uint64_t offer_ticket;
    uint32_t offer_given_ms;
    char offer_peer_id[ROBOT_LINK_ID_CHARS + 1u];

    /* The current session. */
    bool session_open;
    uint64_t session;
    char peer_id[ROBOT_LINK_ID_CHARS + 1u];
    uint64_t last_sequence; /* 0 = no MOVE/STOP accepted yet in this session */

    /* The newest movement ticket (from GRANT) of the current session. */
    bool move_ticket_valid;
    uint64_t move_ticket;
    uint32_t move_ticket_given_ms;

    /* Inbox counters already handled. */
    uint32_t stop_overflow_seen;
    uint32_t link_loss_seen;
} RobotSession;

/* Start state: no session, no tickets.
 * boot_id is the 32-digit boot ID from the RNG, or NULL when the RNG failed. */
void robot_session_init(RobotSession *session, const char *boot_id);

/* One 10 ms control cycle. In this order:
 *   1. Throw away open and movement tickets older than 100 ms.
 *   2. STOP frames that were waiting at the start of the cycle. A valid STOP
 *      brakes, cancels the movement ticket and makes every MOVE of this cycle
 *      invalid. A wrong STOP changes nothing.
 *   3. Link losses and STOP overflow: end the session, turn DRIVE off.
 *   4. robot_control_tick(): fatal fault check and the 500 ms lease. When the
 *      lease runs out, the session ends too.
 *   5. Normal frames that were waiting at the start of the cycle.
 * Replies go into replies[]; the return value is how many there are.
 * A refused frame changes nothing and gets no reply (ERR is optional). */
uint32_t robot_session_cycle(RobotSession *session, RobotSessionInbox *inbox,
                             RobotControl *control, uint32_t now_ms,
                             RobotSessionReply replies[ROBOT_SESSION_MAX_REPLIES]);

#endif
