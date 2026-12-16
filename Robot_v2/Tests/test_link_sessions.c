/* T031: PC tests for bench link sessions and tickets (contracts/motor-link.md).
 *
 * Words used here:
 *   boot ID      - random 32-digit number the MCU makes at every start (RNG).
 *   open ticket  - one-use number from OFFER, needed once for OPEN.
 *   session      - number from OPENED; every later frame must carry it.
 *   ticket       - one-use number from GRANT, needed for exactly one MOVE.
 *   sequence     - MOVE/STOP number from the peer; must go up in a session.
 *   lease        - a MOVE keeps the motors running for 500 ms only.
 *
 * The code under test is written in T030. Until then the RED placeholder
 * adapter is linked, and every case fails on purpose.
 * Every test case is a function that returns 0 when it passes.
 */
#include "session_test_steps.h"

#include <stdio.h>
#include <string.h>

/* Stop the test case and print the failed line when a condition is false. */
#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "line %d: %s\n", __LINE__, #condition); \
        return 1; \
    } \
} while (0)

/* The rig is large, so it lives here and not on the stack. */
static Bench bench;


/* ------------------------------------------------------------------------
 * Opening a session
 * ------------------------------------------------------------------------ */

/* HELLO -> OFFER, OPEN -> OPENED, TICKET -> GRANT. None of it moves a motor. */
static int handshake(void)
{
    SessionReply offer;
    SessionReply opened;
    SessionReply grant;

    bench_start(&bench);

    /* HELLO: the MCU answers with its boot ID, our peer ID and an open ticket. */
    send_and_cycle(&bench, hello_frame(PEER));
    CHECK(newest_reply(&bench, SESSION_REPLY_OFFER, &offer));
    CHECK(strcmp(offer.boot_id, BOOT) == 0);
    CHECK(strcmp(offer.peer_id, PEER) == 0);
    clear_replies(&bench);

    /* OPEN with that ticket: the MCU confirms a session. */
    send_and_cycle(&bench, open_frame(BOOT, PEER, offer.ticket));
    CHECK(newest_reply(&bench, SESSION_REPLY_OPENED, &opened));
    CHECK(strcmp(opened.boot_id, BOOT) == 0);
    CHECK(strcmp(opened.peer_id, PEER) == 0);
    clear_replies(&bench);

    /* TICKET in that session: the MCU grants a movement ticket. */
    send_and_cycle(&bench, ticket_frame(BOOT, opened.session));
    CHECK(newest_reply(&bench, SESSION_REPLY_GRANT, &grant));
    CHECK(strcmp(grant.boot_id, BOOT) == 0);
    CHECK(grant.session == opened.session);

    /* Still no motion: no ACK, motors off, nothing driven. */
    CHECK(count_replies(&bench, SESSION_REPLY_ACK) == 0u);
    CHECK(control_state(&bench) == ROBOT_CONTROL_READY_DISABLED);
    CHECK(both_wheels_disabled(&bench));
    CHECK(drive_count(&bench) == 0u);
    return 0;
}

/* The RNG failed at start, so there is no boot ID: the link stays closed. */
static int rng_failure_keeps_link_closed(void)
{
    memset(&bench, 0, sizeof(bench));
    session_test_init(&bench.rig, NULL);
    (void)session_test_ready(&bench.rig);
    bench.now_ms = 1000u;

    send_and_cycle(&bench, hello_frame(PEER));
    CHECK(count_replies(&bench, SESSION_REPLY_OFFER) == 0u);

    /* Guessing open tickets does not open a session either. */
    for (uint64_t guess = 0u; guess < 4u; ++guess) {
        send_and_cycle(&bench, open_frame(BOOT, PEER, guess));
    }
    CHECK(count_replies(&bench, SESSION_REPLY_OPENED) == 0u);
    CHECK(both_wheels_disabled(&bench));
    CHECK(drive_count(&bench) == 0u);
    return 0;
}

