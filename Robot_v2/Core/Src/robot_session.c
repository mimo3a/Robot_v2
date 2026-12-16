#include "robot_session.h"

#include <string.h>

/* Bench link sessions, tickets and MOVE/STOP commands (T030).
 * See robot_session.h for the overview and the order of one cycle.
 *
 * Main rule: a frame is checked completely first. Only when every check
 * passed does anything change (sequence number, ticket, session, motors).
 * A refused frame changes nothing. */

/* ------------------------------------------------------------------------
 * Small helpers
 * ------------------------------------------------------------------------ */

/* True when two 32-digit IDs are the same. */
static bool same_id(const char *first, const char *second)
{
    return memcmp(first, second, ROBOT_LINK_ID_CHARS) == 0;
}

/* Copy a 32-digit ID and end it with '\0'. */
static void copy_id(char out[ROBOT_LINK_ID_CHARS + 1u], const char *id)
{
    memcpy(out, id, ROBOT_LINK_ID_CHARS);
    out[ROBOT_LINK_ID_CHARS] = '\0';
}

/* True when more than limit_ms passed since since_ms.
 * The subtraction of two uint32 values stays correct when the millisecond
 * clock wraps from 4294967295 to 0. */
static bool older_than(uint32_t now_ms, uint32_t since_ms, uint32_t limit_ms)
{
    uint32_t age_ms = now_ms - since_ms;
    return age_ms > limit_ms;
}

/* Give the next ticket number (open ticket or movement ticket).
 * Returns false when the counter is used up: then the link needs a restart.
 * The counter never wraps back to small numbers, so an old ticket can never
 * become valid again. */
static bool take_ticket_number(RobotSession *session, uint64_t *ticket)
{
    if (session->next_ticket == UINT64_MAX) {
        return false;
    }
    *ticket = session->next_ticket;
    session->next_ticket = session->next_ticket + 1u;
    return true;
}

/* Add one reply and fill in the boot ID. Returns NULL if the list is full
 * (cannot happen: one cycle handles at most ROBOT_SESSION_MAX_REPLIES frames). */
static RobotSessionReply *add_reply(const RobotSession *session,
                                    RobotSessionReply replies[ROBOT_SESSION_MAX_REPLIES],
                                    uint32_t *reply_count, RobotSessionReplyKind kind)
{
    RobotSessionReply *reply;

    if (*reply_count >= ROBOT_SESSION_MAX_REPLIES) {
        return NULL;
    }
    reply = &replies[*reply_count];
    *reply_count = *reply_count + 1u;

    memset(reply, 0, sizeof(*reply));
    reply->kind = kind;
    copy_id(reply->boot_id, session->boot_id);
    return reply;
}

/* End the current session. Its movement ticket is gone too.
 * If the motors are driving, they are turned off (LINK_DISABLED).
 * BRAKE and the other states stay as they are. */
static void end_session(RobotSession *session, RobotControl *control)
{
    session->session_open = false;
    session->move_ticket_valid = false;

    if (control->state == ROBOT_CONTROL_DRIVE) {
        robot_control_link_event(control, ROBOT_LINK_EVENT_LOSS);
    }
}

/* Checks shared by TICKET, MOVE and STOP: the frame is fresh enough, it has
 * this start's boot ID, and it belongs to the current open session. */
static bool frame_in_current_session(const RobotSession *session,
                                     const RobotLinkFrame *frame, uint32_t now_ms)
{
    if (!session->link_ready) {
        return false;
    }
    if (older_than(now_ms, frame->received_ms, ROBOT_SESSION_MAX_FRAME_AGE_MS)) {
        return false;
    }
    if (!same_id(frame->boot_id, session->boot_id)) {
        return false;
    }
    if (!session->session_open) {
        return false;
    }
    if (frame->session != session->session) {
        return false;
    }
    return true;
}

/* MOVE/STOP numbers start at 1 and must be larger than the last accepted one.
 * last_sequence starts at 0, so 0 is always refused. Gaps are allowed. */
static bool sequence_is_new(const RobotSession *session, uint64_t sequence)
{
    return sequence > session->last_sequence;
}

/* After an accepted MOVE/STOP: remember its number. If it is the largest
 * uint64 value, no higher number can follow, so the session ends here
 * (numbers never wrap silently). */
static void accept_sequence(RobotSession *session, RobotControl *control, uint64_t sequence)
{
    session->last_sequence = sequence;
    if (sequence == UINT64_MAX) {
        end_session(session, control);
    }
}

/* ------------------------------------------------------------------------
 * Step 1: old tickets
 * ------------------------------------------------------------------------ */

