/* T033: PC tests for the bench link service (robot_link_service.c).
 *
 * These tests go through the whole path, as on the board:
 *   text bytes in (fake UART) -> parser -> inbox -> session cycle
 *   -> real control code and fake motor hardware -> reply text out.
 *
 * Words used here:
 *   boot ID   - random 32-digit number the MCU makes at every start.
 *   session   - number from OPENED; every MOVE/STOP must carry it.
 *   sequence  - MOVE/STOP number from the peer; must go up in a session.
 *
 * Every test case is a function that returns 0 when it passes.
 */
#include "control_test_adapter.h"
#include "fake_link_board.h"
#include "robot_link_service.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Stop the test case and print the failed line when a condition is false. */
#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "line %d: %s\n", __LINE__, #condition); \
        return 1; \
    } \
} while (0)

#define BOOT "0123456789ABCDEF0123456789ABCDEF"
#define PEER "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA"

/* Large, so they live here and not on the stack. */
static RobotLinkService service;
static ControlTestRig rig;
static RobotEncoder left_encoder;
static RobotEncoder right_encoder;
static uint32_t now_ms;

/* ------------------------------------------------------------------------
 * Small steps
 * ------------------------------------------------------------------------ */

/* Fresh board: control ready, link open with boot ID BOOT, clock at 1000 ms. */
static void start(void)
{
    fake_link_board_reset();
    control_test_init(&rig);
    (void)control_test_ready(&rig);
    robot_encoder_init(&left_encoder, 32u, 1, true, true);
    robot_encoder_init(&right_encoder, 16u, -1, true, true);
    robot_link_service_init(&service, BOOT);
    now_ms = 1000u;
}

/* One control cycle now. */
static void cycle(void)
{
    robot_link_service_cycle(&service, &rig.control, &left_encoder, &right_encoder, now_ms);
    control_test_observe(&rig);
}

/* Let the clock run with one cycle every 10 ms. */
static void run_ms(uint32_t milliseconds)
{
    for (uint32_t passed = 0u; passed < milliseconds; passed += 10u) {
        now_ms = now_ms + 10u;
        cycle();
    }
}

/* The peer sends one frame: body + '*' + CRC + LF. It arrives at arrival_ms. */
static void peer_sends_at(const char *body, uint32_t arrival_ms)
{
    char line[300];
    unsigned long crc = (unsigned long)robot_link_crc32(body, strlen(body));

    snprintf(line, sizeof(line), "%s*%08lX\n", body, crc);
    fake_link_board_receive_text(line, arrival_ms);
}

/* The same, but the frame arrives now. */
static void peer_sends(const char *body)
{
    peer_sends_at(body, now_ms);
}

/* True when a sent line has a correct CRC and ends with LF. */
static bool line_is_valid(const char *line)
{
    const char *star = strrchr(line, '*');
    char expected[16];
    size_t body_length;

    if (star == NULL) {
        return false;
    }
    body_length = (size_t)(star - line);
    snprintf(expected, sizeof(expected), "*%08lX\n",
             (unsigned long)robot_link_crc32(line, body_length));
    return strcmp(star, expected) == 0;
}

/* Copy field number "index" (0 = "V1") of a sent line, without the CRC part.
 * Fields are separated by single spaces; the body ends at '*'. */
static void field_of(const char *line, unsigned index, char *out, size_t out_size)
{
    unsigned current = 0u;
    size_t used = 0u;

    out[0] = '\0';
    for (size_t i = 0u; line[i] != '\0' && line[i] != '*'; ++i) {
        if (line[i] == ' ') {
            current = current + 1u;
            continue;
        }
        if (current == index && used + 1u < out_size) {
            out[used] = line[i];
            used = used + 1u;
            out[used] = '\0';
        }
    }
}

/* The newest sent line starts with this text. */
static bool newest_line_starts_with(const char *text)
{
    uint32_t count = fake_link_board_sent_count();
    if (count == 0u) {
        return false;
    }
    return strncmp(fake_link_board_sent(count - 1u), text, strlen(text)) == 0;
}