/* OPEN must carry this start's boot ID and the peer ID from HELLO. */
static int open_needs_boot_and_peer(void)
{
    uint64_t open_ticket = 0u;

    bench_start(&bench);

    CHECK(get_offer(&bench, &open_ticket));
    send_and_cycle(&bench, open_frame(OLD_BOOT, PEER, open_ticket));
    CHECK(count_replies(&bench, SESSION_REPLY_OPENED) == 0u);

    CHECK(get_offer(&bench, &open_ticket));
    send_and_cycle(&bench, open_frame(BOOT, OTHER_PEER, open_ticket));
    CHECK(count_replies(&bench, SESSION_REPLY_OPENED) == 0u);

    /* An open ticket that was never offered. */
    CHECK(get_offer(&bench, &open_ticket));
    send_and_cycle(&bench, open_frame(BOOT, PEER, open_ticket + 1u));
    CHECK(count_replies(&bench, SESSION_REPLY_OPENED) == 0u);
    return 0;
}

/* An open ticket works only once. */
static int open_ticket_used_once(void)
{
    uint64_t open_ticket = 0u;

    bench_start(&bench);
    CHECK(get_offer(&bench, &open_ticket));

    send_and_cycle(&bench, open_frame(BOOT, PEER, open_ticket));
    CHECK(count_replies(&bench, SESSION_REPLY_OPENED) == 1u);
    clear_replies(&bench);

    send_and_cycle(&bench, open_frame(BOOT, PEER, open_ticket));
    CHECK(count_replies(&bench, SESSION_REPLY_OPENED) == 0u);
    return 0;
}

/* An open ticket lives 100 ms: at 100 ms it works, at 101 ms it does not. */
static int open_ticket_lifetime(void)
{
    uint64_t open_ticket = 0u;

    bench_start(&bench);

    CHECK(get_offer(&bench, &open_ticket));
    wait_ms(&bench, 100u);
    send_and_cycle(&bench, open_frame(BOOT, PEER, open_ticket));
    CHECK(count_replies(&bench, SESSION_REPLY_OPENED) == 1u);

    CHECK(get_offer(&bench, &open_ticket));
    wait_ms(&bench, 101u);
    send_and_cycle(&bench, open_frame(BOOT, PEER, open_ticket));
    CHECK(count_replies(&bench, SESSION_REPLY_OPENED) == 0u);
    return 0;
}

/* Only the newest open ticket is valid. */
static int new_offer_replaces_old(void)
{
    uint64_t first = 0u;
    uint64_t second = 0u;

    bench_start(&bench);
    CHECK(get_offer(&bench, &first));
    CHECK(get_offer(&bench, &second));
    CHECK(first != second);

    send_and_cycle(&bench, open_frame(BOOT, PEER, first));
    CHECK(count_replies(&bench, SESSION_REPLY_OPENED) == 0u);

    send_and_cycle(&bench, open_frame(BOOT, PEER, second));
    CHECK(count_replies(&bench, SESSION_REPLY_OPENED) == 1u);
    return 0;
}

/* A new OPEN gives a larger session number and ends the old session. */
static int new_session_ends_old(void)
{
    uint64_t old_session = 0u;
    uint64_t ticket = 0u;

    bench_start(&bench);
    CHECK(open_session(&bench));
    old_session = bench.session;

    CHECK(open_session(&bench));
    CHECK(bench.session > old_session);

    /* The old session gets no ticket. */
    send_and_cycle(&bench, ticket_frame(BOOT, old_session));
    CHECK(count_replies(&bench, SESSION_REPLY_GRANT) == 0u);

    /* MOVE and STOP in the old session are refused, even with a fresh ticket. */
    CHECK(get_ticket(&bench, &ticket));
    send_and_cycle(&bench, move_frame(BOOT, old_session, 1u, ticket, 30, 30));
    send_and_cycle(&bench, stop_frame(BOOT, old_session, 2u));
    CHECK(count_replies(&bench, SESSION_REPLY_ACK) == 0u);
    CHECK(both_wheels_disabled(&bench));
    return 0;
}