/* Throw away tickets older than 100 ms. This runs every cycle, so a ticket
 * is gone long before the millisecond clock could wrap and make it look
 * new again. */
static void forget_old_tickets(RobotSession *session, uint32_t now_ms)
{
    if (session->offer_valid) {
        if (older_than(now_ms, session->offer_given_ms, ROBOT_SESSION_TICKET_LIFETIME_MS)) {
            session->offer_valid = false;
        }
    }
    if (session->move_ticket_valid) {
        if (older_than(now_ms, session->move_ticket_given_ms,
                       ROBOT_SESSION_TICKET_LIFETIME_MS)) {
            session->move_ticket_valid = false;
        }
    }
}

/* ------------------------------------------------------------------------
 * Step 2: STOP
 * ------------------------------------------------------------------------ */

/* Returns true when the STOP was valid and accepted. */
static bool handle_stop(RobotSession *session, RobotControl *control,
                        const RobotLinkFrame *frame, uint32_t now_ms,
                        RobotSessionReply replies[ROBOT_SESSION_MAX_REPLIES],
                        uint32_t *reply_count)
{
    RobotControlResult result;
    RobotSessionReply *ack;
    uint64_t session_number;

    /* Check everything first. */
    if (!frame_in_current_session(session, frame, now_ms)) {
        return false;
    }
    if (!sequence_is_new(session, frame->sequence)) {
        return false;
    }

    /* Brake. This fails before readiness or after a fault. */
    result = robot_control_stop(control);
    if (result != ROBOT_CONTROL_ACCEPTED) {
        return false;
    }

    /* Accepted: every movement ticket given before this STOP is invalid. */
    session_number = session->session;
    session->move_ticket_valid = false;
    accept_sequence(session, control, frame->sequence);

    ack = add_reply(session, replies, reply_count, ROBOT_SESSION_REPLY_ACK);
    if (ack != NULL) {
        ack->session = session_number;
        ack->sequence = frame->sequence;
        ack->state = control->state;
    }
    return true;
}

/* ------------------------------------------------------------------------
 * Step 3: link problems
 * ------------------------------------------------------------------------ */

static void handle_link_problems(RobotSession *session, RobotSessionInbox *inbox,
                                 RobotControl *control)
{
    uint32_t link_losses = inbox->link_loss_count;
    uint32_t stop_overflows = inbox->stop_overflow_count;
    bool session_must_end = false;

    if (link_losses != session->link_loss_seen) {
        session->link_loss_seen = link_losses;
        session_must_end = true;
    }

    /* A STOP was lost because its places were full. We cannot know whether
     * it was valid, so we take the safe side: stop driving, end the session. */
    if (stop_overflows != session->stop_overflow_seen) {
        session->stop_overflow_seen = stop_overflows;
        session_must_end = true;
    }

    if (session_must_end) {
        end_session(session, control);
    }
}

/* ------------------------------------------------------------------------
 * Step 4: fatal check and lease
 * ------------------------------------------------------------------------ */

static void check_lease(RobotSession *session, RobotControl *control, uint32_t now_ms)
{
    RobotControlState before = control->state;

    robot_control_tick(control, now_ms);

    /* The 500 ms lease ran out: the data model ends the session too, so the
     * peer must open a new one before it can drive again. */
    if (before == ROBOT_CONTROL_DRIVE && control->state == ROBOT_CONTROL_LINK_DISABLED) {
        end_session(session, control);
    }
}

/* ------------------------------------------------------------------------
 * Step 5: normal frames
 * ------------------------------------------------------------------------ */

/* HELLO: give a new open ticket. It replaces the older one. */
static void handle_hello(RobotSession *session, const RobotLinkFrame *frame, uint32_t now_ms,
                         RobotSessionReply replies[ROBOT_SESSION_MAX_REPLIES],
                         uint32_t *reply_count)
{
    uint64_t open_ticket = 0u;
    RobotSessionReply *offer;

    if (!session->link_ready) {
        return;
    }
    if (older_than(now_ms, frame->received_ms, ROBOT_SESSION_MAX_FRAME_AGE_MS)) {
        return;
    }
    if (!take_ticket_number(session, &open_ticket)) {
        return;
    }

    session->offer_valid = true;
    session->offer_ticket = open_ticket;
    session->offer_given_ms = now_ms;
    copy_id(session->offer_peer_id, frame->peer_id);

    offer = add_reply(session, replies, reply_count, ROBOT_SESSION_REPLY_OFFER);
    if (offer != NULL) {
        copy_id(offer->peer_id, frame->peer_id);
        offer->ticket = open_ticket;
    }
}