/* HELLO -> OFFER, OPEN -> OPENED. Returns the session number, 0 on failure. */
static unsigned long long open_session(void)
{
    char open_ticket[32];
    char session[32];
    char body[200];

    fake_link_board_clear_sent();
    peer_sends("V1 HELLO " PEER);
    cycle();
    if (fake_link_board_sent_count() != 1u) {
        return 0u;
    }
    field_of(fake_link_board_sent(0u), 4u, open_ticket, sizeof(open_ticket));

    snprintf(body, sizeof(body), "V1 OPEN " BOOT " " PEER " %s", open_ticket);
    peer_sends(body);
    cycle();
    if (!newest_line_starts_with("V1 OPENED " BOOT " " PEER " ")) {
        return 0u;
    }
    field_of(fake_link_board_sent(1u), 4u, session, sizeof(session));
    fake_link_board_clear_sent();
    return strtoull(session, NULL, 10);
}

/* Send a MOVE in this session and run one cycle. */
static void move(unsigned long long session, unsigned long long sequence, int left, int right)
{
    char body[200];
    snprintf(body, sizeof(body), "V1 MOVE " BOOT " %llu %llu %d %d", session, sequence, left, right);
    peer_sends(body);
    cycle();
}

/* Send a STOP in this session and run one cycle. */
static void stop(unsigned long long session, unsigned long long sequence)
{
    char body[200];
    snprintf(body, sizeof(body), "V1 STOP " BOOT " %llu %llu", session, sequence);
    peer_sends(body);
    cycle();
}

/* The expected ACK text without the CRC part. */
static void expected_ack(char *out, size_t out_size, unsigned long long session,
                         unsigned long long sequence, const char *state)
{
    snprintf(out, out_size, "V1 ACK " BOOT " %llu %llu %s*", session, sequence, state);
}

static bool both_wheels_off(void)
{
    for (int i = 0; i < ROBOT_WHEEL_COUNT; ++i) {
        RobotActuatorState wheel = rig.control.outputs.wheel[i];
        if (wheel.mode != ROBOT_MOTOR_DISABLED || wheel.enable_requested) {
            return false;
        }
    }
    return true;
}

/* ------------------------------------------------------------------------
 * Test cases
 * ------------------------------------------------------------------------ */

/* HELLO gets one OFFER line with boot ID, peer ID, an open ticket and a CRC. */
static int hello_gets_offer(void)
{
    char field[64];

    start();
    peer_sends("V1 HELLO " PEER);
    cycle();

    CHECK(fake_link_board_sent_count() == 1u);
    CHECK(line_is_valid(fake_link_board_sent(0u)));
    CHECK(newest_line_starts_with("V1 OFFER " BOOT " " PEER " "));
    field_of(fake_link_board_sent(0u), 4u, field, sizeof(field));
    CHECK(strlen(field) > 0u);
    return 0;
}

/* The whole way: open, MOVE drives with ACK DRIVE, STOP brakes with ACK BRAKE,
 * MOVE 0 0 gives READY_DISABLED. */
static int open_move_stop(void)
{
    unsigned long long session;
    char expected[200];

    start();
    session = open_session();
    CHECK(session != 0u);

    move(session, 1u, 30, -30);
    CHECK(fake_link_board_sent_count() == 1u);
    CHECK(line_is_valid(fake_link_board_sent(0u)));
    expected_ack(expected, sizeof(expected), session, 1u, "DRIVE");
    CHECK(strncmp(fake_link_board_sent(0u), expected, strlen(expected)) == 0);
    CHECK(rig.control.state == ROBOT_CONTROL_DRIVE);
    CHECK(rig.control.outputs.wheel[ROBOT_WHEEL_LEFT].demand_percent == 30);
    CHECK(rig.control.outputs.wheel[ROBOT_WHEEL_RIGHT].demand_percent == -30);

    stop(session, 2u);
    expected_ack(expected, sizeof(expected), session, 2u, "BRAKE");
    CHECK(strncmp(fake_link_board_sent(1u), expected, strlen(expected)) == 0);
    CHECK(rig.control.state == ROBOT_CONTROL_BRAKE);

    move(session, 3u, 0, 0);
    expected_ack(expected, sizeof(expected), session, 3u, "READY_DISABLED");
    CHECK(strncmp(fake_link_board_sent(2u), expected, strlen(expected)) == 0);
    CHECK(both_wheels_off());
    return 0;
}

