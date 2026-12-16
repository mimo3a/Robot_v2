/* T031: PC tests for what MOVE and STOP do to the motors
 * (contracts/motor-link.md, robot_control.c).
 *
 * Main rules checked here:
 *   - A MOVE sets both wheels together, or nothing at all.
 *   - ACK comes only after the new outputs are really applied.
 *   - MOVE 0 0 turns both wheels off (not brake).
 *   - STOP brakes and wins over any MOVE in the same control cycle.
 *   - Only a fresh accepted MOVE can leave BRAKE.
 *   - A fault before the MOVE is applied: no motion and no ACK.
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

/* Expected mode of one wheel for a demand: plus forward, minus reverse, 0 off. */
static RobotMotorMode expected_mode(int16_t percent)
{
    if (percent > 0) {
        return ROBOT_MOTOR_FORWARD;
    }
    if (percent < 0) {
        return ROBOT_MOTOR_REVERSE;
    }
    return ROBOT_MOTOR_DISABLED;
}

/* Check one wheel against a demand. Returns 0 when it matches. */
static int check_wheel(RobotWheel wheel, int16_t percent)
{
    RobotActuatorState output = wheel_output(&bench, wheel);

    CHECK(output.demand_percent == percent);
    CHECK(output.mode == expected_mode(percent));
    CHECK(output.enable_requested == (percent != 0));
    CHECK(!output.brake_requested);
    return 0;
}


/* ------------------------------------------------------------------------
 * Accepted MOVE
 * ------------------------------------------------------------------------ */

/* Full range and every sign mix: -100, 0 and +100 on each wheel. */
static int full_range_pairs(void)
{
    static const int16_t pairs[][2] = {
        {100, 100}, {-100, -100}, {100, -100}, {-100, 100},
        {0, 100}, {100, 0}, {0, -100}, {-100, 0}, {37, -64},
    };
    const size_t pair_count = sizeof(pairs) / sizeof(pairs[0]);
    SessionReply ack;

    bench_start(&bench);
    CHECK(open_session(&bench));

    for (size_t i = 0u; i < pair_count; ++i) {
        int16_t left = pairs[i][0];
        int16_t right = pairs[i][1];
        uint64_t sequence = (uint64_t)i + 1u;

        CHECK(move_acked(&bench, sequence, left, right));
        CHECK(check_wheel(ROBOT_WHEEL_LEFT, left) == 0);
        CHECK(check_wheel(ROBOT_WHEEL_RIGHT, right) == 0);
        CHECK(control_state(&bench) == ROBOT_CONTROL_DRIVE);

        /* The ACK names this start, this session and this MOVE, and says DRIVE. */
        CHECK(newest_reply(&bench, SESSION_REPLY_ACK, &ack));
        CHECK(strcmp(ack.boot_id, BOOT) == 0);
        CHECK(ack.session == bench.session);
        CHECK(ack.sequence == sequence);
        CHECK(ack.state == ROBOT_CONTROL_DRIVE);
    }
    return 0;
}

/* MOVE 0 0 turns both wheels off. It is not a brake. */
static int both_zero_disables(void)
{
    bench_start(&bench);
    CHECK(open_session(&bench));

    CHECK(move_acked(&bench, 1u, 60, -60));
    CHECK(move_acked(&bench, 2u, 0, 0));
    CHECK(both_wheels_disabled(&bench));
    CHECK(control_state(&bench) != ROBOT_CONTROL_BRAKE);

    /* From BRAKE too: MOVE 0 0 is a valid new MOVE and turns the wheels off. */
    send_and_cycle(&bench, stop_frame(BOOT, bench.session, 3u));
    CHECK(both_wheels_braking(&bench));
    CHECK(move_acked(&bench, 4u, 0, 0));
    CHECK(both_wheels_disabled(&bench));
    CHECK(control_state(&bench) != ROBOT_CONTROL_BRAKE);
    return 0;
}

/* The 500 ms lease starts when the control cycle accepts the MOVE,
 * not when the frame arrived. */
static int lease_starts_at_commit(void)
{
    uint64_t ticket = 0u;

    bench_start(&bench);
    CHECK(open_session(&bench));
    CHECK(get_ticket(&bench, &ticket));

    /* The frame arrives now, the control cycle sees it 60 ms later. */
    CHECK(send(&bench, move_frame(BOOT, bench.session, 1u, ticket, 50, 50)));
    wait_ms(&bench, 60u);
    cycle(&bench);
    CHECK(got_ack(&bench, 1u));

    /* 499 ms after the accepting cycle: still driving. */
    wait_ms(&bench, 499u);
    cycle(&bench);
    CHECK(control_state(&bench) == ROBOT_CONTROL_DRIVE);

    /* 500 ms after it: off. */
    wait_ms(&bench, 1u);
    cycle(&bench);
    CHECK(control_state(&bench) != ROBOT_CONTROL_DRIVE);
    CHECK(both_wheels_disabled(&bench));
    return 0;
}