/* OPEN: use the open ticket once and start a new session.
 * A new session ends the old one: DRIVE is turned off, BRAKE stays. */
static void handle_open(RobotSession *session, RobotControl *control,
                        const RobotLinkFrame *frame, uint32_t now_ms,
                        RobotSessionReply replies[ROBOT_SESSION_MAX_REPLIES],
                        uint32_t *reply_count)
{
    uint64_t new_session;
    RobotSessionReply *opened;

    /* Check everything first. */
    if (!session->link_ready) {
        return;
    }
    if (older_than(now_ms, frame->received_ms, ROBOT_SESSION_MAX_FRAME_AGE_MS)) {
        return;
    }
    if (!same_id(frame->boot_id, session->boot_id)) {
        return;
    }
    if (!session->offer_valid) {
        return;
    }
    if (frame->ticket != session->offer_ticket) {
        return;
    }
    if (!same_id(frame->peer_id, session->offer_peer_id)) {
        return;
    }
    if (older_than(now_ms, session->offer_given_ms, ROBOT_SESSION_TICKET_LIFETIME_MS)) {
        return;
    }
    /* Session numbers never wrap: at the largest value no more sessions. */
    if (session->next_session == UINT64_MAX) {
        return;
    }

    /* Accepted. The open ticket is used up. */
    session->offer_valid = false;

    end_session(session, control);

    new_session = session->next_session;
    session->next_session = session->next_session + 1u;

    session->session_open = true;
    session->session = new_session;
    copy_id(session->peer_id, frame->peer_id);
    session->last_sequence = 0u;
    session->move_ticket_valid = false;

    opened = add_reply(session, replies, reply_count, ROBOT_SESSION_REPLY_OPENED);
    if (opened != NULL) {
        copy_id(opened->peer_id, frame->peer_id);
        opened->session = new_session;
    }
}

/* TICKET: give a new movement ticket. It replaces the older one. */
static void handle_ticket(RobotSession *session, const RobotLinkFrame *frame, uint32_t now_ms,
                          RobotSessionReply replies[ROBOT_SESSION_MAX_REPLIES],
                          uint32_t *reply_count)
{
    uint64_t ticket = 0u;
    RobotSessionReply *grant;

    if (!frame_in_current_session(session, frame, now_ms)) {
        return;
    }
    if (!take_ticket_number(session, &ticket)) {
        return;
    }

    session->move_ticket_valid = true;
    session->move_ticket = ticket;
    session->move_ticket_given_ms = now_ms;

    grant = add_reply(session, replies, reply_count, ROBOT_SESSION_REPLY_GRANT);
    if (grant != NULL) {
        grant->session = session->session;
        grant->ticket = ticket;
    }
}

/* MOVE: check everything, let control set both wheels, and only then use up
 * the ticket and the sequence number and send the ACK. */
static void handle_move(RobotSession *session, RobotControl *control,
                        const RobotLinkFrame *frame, uint32_t now_ms, bool stop_accepted,
                        RobotSessionReply replies[ROBOT_SESSION_MAX_REPLIES],
                        uint32_t *reply_count)
{
    RobotDriveDemand demand;
    RobotControlResult result;
    RobotSessionReply *ack;
    uint64_t session_number;

    /* A valid STOP in this cycle wins over every MOVE of this cycle,
     * even one with a higher sequence number. */
    if (stop_accepted) {
        return;
    }
    if (!frame_in_current_session(session, frame, now_ms)) {
        return;
    }
    if (!sequence_is_new(session, frame->sequence)) {
        return;
    }
    if (!session->move_ticket_valid) {
        return;
    }
    if (frame->ticket != session->move_ticket) {
        return;
    }
    if (older_than(now_ms, session->move_ticket_given_ms, ROBOT_SESSION_TICKET_LIFETIME_MS)) {
        return;
    }

    /* Control checks the fault latch and the range and writes both wheels.
     * Any refusal here also leaves ticket and sequence unused. */
    demand.left_percent = frame->left_percent;
    demand.right_percent = frame->right_percent;
    result = robot_control_move(control, demand, now_ms);
    if (result != ROBOT_CONTROL_ACCEPTED) {
        return;
    }

    /* Accepted: the ticket is used up and the sequence number is taken. */
    session_number = session->session;
    session->move_ticket_valid = false;
    accept_sequence(session, control, frame->sequence);

    ack = add_reply(session, replies, reply_count, ROBOT_SESSION_REPLY_ACK);
    if (ack != NULL) {
        ack->session = session_number;
        ack->sequence = frame->sequence;
        ack->state = control->state;
    }
}