/* A frame with a wrong CRC gets no reply and moves nothing. */
static int bad_crc_ignored(void)
{
    unsigned long long session;
    char line[200];

    start();
    session = open_session();
    CHECK(session != 0u);

    snprintf(line, sizeof(line), "V1 MOVE " BOOT " %llu 1 30 30*00000000\n", session);
    fake_link_board_receive_text(line, now_ms);
    cycle();

    CHECK(fake_link_board_sent_count() == 0u);
    CHECK(rig.drive_apply_count == 0u);
    CHECK(both_wheels_off());
    return 0;
}

/* A frame that arrives in two parts across two cycles still works. */
static int frame_over_two_cycles(void)
{
    unsigned long long session;
    char body[200];
    char line[220];
    char first[220];
    size_t half;

    start();
    session = open_session();
    CHECK(session != 0u);

    snprintf(body, sizeof(body), "V1 MOVE " BOOT " %llu 1 20 20", session);
    snprintf(line, sizeof(line), "%s*%08lX\n", body,
             (unsigned long)robot_link_crc32(body, strlen(body)));
    half = strlen(line) / 2u;
    memcpy(first, line, half);
    first[half] = '\0';

    fake_link_board_receive_text(first, now_ms);
    cycle();
    CHECK(fake_link_board_sent_count() == 0u);

    now_ms = now_ms + 10u;
    fake_link_board_receive_text(line + half, now_ms);
    cycle();
    CHECK(fake_link_board_sent_count() == 1u);
    CHECK(rig.control.state == ROBOT_CONTROL_DRIVE);
    return 0;
}

/* A UART error while driving: DRIVE turns off at the next cycle and the
 * session is closed. */
static int uart_error_ends_drive(void)
{
    unsigned long long session;

    start();
    session = open_session();
    move(session, 1u, 40, 40);
    CHECK(rig.control.state == ROBOT_CONTROL_DRIVE);

    fake_link_board_add_uart_error();
    now_ms = now_ms + 10u;
    cycle();
    CHECK(rig.control.state != ROBOT_CONTROL_DRIVE);
    CHECK(both_wheels_off());

    /* The old session does not accept a MOVE any more. */
    fake_link_board_clear_sent();
    move(session, 2u, 40, 40);
    CHECK(fake_link_board_sent_count() == 0u);
    CHECK(both_wheels_off());
    return 0;
}

/* Received bytes were lost (RX queue overflow): same as a UART error. */
static int rx_overflow_ends_drive(void)
{
    unsigned long long session;

    start();
    session = open_session();
    move(session, 1u, 40, 40);
    CHECK(rig.control.state == ROBOT_CONTROL_DRIVE);

    fake_link_board_add_rx_overflow();
    now_ms = now_ms + 10u;
    cycle();
    CHECK(both_wheels_off());
    return 0;
}

/* Errors from before the start do not break the first session: the first
 * cycle reports them as one link loss, but then no session is open yet. */
static int old_errors_ignored(void)
{
    unsigned long long session;

    fake_link_board_reset();
    fake_link_board_add_uart_error();
    fake_link_board_add_rx_overflow();
    control_test_init(&rig);
    (void)control_test_ready(&rig);
    robot_link_service_init(&service, BOOT);
    now_ms = 1000u;

    session = open_session();
    CHECK(session != 0u);
    move(session, 1u, 40, 40);
    run_ms(100u);
    CHECK(rig.control.state == ROBOT_CONTROL_DRIVE);
    return 0;
}