/* ------------------------------------------------------------------------
 * Refused MOVE: nothing changes
 * ------------------------------------------------------------------------ */

/* A value outside -100..100 on one wheel refuses the whole MOVE.
 * The other wheel does not change either. */
static int out_of_range_refused_whole(void)
{
    uint64_t ticket = 0u;
    uint32_t drives_before = 0u;

    bench_start(&bench);
    CHECK(open_session(&bench));
    CHECK(move_acked(&bench, 1u, 40, 40));
    drives_before = drive_count(&bench);

    /* Right wheel 101. The parser never makes such a frame, but control
     * must check the range itself too. */
    CHECK(get_ticket(&bench, &ticket));
    send_and_cycle(&bench, move_frame(BOOT, bench.session, 2u, ticket, 50, 101));
    CHECK(!got_ack(&bench, 2u));

    /* Left wheel -101. */
    send_and_cycle(&bench, move_frame(BOOT, bench.session, 2u, ticket, -101, 0));
    CHECK(!got_ack(&bench, 2u));

    /* Still the old pair on both wheels, nothing new driven. */
    CHECK(check_wheel(ROBOT_WHEEL_LEFT, 40) == 0);
    CHECK(check_wheel(ROBOT_WHEEL_RIGHT, 40) == 0);
    CHECK(drive_count(&bench) == drives_before);

    /* The ticket and sequence 2 are not used up: a valid MOVE works. */
    send_and_cycle(&bench, move_frame(BOOT, bench.session, 2u, ticket, 10, -10));
    CHECK(got_ack(&bench, 2u));
    CHECK(check_wheel(ROBOT_WHEEL_LEFT, 10) == 0);
    CHECK(check_wheel(ROBOT_WHEEL_RIGHT, -10) == 0);
    return 0;
}

/* The hardware write fails: no ACK, motors off, fault state. */
static int hardware_failure_no_ack(void)
{
    uint64_t ticket = 0u;

    bench_start(&bench);
    CHECK(open_session(&bench));
    CHECK(get_ticket(&bench, &ticket));

    bench.rig.control.hardware.fail_commit = true;
    send_and_cycle(&bench, move_frame(BOOT, bench.session, 1u, ticket, 50, 50));

    CHECK(!got_ack(&bench, 1u));
    CHECK(control_state(&bench) == ROBOT_CONTROL_FAULT_DISABLED);
    CHECK(both_wheels_disabled(&bench));
    return 0;
}

/* A fatal fault after the GRANT but before the MOVE: no motion, no ACK. */
static int fatal_before_commit(void)
{
    uint64_t ticket = 0u;
    uint32_t drives_before = 0u;

    bench_start(&bench);
    CHECK(open_session(&bench));
    CHECK(get_ticket(&bench, &ticket));
    drives_before = drive_count(&bench);

    session_test_inject_fatal(&bench.rig);
    send_and_cycle(&bench, move_frame(BOOT, bench.session, 1u, ticket, 50, 50));

    CHECK(!got_ack(&bench, 1u));
    CHECK(control_state(&bench) == ROBOT_CONTROL_FAULT_DISABLED);
    CHECK(both_wheels_disabled(&bench));
    CHECK(drive_count(&bench) == drives_before);
    return 0;
}

/* A fatal fault while the MOVE waits in the queue: same result. */
static int fatal_while_queued(void)
{
    uint64_t ticket = 0u;

    bench_start(&bench);
    CHECK(open_session(&bench));
    CHECK(get_ticket(&bench, &ticket));

    CHECK(send(&bench, move_frame(BOOT, bench.session, 1u, ticket, 50, 50)));
    session_test_inject_fatal(&bench.rig);
    cycle(&bench);

    CHECK(!got_ack(&bench, 1u));
    CHECK(control_state(&bench) == ROBOT_CONTROL_FAULT_DISABLED);
    CHECK(both_wheels_disabled(&bench));
    CHECK(drive_count(&bench) == 0u);
    return 0;
}


/* ------------------------------------------------------------------------
 * STOP
 * ------------------------------------------------------------------------ */

/* STOP brakes both wheels and is ACKed with state BRAKE.
 * It also works before any MOVE. */