/* Frames with the boot ID of an earlier start are refused. */
static int old_boot_refused(void)
{
    uint64_t ticket = 0u;

    bench_start(&bench);
    CHECK(open_session(&bench));

    send_and_cycle(&bench, ticket_frame(OLD_BOOT, bench.session));
    CHECK(count_replies(&bench, SESSION_REPLY_GRANT) == 0u);

    CHECK(get_ticket(&bench, &ticket));
    send_and_cycle(&bench, move_frame(OLD_BOOT, bench.session, 1u, ticket, 30, 30));
    send_and_cycle(&bench, stop_frame(OLD_BOOT, bench.session, 2u));
    CHECK(count_replies(&bench, SESSION_REPLY_ACK) == 0u);
    CHECK(control_state(&bench) == ROBOT_CONTROL_READY_DISABLED);
    CHECK(drive_count(&bench) == 0u);
    return 0;
}


/* ------------------------------------------------------------------------
 * Movement tickets
 * ------------------------------------------------------------------------ */

/* A movement ticket works for one MOVE only. */
static int ticket_used_once(void)
{
    uint64_t ticket = 0u;

    bench_start(&bench);
    CHECK(open_session(&bench));
    CHECK(get_ticket(&bench, &ticket));

    send_and_cycle(&bench, move_frame(BOOT, bench.session, 1u, ticket, 30, 30));
    CHECK(got_ack(&bench, 1u));
    clear_replies(&bench);

    send_and_cycle(&bench, move_frame(BOOT, bench.session, 2u, ticket, 60, 60));
    CHECK(!got_ack(&bench, 2u));
    CHECK(wheel_output(&bench, ROBOT_WHEEL_LEFT).demand_percent == 30);
    return 0;
}

/* A movement ticket lives 100 ms from the GRANT. */
static int ticket_lifetime(void)
{
    uint64_t ticket = 0u;

    bench_start(&bench);
    CHECK(open_session(&bench));

    CHECK(get_ticket(&bench, &ticket));
    wait_ms(&bench, 100u);
    send_and_cycle(&bench, move_frame(BOOT, bench.session, 1u, ticket, 30, 30));
    CHECK(got_ack(&bench, 1u));
    clear_replies(&bench);

    CHECK(get_ticket(&bench, &ticket));
    wait_ms(&bench, 101u);
    send_and_cycle(&bench, move_frame(BOOT, bench.session, 2u, ticket, 60, 60));
    CHECK(!got_ack(&bench, 2u));
    return 0;
}

/* Only the newest movement ticket is valid. */
static int new_grant_replaces_old(void)
{
    uint64_t first = 0u;
    uint64_t second = 0u;

    bench_start(&bench);
    CHECK(open_session(&bench));
    CHECK(get_ticket(&bench, &first));
    CHECK(get_ticket(&bench, &second));
    CHECK(first != second);

    send_and_cycle(&bench, move_frame(BOOT, bench.session, 1u, first, 30, 30));
    CHECK(!got_ack(&bench, 1u));

    send_and_cycle(&bench, move_frame(BOOT, bench.session, 1u, second, 30, 30));
    CHECK(got_ack(&bench, 1u));
    return 0;
}

/* A ticket number that was never granted is refused. */
static int unseen_ticket_refused(void)
{
    uint64_t ticket = 0u;

    bench_start(&bench);
    CHECK(open_session(&bench));
    CHECK(get_ticket(&bench, &ticket));

    send_and_cycle(&bench, move_frame(BOOT, bench.session, 1u, ticket + 1u, 30, 30));
    send_and_cycle(&bench, move_frame(BOOT, bench.session, 2u, ticket + 1000u, 30, 30));
    CHECK(count_replies(&bench, SESSION_REPLY_ACK) == 0u);
    CHECK(drive_count(&bench) == 0u);
    return 0;
}

/* A MOVE that waited more than 100 ms before the control cycle saw it is
 * refused, even though it was never used before. */
static int delayed_move_refused(void)
{
    uint64_t ticket = 0u;

    bench_start(&bench);
    CHECK(open_session(&bench));
    CHECK(get_ticket(&bench, &ticket));

    CHECK(send(&bench, move_frame(BOOT, bench.session, 1u, ticket, 30, 30)));
    wait_ms(&bench, 101u);
    cycle(&bench);

    CHECK(!got_ack(&bench, 1u));
    CHECK(drive_count(&bench) == 0u);
    CHECK(both_wheels_disabled(&bench));
    return 0;
}