/* No new MOVE: after 500 ms the motors turn off by themselves. */
static int lease_runs_out(void)
{
    unsigned long long session;

    start();
    session = open_session();
    move(session, 1u, 50, 50);

    run_ms(490u);
    CHECK(rig.control.state == ROBOT_CONTROL_DRIVE);
    run_ms(10u);
    CHECK(rig.control.state != ROBOT_CONTROL_DRIVE);
    CHECK(both_wheels_off());
    return 0;
}

/* Without a boot ID (RNG failure) the link stays closed: no reply at all. */
static int closed_without_boot_id(void)
{
    fake_link_board_reset();
    control_test_init(&rig);
    (void)control_test_ready(&rig);
    robot_link_service_init(&service, NULL);
    now_ms = 1000u;

    peer_sends("V1 HELLO " PEER);
    cycle();
    CHECK(fake_link_board_sent_count() == 0u);
    CHECK(both_wheels_off());
    return 0;
}

/* The TX queue is full: the reply is lost and counted, nothing else breaks.
 * (The contract says an ACK is not guaranteed; the peer sees a missing ACK.) */
static int full_tx_counts_dropped_reply(void)
{
    start();
    fake_link_board_refuse_sends(true);

    peer_sends("V1 HELLO " PEER);
    cycle();
    CHECK(service.replies_dropped == 1u);

    fake_link_board_refuse_sends(false);
    peer_sends("V1 HELLO " PEER);
    cycle();
    CHECK(fake_link_board_sent_count() == 1u);
    return 0;
}

/* More than 4 normal frames before one cycle: 4 are handled, the rest are
 * refused and counted. */
static int fifth_frame_refused(void)
{
    start();
    for (int i = 0; i < 5; ++i) {
        peer_sends("V1 HELLO " PEER);
    }
    cycle();
    CHECK(fake_link_board_sent_count() == 4u);
    CHECK(service.frames_refused == 1u);
    return 0;
}

/* The largest numbers are written in full (20 digits for uint64). */
static int largest_numbers_in_text(void)
{
    RobotSessionReply reply;
    char line[ROBOT_LINK_MAX_WIRE_BYTES];
    size_t length;
    const char *expected = "V1 ACK " BOOT " 18446744073709551615 18446744073709551615 FAULT_DISABLED*";

    memset(&reply, 0, sizeof(reply));
    reply.kind = ROBOT_SESSION_REPLY_ACK;
    memcpy(reply.boot_id, BOOT, 33u);
    reply.session = UINT64_MAX;
    reply.sequence = UINT64_MAX;
    reply.state = ROBOT_CONTROL_FAULT_DISABLED;

    length = robot_link_service_format_reply(&reply, line);
    CHECK(length > 0u);
    CHECK(length < ROBOT_LINK_MAX_WIRE_BYTES);
    line[length] = '\0';
    CHECK(strncmp(line, expected, strlen(expected)) == 0);
    CHECK(line_is_valid(line));

    /* Zero is written as "0". */
    reply.session = 0u;
    reply.sequence = 0u;
    reply.state = ROBOT_CONTROL_INIT_DISABLED;
    length = robot_link_service_format_reply(&reply, line);
    line[length] = '\0';
    expected = "V1 ACK " BOOT " 0 0 INIT_DISABLED*";
    CHECK(strncmp(line, expected, strlen(expected)) == 0);
    return 0;
}


/* ------------------------------------------------------------------------
 * Test runner: CTest passes the case name as the only argument.
 * ------------------------------------------------------------------------ */

/* ------------------------------------------------------------------------
 * Telemetry (T038): STATE, ENC L, ENC R every 100 ms
 * ------------------------------------------------------------------------ */

/* Line number "index" of all sent lines (telemetry included) starts with text. */
static bool line_starts_with(uint32_t index, const char *text)
{
    return strncmp(fake_link_board_all(index), text, strlen(text)) == 0;
}