static int stop_brakes(void)
{
    SessionReply ack;

    bench_start(&bench);
    CHECK(open_session(&bench));

    send_and_cycle(&bench, stop_frame(BOOT, bench.session, 1u));
    CHECK(got_ack(&bench, 1u));
    CHECK(newest_reply(&bench, SESSION_REPLY_ACK, &ack));
    CHECK(ack.state == ROBOT_CONTROL_BRAKE);
    CHECK(control_state(&bench) == ROBOT_CONTROL_BRAKE);
    CHECK(both_wheels_braking(&bench));
    return 0;
}

/* STOP needs a new, higher sequence number like MOVE does. */
static int stop_needs_new_sequence(void)
{
    bench_start(&bench);
    CHECK(open_session(&bench));
    CHECK(move_acked(&bench, 5u, 50, 50));
    clear_replies(&bench);

    send_and_cycle(&bench, stop_frame(BOOT, bench.session, 5u)); /* repeated */
    CHECK(!got_ack(&bench, 5u));
    CHECK(control_state(&bench) == ROBOT_CONTROL_DRIVE);

    send_and_cycle(&bench, stop_frame(BOOT, bench.session, 6u));
    CHECK(got_ack(&bench, 6u));
    CHECK(both_wheels_braking(&bench));
    return 0;
}

/* MOVE and STOP in the same control cycle: STOP wins, whatever the order
 * and even if the MOVE has the higher number. The MOVE is refused and its
 * ticket is no longer valid. */
static int stop_wins_in_same_cycle(void)
{
    uint64_t ticket = 0u;
    uint32_t drives_before = 0u;

    bench_start(&bench);
    CHECK(open_session(&bench));
    CHECK(move_acked(&bench, 1u, 30, 30));
    drives_before = drive_count(&bench);

    /* MOVE first, then STOP, one cycle. */
    CHECK(get_ticket(&bench, &ticket));
    CHECK(send(&bench, move_frame(BOOT, bench.session, 3u, ticket, 80, 80)));
    CHECK(send(&bench, stop_frame(BOOT, bench.session, 2u)));
    cycle(&bench);

    CHECK(got_ack(&bench, 2u));
    CHECK(!got_ack(&bench, 3u));
    CHECK(both_wheels_braking(&bench));
    CHECK(drive_count(&bench) == drives_before);

    /* The ticket from before the STOP does not work any more. */
    clear_replies(&bench);
    send_and_cycle(&bench, move_frame(BOOT, bench.session, 4u, ticket, 80, 80));
    CHECK(!got_ack(&bench, 4u));
    CHECK(both_wheels_braking(&bench));

    /* STOP first, then MOVE, one cycle: the MOVE is refused too. */
    CHECK(get_ticket(&bench, &ticket));
    CHECK(send(&bench, stop_frame(BOOT, bench.session, 5u)));
    CHECK(send(&bench, move_frame(BOOT, bench.session, 6u, ticket, 80, 80)));
    cycle(&bench);
    CHECK(got_ack(&bench, 5u));
    CHECK(!got_ack(&bench, 6u));
    CHECK(both_wheels_braking(&bench));
    return 0;
}

/* STOP, TICKET and MOVE in one cycle. Ticket numbers go up by one, so the
 * peer could guess the ticket that this TICKET will get. The MOVE must still
 * be refused: after a valid STOP no MOVE of the same cycle counts. */
static int stop_wins_over_guessed_ticket(void)
{
    uint64_t ticket = 0u;
    uint64_t guessed = 0u;

    bench_start(&bench);
    CHECK(open_session(&bench));
    CHECK(move_acked(&bench, 1u, 30, 30));

    /* The last granted ticket tells the peer the next number. */
    CHECK(get_ticket(&bench, &ticket));
    guessed = ticket + 1u;

    CHECK(send(&bench, stop_frame(BOOT, bench.session, 2u)));
    CHECK(send(&bench, ticket_frame(BOOT, bench.session)));
    CHECK(send(&bench, move_frame(BOOT, bench.session, 3u, guessed, 80, 80)));
    cycle(&bench);

    CHECK(got_ack(&bench, 2u));
    CHECK(!got_ack(&bench, 3u));
    CHECK(both_wheels_braking(&bench));
    return 0;
}

/* A wrong STOP (old session, old boot ID, repeated number) in the same cycle
 * must not block a correct MOVE. */