static void handle_normal(RobotSession *session, RobotControl *control,
                          const RobotLinkFrame *frame, uint32_t now_ms, bool stop_accepted,
                          RobotSessionReply replies[ROBOT_SESSION_MAX_REPLIES],
                          uint32_t *reply_count)
{
    switch (frame->command) {
    case ROBOT_LINK_HELLO:
        handle_hello(session, frame, now_ms, replies, reply_count);
        break;
    case ROBOT_LINK_OPEN:
        handle_open(session, control, frame, now_ms, replies, reply_count);
        break;
    case ROBOT_LINK_TICKET:
        handle_ticket(session, frame, now_ms, replies, reply_count);
        break;
    case ROBOT_LINK_MOVE:
        handle_move(session, control, frame, now_ms, stop_accepted, replies, reply_count);
        break;
    default:
        /* STOP never comes through the normal places. Anything else is ignored. */
        break;
    }
}

/* ------------------------------------------------------------------------
 * Public functions
 * ------------------------------------------------------------------------ */

void robot_session_inbox_init(RobotSessionInbox *inbox)
{
    memset(inbox, 0, sizeof(*inbox));
}

bool robot_session_push(RobotSessionInbox *inbox, const RobotLinkFrame *frame)
{
    uint32_t waiting;
    uint32_t slot;

    if (frame->command == ROBOT_LINK_STOP) {
        waiting = inbox->stop_written - inbox->stop_read;
        if (waiting >= ROBOT_SESSION_STOP_SLOTS) {
            inbox->stop_overflow_count = inbox->stop_overflow_count + 1u;
            return true;
        }
        slot = inbox->stop_written % ROBOT_SESSION_STOP_SLOTS;
        inbox->stop[slot] = *frame;
        inbox->stop_written = inbox->stop_written + 1u;
        return true;
    }

    waiting = inbox->normal_written - inbox->normal_read;
    if (waiting >= ROBOT_SESSION_NORMAL_SLOTS) {
        return false;
    }
    slot = inbox->normal_written % ROBOT_SESSION_NORMAL_SLOTS;
    inbox->normal[slot] = *frame;
    inbox->normal_written = inbox->normal_written + 1u;
    return true;
}

void robot_session_report_link_loss(RobotSessionInbox *inbox)
{
    inbox->link_loss_count = inbox->link_loss_count + 1u;
}

void robot_session_init(RobotSession *session, const char *boot_id)
{
    memset(session, 0, sizeof(*session));
    session->next_session = 1u;
    session->next_ticket = 1u;

    if (boot_id == NULL) {
        /* The RNG failed: no boot ID, so the link stays closed. */
        session->link_ready = false;
        return;
    }
    copy_id(session->boot_id, boot_id);
    session->link_ready = true;
}

uint32_t robot_session_cycle(RobotSession *session, RobotSessionInbox *inbox,
                             RobotControl *control, uint32_t now_ms,
                             RobotSessionReply replies[ROBOT_SESSION_MAX_REPLIES])
{
    uint32_t reply_count = 0u;
    bool stop_accepted = false;
    uint32_t stop_end;
    uint32_t normal_end;

    /* This cycle handles only frames that are already waiting now.
     * Frames that arrive later wait for the next cycle. */
    stop_end = inbox->stop_written;
    normal_end = inbox->normal_written;

    /* Step 1. */
    forget_old_tickets(session, now_ms);

    /* Step 2: all waiting STOP frames, before any MOVE. */
    while (inbox->stop_read != stop_end) {
        uint32_t slot = inbox->stop_read % ROBOT_SESSION_STOP_SLOTS;
        RobotLinkFrame frame = inbox->stop[slot];
        inbox->stop_read = inbox->stop_read + 1u;

        if (handle_stop(session, control, &frame, now_ms, replies, &reply_count)) {
            stop_accepted = true;
        }
    }

    /* Step 3. */
    handle_link_problems(session, inbox, control);

    /* Step 4. */
    check_lease(session, control, now_ms);

    /* Step 5: the waiting normal frames, oldest first. */
    while (inbox->normal_read != normal_end) {
        uint32_t slot = inbox->normal_read % ROBOT_SESSION_NORMAL_SLOTS;
        RobotLinkFrame frame = inbox->normal[slot];
        inbox->normal_read = inbox->normal_read + 1u;

        handle_normal(session, control, &frame, now_ms, stop_accepted, replies, &reply_count);
    }

    return reply_count;
}