/* How many of all sent lines start with text. */
static uint32_t count_lines_starting(const char *text)
{
    uint32_t count = 0u;
    for (uint32_t i = 0u; i < fake_link_board_all_count(); ++i) {
        if (line_starts_with(i, text)) {
            count = count + 1u;
        }
    }
    return count;
}

/* Ten sets in one second: STATE, ENC L, ENC R, all with the same snapshot ID,
 * IDs 0, 1, 2 ... in order, every line with a right CRC. */
static int telemetry_every_100ms(void)
{
    char prefix[128];

    start();
    run_ms(1000u);

    CHECK(fake_link_board_all_count() == 30u);
    for (uint32_t set = 0u; set < 10u; ++set) {
        uint32_t first = set * 3u;

        snprintf(prefix, sizeof(prefix), "V1 STATE " BOOT " %lu ", (unsigned long)set);
        CHECK(line_starts_with(first, prefix));
        snprintf(prefix, sizeof(prefix), "V1 ENC " BOOT " %lu L ", (unsigned long)set);
        CHECK(line_starts_with(first + 1u, prefix));
        snprintf(prefix, sizeof(prefix), "V1 ENC " BOOT " %lu R ", (unsigned long)set);
        CHECK(line_starts_with(first + 2u, prefix));
        for (uint32_t i = first; i < first + 3u; ++i) {
            CHECK(line_is_valid(fake_link_board_all(i)));
        }
    }
    return 0;
}

/* Telemetry also comes without a session (watching without control):
 * session 0, state READY_DISABLED. */
static int telemetry_without_session(void)
{
    char field[64];

    start();
    run_ms(10u);

    CHECK(fake_link_board_all_count() == 3u);
    field_of(fake_link_board_all(0u), 4u, field, sizeof(field));
    CHECK(strcmp(field, "0") == 0);
    field_of(fake_link_board_all(0u), 5u, field, sizeof(field));
    CHECK(strcmp(field, "READY_DISABLED") == 0);
    return 0;
}

/* No boot ID (closed link): no telemetry at all. */
static int no_telemetry_without_boot_id(void)
{
    start();
    robot_link_service_init(&service, NULL);
    run_ms(500u);

    CHECK(fake_link_board_all_count() == 0u);
    return 0;
}

/* When a MOVE and a telemetry set come in the same cycle, the ACK goes out
 * first, and the set already shows the new state (DRIVE). */
static int ack_goes_before_telemetry(void)
{
    char field[64];
    char session_text[32];
    unsigned long long session;

    start();
    session = open_session();
    CHECK(session != 0u);

    now_ms = service.telemetry_sent_ms + 100u;   /* telemetry is due in this cycle */
    move(session, 1u, 30, 30);

    CHECK(fake_link_board_all_count() == 4u);
    CHECK(line_starts_with(0u, "V1 ACK "));
    CHECK(line_starts_with(1u, "V1 STATE "));
    field_of(fake_link_board_all(1u), 5u, field, sizeof(field));
    CHECK(strcmp(field, "DRIVE") == 0);
    field_of(fake_link_board_all(1u), 4u, field, sizeof(field));
    snprintf(session_text, sizeof(session_text), "%llu", session);
    CHECK(strcmp(field, session_text) == 0);
    return 0;
}

/* Too little TX room: no line of the set goes out (never a part of a set).
 * The next cycle with room sends the whole set, with the same snapshot ID. */
static int telemetry_waits_for_room(void)
{
    start();
    fake_link_board_set_tx_free(100u);
    run_ms(10u);
    CHECK(fake_link_board_all_count() == 0u);
    CHECK(service.telemetry_waits == 1u);

    fake_link_board_set_tx_free(2000u);
    run_ms(10u);
    CHECK(fake_link_board_all_count() == 3u);
    CHECK(line_starts_with(0u, "V1 STATE " BOOT " 0 "));
    CHECK(line_starts_with(1u, "V1 ENC " BOOT " 0 L "));
    CHECK(line_starts_with(2u, "V1 ENC " BOOT " 0 R "));
    return 0;
}

