#include "session_test_steps.h"

#include <string.h>

/* Copy a 32-digit ID into a frame field and end it with '\0'. */
static void copy_id(char out[ROBOT_LINK_ID_CHARS + 1u], const char *id)
{
    memcpy(out, id, ROBOT_LINK_ID_CHARS);
    out[ROBOT_LINK_ID_CHARS] = '\0';
}

void bench_start(Bench *bench)
{
    memset(bench, 0, sizeof(*bench));
    session_test_init(&bench->rig, BOOT);
    (void)session_test_ready(&bench->rig);
    bench->now_ms = 1000u;
}

void wait_ms(Bench *bench, uint32_t milliseconds)
{
    bench->now_ms = bench->now_ms + milliseconds;
}

/* ------------------------------------------------------------------------
 * Frames
 * ------------------------------------------------------------------------ */

RobotLinkFrame hello_frame(const char *peer_id)
{
    RobotLinkFrame frame;
    memset(&frame, 0, sizeof(frame));
    frame.command = ROBOT_LINK_HELLO;
    copy_id(frame.peer_id, peer_id);
    return frame;
}

RobotLinkFrame open_frame(const char *boot_id, const char *peer_id, uint64_t open_ticket)
{
    RobotLinkFrame frame;
    memset(&frame, 0, sizeof(frame));
    frame.command = ROBOT_LINK_OPEN;
    copy_id(frame.boot_id, boot_id);
    copy_id(frame.peer_id, peer_id);
    frame.ticket = open_ticket;
    return frame;
}

RobotLinkFrame ticket_frame(const char *boot_id, uint64_t session)
{
    RobotLinkFrame frame;
    memset(&frame, 0, sizeof(frame));
    frame.command = ROBOT_LINK_TICKET;
    copy_id(frame.boot_id, boot_id);
    frame.session = session;
    return frame;
}

RobotLinkFrame move_frame(const char *boot_id, uint64_t session, uint64_t sequence,
                          uint64_t ticket, int16_t left_percent, int16_t right_percent)
{
    RobotLinkFrame frame;
    memset(&frame, 0, sizeof(frame));
    frame.command = ROBOT_LINK_MOVE;
    copy_id(frame.boot_id, boot_id);
    frame.session = session;
    frame.sequence = sequence;
    frame.ticket = ticket;
    frame.left_percent = left_percent;
    frame.right_percent = right_percent;
    return frame;
}

RobotLinkFrame stop_frame(const char *boot_id, uint64_t session, uint64_t sequence)
{
    RobotLinkFrame frame;
    memset(&frame, 0, sizeof(frame));
    frame.command = ROBOT_LINK_STOP;
    copy_id(frame.boot_id, boot_id);
    frame.session = session;
    frame.sequence = sequence;
    return frame;
}

/* ------------------------------------------------------------------------
 * Sending and cycles
 * ------------------------------------------------------------------------ */

bool send(Bench *bench, RobotLinkFrame frame)
{
    frame.received_ms = bench->now_ms;
    return session_test_push(&bench->rig, &frame);
}

void cycle(Bench *bench)
{
    session_test_cycle(&bench->rig, bench->now_ms);
}

void send_and_cycle(Bench *bench, RobotLinkFrame frame)
{
    (void)send(bench, frame);
    cycle(bench);
}

/* ------------------------------------------------------------------------
 * Replies
 * ------------------------------------------------------------------------ */

uint32_t count_replies(const Bench *bench, SessionReplyKind kind)
{
    uint32_t count = 0u;
    for (uint32_t i = 0u; i < bench->rig.reply_count; ++i) {
        if (bench->rig.replies[i].kind == kind) {
            count = count + 1u;
        }
    }
    return count;
}

bool newest_reply(const Bench *bench, SessionReplyKind kind, SessionReply *reply)
{
    bool found = false;
    for (uint32_t i = 0u; i < bench->rig.reply_count; ++i) {
        if (bench->rig.replies[i].kind == kind) {
            *reply = bench->rig.replies[i];
            found = true;
        }
    }
    return found;
}

bool got_ack(const Bench *bench, uint64_t sequence)
{
    for (uint32_t i = 0u; i < bench->rig.reply_count; ++i) {
        const SessionReply *reply = &bench->rig.replies[i];
        if (reply->kind == SESSION_REPLY_ACK && reply->sequence == sequence) {
            return true;
        }
    }
    return false;
}

void clear_replies(Bench *bench)
{
    bench->rig.reply_count = 0u;
}

/* ------------------------------------------------------------------------
 * Whole steps
 * ------------------------------------------------------------------------ */

bool get_offer(Bench *bench, uint64_t *open_ticket)
{
    SessionReply offer;

    clear_replies(bench);
    send_and_cycle(bench, hello_frame(PEER));
    if (!newest_reply(bench, SESSION_REPLY_OFFER, &offer)) {
        return false;
    }
    *open_ticket = offer.ticket;
    clear_replies(bench);
    return true;
}

bool open_session(Bench *bench)
{
    uint64_t open_ticket = 0u;
    SessionReply opened;

    if (!get_offer(bench, &open_ticket)) {
        return false;
    }
    send_and_cycle(bench, open_frame(BOOT, PEER, open_ticket));
    if (!newest_reply(bench, SESSION_REPLY_OPENED, &opened)) {
        return false;
    }
    bench->session = opened.session;
    clear_replies(bench);
    return true;
}

bool get_ticket(Bench *bench, uint64_t *ticket)
{
    SessionReply grant;

    clear_replies(bench);
    send_and_cycle(bench, ticket_frame(BOOT, bench->session));
    if (!newest_reply(bench, SESSION_REPLY_GRANT, &grant)) {
        return false;
    }
    *ticket = grant.ticket;
    clear_replies(bench);
    return true;
}

bool move_acked(Bench *bench, uint64_t sequence, int16_t left_percent, int16_t right_percent)
{
    uint64_t ticket = 0u;

    if (!get_ticket(bench, &ticket)) {
        return false;
    }
    send_and_cycle(bench, move_frame(BOOT, bench->session, sequence, ticket,
                                     left_percent, right_percent));
    return got_ack(bench, sequence);
}

/* ------------------------------------------------------------------------
 * Outputs
 * ------------------------------------------------------------------------ */

RobotControlState control_state(const Bench *bench)
{
    return bench->rig.control.control.state;
}

RobotActuatorState wheel_output(const Bench *bench, RobotWheel wheel)
{
    return bench->rig.control.control.outputs.wheel[wheel];
}

uint32_t drive_count(const Bench *bench)
{
    return bench->rig.control.drive_apply_count;
}

bool both_wheels_disabled(const Bench *bench)
{
    for (int i = 0; i < ROBOT_WHEEL_COUNT; ++i) {
        RobotActuatorState wheel = wheel_output(bench, (RobotWheel)i);
        if (wheel.mode != ROBOT_MOTOR_DISABLED) {
            return false;
        }
        if (wheel.enable_requested || wheel.brake_requested) {
            return false;
        }
        if (wheel.demand_percent != 0) {
            return false;
        }
    }
    return true;
}

bool both_wheels_braking(const Bench *bench)
{
    for (int i = 0; i < ROBOT_WHEEL_COUNT; ++i) {
        RobotActuatorState wheel = wheel_output(bench, (RobotWheel)i);
        if (wheel.mode != ROBOT_MOTOR_BRAKE) {
            return false;
        }
        if (!wheel.brake_requested) {
            return false;
        }
    }
    return true;
}