/* STOP makes every movement ticket granted before it invalid. */
static int stop_cancels_tickets(void)
{
    uint64_t ticket = 0u;

    bench_start(&bench);
    CHECK(open_session(&bench));
    CHECK(get_ticket(&bench, &ticket));

    send_and_cycle(&bench, stop_frame(BOOT, bench.session, 1u));
    CHECK(got_ack(&bench, 1u));
    clear_replies(&bench);

    send_and_cycle(&bench, move_frame(BOOT, bench.session, 2u, ticket, 30, 30));
    CHECK(!got_ack(&bench, 2u));
    CHECK(both_wheels_braking(&bench));

    /* A ticket granted after the STOP works. */
    CHECK(move_acked(&bench, 3u, 30, 30));
    return 0;
}


/* ------------------------------------------------------------------------
 * Sequence numbers
 * ------------------------------------------------------------------------ */

/* MOVE/STOP numbers start at 1 and must go up. Gaps are allowed. */
static int sequence_goes_up(void)
{
    bench_start(&bench);
    CHECK(open_session(&bench));

    CHECK(!move_acked(&bench, 0u, 10, 10)); /* 0 is not allowed */
    CHECK(move_acked(&bench, 1u, 10, 10));
    CHECK(!move_acked(&bench, 1u, 20, 20)); /* repeated */
    CHECK(move_acked(&bench, 5u, 20, 20));  /* gap is fine */
    CHECK(!move_acked(&bench, 3u, 30, 30)); /* lower */
    CHECK(move_acked(&bench, 6u, 40, 40));

    CHECK(wheel_output(&bench, ROBOT_WHEEL_LEFT).demand_percent == 40);
    return 0;
}

/* A refused MOVE uses up nothing: not its sequence number, not its ticket. */
static int refused_move_changes_nothing(void)
{
    uint64_t ticket = 0u;

    bench_start(&bench);
    CHECK(open_session(&bench));
    CHECK(get_ticket(&bench, &ticket));

    /* Same numbers, but the boot ID is wrong: refused. */
    send_and_cycle(&bench, move_frame(OLD_BOOT, bench.session, 5u, ticket, 30, 30));
    CHECK(!got_ack(&bench, 5u));

    /* The correct MOVE with the same sequence and ticket still works. */
    send_and_cycle(&bench, move_frame(BOOT, bench.session, 5u, ticket, 30, 30));
    CHECK(got_ack(&bench, 5u));
    return 0;
}


/* ------------------------------------------------------------------------
 * Lease (500 ms of driving per accepted MOVE)
 * ------------------------------------------------------------------------ */

/* Only a new accepted MOVE extends the 500 ms. A refused MOVE, a TICKET
 * request or a HELLO do not keep the motors running. */
static int only_accepted_move_extends_lease(void)
{
    uint64_t ticket = 0u;

    bench_start(&bench);
    CHECK(open_session(&bench));
    CHECK(move_acked(&bench, 1u, 50, 50));
    CHECK(control_state(&bench) == ROBOT_CONTROL_DRIVE);

    /* After 300 ms: a refused MOVE (never granted ticket), a TICKET, a HELLO. */
    wait_ms(&bench, 300u);
    CHECK(get_ticket(&bench, &ticket));
    send_and_cycle(&bench, move_frame(BOOT, bench.session, 2u, ticket + 1u, 50, 50));
    send_and_cycle(&bench, hello_frame(PEER));
    CHECK(!got_ack(&bench, 2u));

    /* 499 ms after the accepted MOVE: still driving. */
    wait_ms(&bench, 199u);
    cycle(&bench);
    CHECK(control_state(&bench) == ROBOT_CONTROL_DRIVE);

    /* 500 ms after it: motors off. */
    wait_ms(&bench, 1u);
    cycle(&bench);
    CHECK(control_state(&bench) != ROBOT_CONTROL_DRIVE);
    CHECK(both_wheels_disabled(&bench));
    return 0;
}

/* When the 500 ms run out, the session ends too (data-model.md):
 * the old session gets no more tickets. */