/* A HELLO flood: OFFER lines use at most 1000 bytes in one second, the rest
 * is dropped and counted, and telemetry still goes out every 100 ms. */
static int hello_flood_keeps_budget(void)
{
    uint32_t offer_bytes = 0u;

    start();
    for (uint32_t i = 0u; i < 50u; ++i) {
        now_ms = now_ms + 10u;
        peer_sends("V1 HELLO " PEER);
        cycle();
    }

    for (uint32_t i = 0u; i < fake_link_board_all_count(); ++i) {
        if (line_starts_with(i, "V1 OFFER ")) {
            offer_bytes = offer_bytes + (uint32_t)strlen(fake_link_board_all(i));
        }
    }
    CHECK(offer_bytes > 0u);
    CHECK(offer_bytes <= ROBOT_LINK_SERVICE_EXTRA_BYTES_PER_WINDOW);
    CHECK(service.extra_replies_dropped > 0u);
    CHECK(count_lines_starting("V1 STATE ") == 5u);   /* 500 ms */
    return 0;
}

/* OFFER waits when it would take the room a telemetry set needs. */
static int offer_keeps_room_for_telemetry(void)
{
    start();
    fake_link_board_set_tx_free(500u);   /* OFFER (about 90) + 480 does not fit */
    peer_sends("V1 HELLO " PEER);
    now_ms = now_ms + 10u;
    cycle();

    CHECK(count_lines_starting("V1 OFFER ") == 0u);
    CHECK(service.extra_replies_dropped == 1u);
    CHECK(count_lines_starting("V1 STATE ") == 1u);
    return 0;
}

/* ACK has no budget and needs no telemetry reserve: with only 300 bytes of
 * TX room (less than one telemetry set) the ACK still goes out. */
static int ack_not_limited(void)
{
    unsigned long long session;

    start();
    session = open_session();
    CHECK(session != 0u);

    fake_link_board_set_tx_free(300u);
    move(session, 1u, 20, 20);
    CHECK(fake_link_board_sent_count() == 1u);
    CHECK(newest_line_starts_with("V1 ACK "));
    return 0;
}

/* Normal traffic: MOVE every 100 ms for 2 seconds. In the second second the
 * board sends 10 ACK and 10 telemetry sets, at most 6900 bytes (contract). */
static int normal_traffic_budget(void)
{
    unsigned long long session;
    unsigned long long sequence = 1u;
    uint32_t bytes_at_one_second = 0u;
    uint32_t bytes_in_second_second;
    uint32_t acks_before = 0u;
    uint32_t states_before = 0u;

    start();
    session = open_session();
    CHECK(session != 0u);

    for (uint32_t i = 0u; i < 200u; ++i) {
        if (i == 100u) {
            bytes_at_one_second = fake_link_board_sent_bytes();
            acks_before = count_lines_starting("V1 ACK ");
            states_before = count_lines_starting("V1 STATE ");
        }
        now_ms = now_ms + 10u;
        if (i % 10u == 0u) {
            move(session, sequence, 50, -50);
            sequence = sequence + 1u;
        } else {
            cycle();
        }
    }

    bytes_in_second_second = fake_link_board_sent_bytes() - bytes_at_one_second;
    CHECK(bytes_in_second_second <= 6900u);
    CHECK(count_lines_starting("V1 ACK ") - acks_before == 10u);
    CHECK(count_lines_starting("V1 STATE ") - states_before == 10u);
    CHECK(rig.control.state == ROBOT_CONTROL_DRIVE);
    return 0;
}
/* The board reads its clock at the start of the cycle and then reads the UART.
 * A frame can end during that time. Then its arrival time is a little later
 * than the time of the cycle. Such a frame is new, not old (found in T043). */