static int bad_stop_does_not_block_move(void)
{
    uint64_t ticket = 0u;
    uint64_t old_session = 0u;

    bench_start(&bench);
    CHECK(open_session(&bench));
    old_session = bench.session;
    CHECK(open_session(&bench));
    CHECK(move_acked(&bench, 1u, 20, 20));

    CHECK(get_ticket(&bench, &ticket));
    CHECK(send(&bench, stop_frame(BOOT, old_session, 2u)));
    CHECK(send(&bench, stop_frame(OLD_BOOT, bench.session, 2u)));
    CHECK(send(&bench, stop_frame(BOOT, bench.session, 1u)));
    CHECK(send(&bench, move_frame(BOOT, bench.session, 2u, ticket, 70, -70)));
    cycle(&bench);

    CHECK(got_ack(&bench, 2u));
    CHECK(count_replies(&bench, SESSION_REPLY_ACK) == 1u);
    CHECK(control_state(&bench) == ROBOT_CONTROL_DRIVE);
    CHECK(check_wheel(ROBOT_WHEEL_LEFT, 70) == 0);
    CHECK(check_wheel(ROBOT_WHEEL_RIGHT, -70) == 0);
    return 0;
}

/* STOP has its own place: even when the MOVE queue is full, a STOP is
 * taken and handled in the next cycle. */
static int stop_taken_when_queue_full(void)
{
    bool refused = false;

    bench_start(&bench);
    CHECK(open_session(&bench));
    CHECK(move_acked(&bench, 1u, 30, 30));

    /* Fill the queue with MOVE frames until one is not taken.
     * The queue is small and bounded, so this must happen soon. */
    for (int i = 0; i < 20; ++i) {
        if (!send(&bench, move_frame(BOOT, bench.session, 100u + (uint64_t)i, 0u, 90, 90))) {
            refused = true;
            break;
        }
    }
    CHECK(refused);

    CHECK(send(&bench, stop_frame(BOOT, bench.session, 2u)));
    cycle(&bench);
    CHECK(got_ack(&bench, 2u));
    CHECK(both_wheels_braking(&bench));
    return 0;
}

/* BRAKE stays until a fresh accepted MOVE. Time, lease end, link loss,
 * tickets, a new session, a repeated STOP and refused MOVEs keep it. */
static int only_fresh_move_leaves_brake(void)
{
    uint64_t ticket = 0u;

    bench_start(&bench);
    CHECK(open_session(&bench));
    CHECK(move_acked(&bench, 1u, 50, 50));
    send_and_cycle(&bench, stop_frame(BOOT, bench.session, 2u));
    CHECK(both_wheels_braking(&bench));

    /* Two seconds of control cycles: far past the 500 ms lease. */
    for (int i = 0; i < 200; ++i) {
        wait_ms(&bench, 10u);
        cycle(&bench);
    }
    CHECK(both_wheels_braking(&bench));

    /* Link loss. */
    session_test_link_loss(&bench.rig);
    cycle(&bench);
    CHECK(both_wheels_braking(&bench));

    /* A new session, a ticket, another STOP. */
    CHECK(open_session(&bench));
    CHECK(get_ticket(&bench, &ticket));
    send_and_cycle(&bench, stop_frame(BOOT, bench.session, 1u));
    CHECK(both_wheels_braking(&bench));

    /* A refused MOVE (ticket granted before that STOP). */
    send_and_cycle(&bench, move_frame(BOOT, bench.session, 2u, ticket, 40, 40));
    CHECK(!got_ack(&bench, 2u));
    CHECK(both_wheels_braking(&bench));
    CHECK(control_state(&bench) == ROBOT_CONTROL_BRAKE);

    /* A fresh accepted MOVE leaves BRAKE. */
    CHECK(move_acked(&bench, 3u, 40, 40));
    CHECK(control_state(&bench) == ROBOT_CONTROL_DRIVE);
    CHECK(check_wheel(ROBOT_WHEEL_LEFT, 40) == 0);
    CHECK(check_wheel(ROBOT_WHEEL_RIGHT, 40) == 0);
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
    {"full_range_pairs", full_range_pairs},
    {"both_zero_disables", both_zero_disables},
    {"lease_starts_at_commit", lease_starts_at_commit},
    {"out_of_range_refused_whole", out_of_range_refused_whole},
    {"hardware_failure_no_ack", hardware_failure_no_ack},
    {"fatal_before_commit", fatal_before_commit},
    {"fatal_while_queued", fatal_while_queued},
    {"stop_brakes", stop_brakes},
    {"stop_needs_new_sequence", stop_needs_new_sequence},
    {"stop_wins_in_same_cycle", stop_wins_in_same_cycle},
    {"stop_wins_over_guessed_ticket", stop_wins_over_guessed_ticket},
    {"bad_stop_does_not_block_move", bad_stop_does_not_block_move},
    {"stop_taken_when_queue_full", stop_taken_when_queue_full},
    {"only_fresh_move_leaves_brake", only_fresh_move_leaves_brake},
};

int main(int argc, char **argv)
{
    const size_t case_count = sizeof(test_cases) / sizeof(test_cases[0]);

    if (argc != 2) {
        fputs("Give one control move case name.\n", stderr);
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

    fputs("Unknown control move case.\n", stderr);
    return 2;
}
