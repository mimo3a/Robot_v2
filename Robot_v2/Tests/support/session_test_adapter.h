#ifndef SESSION_TEST_ADAPTER_H
#define SESSION_TEST_ADAPTER_H

/* T031: test boundary for the bench link sessions and MOVE/STOP commands.
 *
 * The tests talk to the control code only through these functions.
 * T030 writes the real code in robot_control.c and a real adapter
 * (support/session_test_adapter.c) that only calls it.
 * Until then support/session_test_adapter_missing.c is used, and every test
 * fails on purpose (test-first, "RED" stage).
 *
 * What the tests give in:
 *   - checked frames (RobotLinkFrame from the T029 parser) with their arrival time;
 *   - one control cycle at a given time;
 *   - faults: fatal fault, failed hardware write, link loss.
 * What the tests look at:
 *   - replies of the MCU (OFFER, OPENED, GRANT, ACK), as values, not text;
 *   - the control state and the requested motor outputs (control.control);
 *   - how many times a driving output really reached the fake hardware.
 *
 * ERR replies are optional in the contract, so the tests never require one.
 * They only check that a bad frame gets no ACK/GRANT/OPENED and changes nothing.
 */

#include "control_test_adapter.h"
#include "robot_link.h"

#include <stdbool.h>
#include <stdint.h>

/* The kinds of replies the MCU sends to the bench computer. */
typedef enum {
    SESSION_REPLY_OFFER,   /* V1 OFFER <boot_id> <peer_id> <open_ticket> */
    SESSION_REPLY_OPENED,  /* V1 OPENED <boot_id> <peer_id> <session> */
    SESSION_REPLY_GRANT,   /* V1 GRANT <boot_id> <session> <ticket> */
    SESSION_REPLY_ACK,     /* V1 ACK <boot_id> <session> <seq> <state> */
    SESSION_REPLY_ERR      /* V1 ERR <code> (optional, never required by tests) */
} SessionReplyKind;

/* One reply. Fields that a reply kind does not carry are 0 or empty. */
typedef struct {
    SessionReplyKind kind;
    char boot_id[ROBOT_LINK_ID_CHARS + 1u];
    char peer_id[ROBOT_LINK_ID_CHARS + 1u];
    uint64_t session;
    uint64_t sequence;
    uint64_t ticket;          /* open ticket in OFFER, movement ticket in GRANT */
    RobotControlState state;  /* control state reported in ACK */
} SessionReply;

#define SESSION_TEST_MAX_REPLIES 32u

typedef struct {
    /* Real control context and fake hardware (from the control tests). */
    ControlTestRig control;

    /* Room for the real adapter: for example the queue of frames between
     * the communication task and the control task. Tests do not touch it. */
    uint64_t adapter_storage[512];

    /* Replies made by the MCU, oldest first. Tests read and clear them. */
    SessionReply replies[SESSION_TEST_MAX_REPLIES];
    uint32_t reply_count;
} SessionTestRig;

/* False while only the RED placeholder is linked. */
bool session_test_adapter_available(void);

/* Fresh rig: control INIT_DISABLED, all outputs off, no session, no replies.
 * boot_id is the 32-digit boot ID this "start" got from the RNG
 * (random number generator). NULL means the RNG failed: then the bench link
 * must stay closed. */
void session_test_init(SessionTestRig *rig, const char *boot_id);

/* Normal readiness after startup checks (robot_control_set_ready). */
RobotControlResult session_test_ready(SessionTestRig *rig);

/* Hand one checked frame to the control side, as the communication task will.
 * frame->received_ms is the arrival time of its last byte.
 * Returns false when the frame was not taken (for example the MOVE queue is
 * full). A STOP has its own place and must always be taken. */
bool session_test_push(SessionTestRig *rig, const RobotLinkFrame *frame);

/* Run one 10 ms control cycle at time now_ms: fatal check, lease check,
 * then the waiting frames. Replies are added to rig->replies. */
void session_test_cycle(SessionTestRig *rig, uint32_t now_ms);

/* Faults. The fatal fault latches at once (as from a fault handler).
 * Link loss is what the communication task reports after a UART error. */
void session_test_inject_fatal(SessionTestRig *rig);
void session_test_link_loss(SessionTestRig *rig);

#endif