static int check_frames_that_end_during_the_cycle(void)
{
    char body[200];
    char ack[200];
    unsigned long long session = open_session();

    CHECK(session != 0u);

    peer_sends_at("V1 HELLO " PEER, now_ms + 1u);
    cycle();
    CHECK(newest_line_starts_with("V1 OFFER "));

    snprintf(body, sizeof(body), "V1 MOVE " BOOT " %llu 1 30 30", session);
    peer_sends_at(body, now_ms + 1u);
    cycle();
    expected_ack(ack, sizeof(ack), session, 1u, "DRIVE");
    CHECK(newest_line_starts_with(ack));

    snprintf(body, sizeof(body), "V1 STOP " BOOT " %llu 2", session);
    peer_sends_at(body, now_ms + 1u);
    cycle();
    expected_ack(ack, sizeof(ack), session, 2u, "BRAKE");
    CHECK(newest_line_starts_with(ack));
    return 0;
}

static int frame_ends_during_cycle(void)
{
    start();
    return check_frames_that_end_during_the_cycle();
}

/* The same at the moment when the millisecond clock goes back to 0. */
static int frame_ends_during_cycle_at_clock_wrap(void)
{
    start();
    now_ms = UINT32_MAX;
    return check_frames_that_end_during_the_cycle();
}

/* The 100 ms age limit still works: 100 ms is allowed, 101 ms is too old. */
static int old_stop_still_refused(void)
{
    char body[200];
    unsigned long long session;

    start();
    session = open_session();
    CHECK(session != 0u);

    snprintf(body, sizeof(body), "V1 STOP " BOOT " %llu 1", session);
    peer_sends_at(body, now_ms - 101u);
    cycle();
    CHECK(fake_link_board_sent_count() == 0u);

    peer_sends_at(body, now_ms - 100u);
    cycle();
    CHECK(fake_link_board_sent_count() == 1u);
    return 0;
}

typedef struct {
    const char *name;
    int (*run)(void);
} TestCase;

static const TestCase test_cases[] = {
    {"hello_gets_offer", hello_gets_offer},
    {"open_move_stop", open_move_stop},
    {"bad_crc_ignored", bad_crc_ignored},
    {"frame_over_two_cycles", frame_over_two_cycles},
    {"uart_error_ends_drive", uart_error_ends_drive},
    {"rx_overflow_ends_drive", rx_overflow_ends_drive},
    {"old_errors_ignored", old_errors_ignored},
    {"lease_runs_out", lease_runs_out},
    {"closed_without_boot_id", closed_without_boot_id},
    {"full_tx_counts_dropped_reply", full_tx_counts_dropped_reply},
    {"fifth_frame_refused", fifth_frame_refused},
    {"largest_numbers_in_text", largest_numbers_in_text},
    {"telemetry_every_100ms", telemetry_every_100ms},
    {"telemetry_without_session", telemetry_without_session},
    {"no_telemetry_without_boot_id", no_telemetry_without_boot_id},
    {"ack_goes_before_telemetry", ack_goes_before_telemetry},
    {"telemetry_waits_for_room", telemetry_waits_for_room},
    {"hello_flood_keeps_budget", hello_flood_keeps_budget},
    {"offer_keeps_room_for_telemetry", offer_keeps_room_for_telemetry},
    {"normal_traffic_budget", normal_traffic_budget},
    {"ack_not_limited", ack_not_limited},
    {"frame_ends_during_cycle", frame_ends_during_cycle},
    {"frame_ends_during_cycle_at_clock_wrap", frame_ends_during_cycle_at_clock_wrap},
    {"old_stop_still_refused", old_stop_still_refused},
};

int main(int argc, char **argv)
{
    const size_t case_count = sizeof(test_cases) / sizeof(test_cases[0]);

    if (argc != 2) {
        fputs("Give one link service case name.\n", stderr);
        return 2;
    }
    for (size_t i = 0u; i < case_count; ++i) {
        if (strcmp(argv[1], test_cases[i].name) == 0) {
            return test_cases[i].run();
        }
    }
    fputs("Unknown link service case.\n", stderr);
    return 2;
}