static int lease_end_closes_session(void)
{
    bench_start(&bench);
    CHECK(open_session(&bench));
    CHECK(move_acked(&bench, 1u, 50, 50));

    wait_ms(&bench, 500u);
    cycle(&bench);
    CHECK(both_wheels_disabled(&bench));

    clear_replies(&bench);
    send_and_cycle(&bench, ticket_frame(BOOT, bench.session));
    CHECK(count_replies(&bench, SESSION_REPLY_GRANT) == 0u);
    return 0;
}

/* More STOP frames than STOP places before one cycle: one STOP is lost.
 * We cannot know whether it was valid, so the next cycle turns DRIVE off
 * and ends the session. */
static int stop_overflow_ends_drive(void)
{
    const uint64_t wrong_session = 999u;

    bench_start(&bench);
    CHECK(open_session(&bench));
    CHECK(move_acked(&bench, 1u, 50, 50));

    /* A STOP is always taken, even when its places are full. */
    for (uint64_t i = 0u; i < 5u; ++i) {
        CHECK(send(&bench, stop_frame(BOOT, wrong_session, 10u + i)));
    }
    cycle(&bench);
    CHECK(control_state(&bench) != ROBOT_CONTROL_DRIVE);
    CHECK(both_wheels_disabled(&bench));

    clear_replies(&bench);
    send_and_cycle(&bench, ticket_frame(BOOT, bench.session));
    CHECK(count_replies(&bench, SESSION_REPLY_GRANT) == 0u);
    return 0;
}

/* A new OPEN while driving turns the motors off. */
static int new_session_stops_drive(void)
{
    bench_start(&bench);
    CHECK(open_session(&bench));
    CHECK(move_acked(&bench, 1u, 50, 50));

    CHECK(open_session(&bench));
    CHECK(control_state(&bench) != ROBOT_CONTROL_DRIVE);
    CHECK(both_wheels_disabled(&bench));
    return 0;
}

/* A new OPEN while braking keeps braking. */
static int new_session_keeps_brake(void)
{
    bench_start(&bench);
    CHECK(open_session(&bench));
    send_and_cycle(&bench, stop_frame(BOOT, bench.session, 1u));
    CHECK(both_wheels_braking(&bench));

    CHECK(open_session(&bench));
    CHECK(control_state(&bench) == ROBOT_CONTROL_BRAKE);
    CHECK(both_wheels_braking(&bench));
    return 0;
}

/* After a link loss, motion needs a new OPEN, a new ticket and a new MOVE. */
static int link_loss_needs_new_session(void)
{
    uint64_t old_session = 0u;

    bench_start(&bench);
    CHECK(open_session(&bench));
    old_session = bench.session;
    CHECK(move_acked(&bench, 1u, 50, 50));

    session_test_link_loss(&bench.rig);
    cycle(&bench);
    CHECK(both_wheels_disabled(&bench));

    /* The old session gets no more tickets. */
    clear_replies(&bench);
    send_and_cycle(&bench, ticket_frame(BOOT, old_session));
    CHECK(count_replies(&bench, SESSION_REPLY_GRANT) == 0u);

    /* A new session works. Its sequence numbers start again at 1. */
    CHECK(open_session(&bench));
    CHECK(move_acked(&bench, 1u, 20, 20));
    return 0;
}


/* ------------------------------------------------------------------------
 * Parser and control together
 * ------------------------------------------------------------------------ */

/* Give text bytes to the real parser. Returns true when the last byte
 * completed a valid frame; *frame then holds it. */
static bool feed_text(RobotLinkParser *parser, const char *text, uint32_t now_ms,
                      RobotLinkFrame *frame)
{
    bool done = false;
    size_t length = strlen(text);

    for (size_t i = 0u; i < length; ++i) {
        done = robot_link_parse_byte(parser, (uint8_t)text[i], now_ms, frame);
    }
    return done;
}

/* A MOVE arrives in two parts with a control cycle in between.
 * The half frame does nothing; the whole frame is accepted. */
