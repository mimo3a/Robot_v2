#ifndef SESSION_TEST_STEPS_H
#define SESSION_TEST_STEPS_H

/* T031: small steps shared by test_link_sessions.c and test_control_move.c.
 * They only build frames, keep the test clock and read replies.
 * All decisions are made by the code behind session_test_adapter.h. */

#include "session_test_adapter.h"

#include <stdbool.h>
#include <stdint.h>

/* Boot ID of the simulated MCU in this "start", and one from an earlier start. */
#define BOOT       "0123456789ABCDEF0123456789ABCDEF"
#define OLD_BOOT   "FEDCBA9876543210FEDCBA9876543210"

/* The bench computer (peer) and a different one. */
#define PEER       "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA"
#define OTHER_PEER "BBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBB"

/* One test bench: the rig, the test clock and the current session. */
typedef struct {
    SessionTestRig rig;
    uint32_t now_ms;
    uint64_t session; /* from the last OPENED reply */
} Bench;

/* Rig with boot ID BOOT, control made ready, clock at 1000 ms, no replies. */
void bench_start(Bench *bench);

/* Move the test clock forward. */
void wait_ms(Bench *bench, uint32_t milliseconds);

/* Frames as the T029 parser would deliver them. received_ms is set by send(). */
RobotLinkFrame hello_frame(const char *peer_id);
RobotLinkFrame open_frame(const char *boot_id, const char *peer_id, uint64_t open_ticket);
RobotLinkFrame ticket_frame(const char *boot_id, uint64_t session);
RobotLinkFrame move_frame(const char *boot_id, uint64_t session, uint64_t sequence,
                          uint64_t ticket, int16_t left_percent, int16_t right_percent);
RobotLinkFrame stop_frame(const char *boot_id, uint64_t session, uint64_t sequence);

/* Give a frame to the control side, received now. Returns false if not taken. */
bool send(Bench *bench, RobotLinkFrame frame);

/* Run one control cycle now. */
void cycle(Bench *bench);

/* send() and then cycle(). */
void send_and_cycle(Bench *bench, RobotLinkFrame frame);

/* Replies. */
uint32_t count_replies(const Bench *bench, SessionReplyKind kind);
/* Copy the newest reply of this kind. False if there is none. */
bool newest_reply(const Bench *bench, SessionReplyKind kind, SessionReply *reply);
/* True when an ACK for this sequence number is among the replies. */
bool got_ack(const Bench *bench, uint64_t sequence);
void clear_replies(Bench *bench);

/* Whole steps that most tests need. Each one clears the replies first and
 * returns false if the expected reply did not come. */

/* HELLO -> OFFER, then OPEN -> OPENED. Stores the session in bench->session. */
bool open_session(Bench *bench);
/* HELLO -> OFFER only. Gives the open ticket. */
bool get_offer(Bench *bench, uint64_t *open_ticket);
/* TICKET -> GRANT for the current session. Gives the movement ticket. */
bool get_ticket(Bench *bench, uint64_t *ticket);
/* New ticket, then MOVE with it in the current session. True if ACKed. */
bool move_acked(Bench *bench, uint64_t sequence, int16_t left_percent, int16_t right_percent);

/* What control asks of the hardware now. */
RobotControlState control_state(const Bench *bench);
RobotActuatorState wheel_output(const Bench *bench, RobotWheel wheel);
/* How many times a driving (non-zero PWM) output reached the fake hardware. */
uint32_t drive_count(const Bench *bench);

/* True when both wheels are off: DISABLED mode, no enable, no brake. */
bool both_wheels_disabled(const Bench *bench);
/* True when both wheels are braking. */
bool both_wheels_braking(const Bench *bench);

#endif