static int frame_split_across_cycles(void)
{
    uint64_t ticket = 0u;
    char body[160];
    char line[180];
    RobotLinkParser parser;
    RobotLinkFrame frame;

    bench_start(&bench);
    CHECK(open_session(&bench));
    CHECK(get_ticket(&bench, &ticket));

    /* Build the MOVE text with its CRC (cyclic redundancy check). */
    snprintf(body, sizeof(body), "V1 MOVE %s %llu 1 %llu 30 -30",
             BOOT, (unsigned long long)bench.session, (unsigned long long)ticket);
    snprintf(line, sizeof(line), "%s*%08lX\n",
             body, (unsigned long)robot_link_crc32(body, strlen(body)));

    /* Cut the line into two parts. */
    size_t half = strlen(line) / 2u;
    char first_part[180];
    memcpy(first_part, line, half);
    first_part[half] = '\0';
    const char *second_part = line + half;

    robot_link_parser_init(&parser);
    memset(&frame, 0, sizeof(frame));

    /* First part, then a control cycle: nothing happens. */
    CHECK(!feed_text(&parser, first_part, bench.now_ms, &frame));
    cycle(&bench);
    CHECK(count_replies(&bench, SESSION_REPLY_ACK) == 0u);
    CHECK(both_wheels_disabled(&bench));

    /* 10 ms later the rest arrives; the frame is complete and accepted. */
    wait_ms(&bench, 10u);
    CHECK(feed_text(&parser, second_part, bench.now_ms, &frame));
    CHECK(frame.received_ms == bench.now_ms);
    CHECK(session_test_push(&bench.rig, &frame));
    cycle(&bench);
    CHECK(got_ack(&bench, 1u));
    CHECK(wheel_output(&bench, ROBOT_WHEEL_LEFT).demand_percent == 30);
    CHECK(wheel_output(&bench, ROBOT_WHEEL_RIGHT).demand_percent == -30);
    return 0;
}


/* ------------------------------------------------------------------------
 * Test runner: CTest passes the case name as the only argument.
 * ------------------------------------------------------------------------ */

typedef struct {
    const char *name;
    int (*run)(void);
} TestCase;

static const TestCase test_cases[] = {
    {"handshake", handshake},
    {"rng_failure_keeps_link_closed", rng_failure_keeps_link_closed},
    {"open_needs_boot_and_peer", open_needs_boot_and_peer},
    {"open_ticket_used_once", open_ticket_used_once},
    {"open_ticket_lifetime", open_ticket_lifetime},
    {"new_offer_replaces_old", new_offer_replaces_old},
    {"new_session_ends_old", new_session_ends_old},
    {"old_boot_refused", old_boot_refused},
    {"ticket_used_once", ticket_used_once},
    {"ticket_lifetime", ticket_lifetime},
    {"new_grant_replaces_old", new_grant_replaces_old},
    {"unseen_ticket_refused", unseen_ticket_refused},
    {"delayed_move_refused", delayed_move_refused},
    {"stop_cancels_tickets", stop_cancels_tickets},
    {"sequence_goes_up", sequence_goes_up},
    {"refused_move_changes_nothing", refused_move_changes_nothing},
    {"only_accepted_move_extends_lease", only_accepted_move_extends_lease},
    {"lease_end_closes_session", lease_end_closes_session},
    {"stop_overflow_ends_drive", stop_overflow_ends_drive},
    {"new_session_stops_drive", new_session_stops_drive},
    {"new_session_keeps_brake", new_session_keeps_brake},
    {"link_loss_needs_new_session", link_loss_needs_new_session},
    {"frame_split_across_cycles", frame_split_across_cycles},
};

int main(int argc, char **argv)
{
    const size_t case_count = sizeof(test_cases) / sizeof(test_cases[0]);

    if (argc != 2) {
        fputs("Give one link session case name.\n", stderr);
        return 2;
    }

    for (size_t i = 0u; i < case_count; ++i) {
        if (strcmp(argv[1], test_cases[i].name) != 0) {
            continue;
        }
        /* Only the RED placeholder adapter stops here (test-first stage).
         * T030 adds the real adapter. */
        if (!session_test_adapter_available()) {
            fputs("T030 session code missing: intentional RED stage, "
                  "not a passing test.\n", stderr);
            return 1;
        }
        return test_cases[i].run();
    }

    fputs("Unknown link session case.\n", stderr);
    return 2;
}
