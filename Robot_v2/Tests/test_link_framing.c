/* T027: PC tests for the format of bench link frames (contracts/motor-link.md).
 *
 * What a frame looks like:
 *   body fields separated by one space, then '*', then the CRC as eight
 *   uppercase hex digits, then LF (line feed). A CR (carriage return) may
 *   stand right before the LF.
 *   Example:  V1 HELLO FEDCBA9876543210FEDCBA9876543210*F4A8FE34\n
 *
 * CRC means cyclic redundancy check: a number computed from the body.
 * If one byte of the body changes, the CRC no longer matches.
 *
 * These tests check only the format. Sessions, tickets and sequence numbers
 * are checked by the control task and get their own tests (T031).
 * No hardware RNG (random number generator) is needed here.
 *
 * Every test case is a function that returns 0 when it passes.
 * CTest runs each case by name, for example: link_framing_tests crc_errors
 */
#include "link_test_adapter.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

/* Stop the test case and print the failed line when a condition is false.
 * The same helper is used in the other test files of this project. */
#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "line %d: %s\n", __LINE__, #condition); \
        return 1; \
    } \
} while (0)

/* Example IDs: 32 uppercase hex digits each. */
#define BOOT "0123456789ABCDEF0123456789ABCDEF"
#define PEER "FEDCBA9876543210FEDCBA9876543210"

/* A simple valid body, used as "the next good frame" in many tests. */
#define HELLO_BODY "V1 HELLO " PEER

/* Largest uint64 value, and the value one above it. */
#define MAX_U64 "18446744073709551615"
#define TOO_BIG_U64 "18446744073709551616"

/* Enough room for the longest test line: 300 junk bytes plus one frame. */
#define TEXT_ROOM 600u


/* ------------------------------------------------------------------------
 * Helpers
 * ------------------------------------------------------------------------ */

/* Fill a frame with marker bytes (0x5A).
 * A rejected frame must not change the output, so after a rejection
 * the frame must still contain only marker bytes. */
static void set_marker(LinkTestFrame *frame)
{
    memset(frame, 0x5A, sizeof(*frame));
}

static bool is_unchanged(const LinkTestFrame *frame)
{
    LinkTestFrame marker;
    set_marker(&marker);
    return memcmp(frame, &marker, sizeof(marker)) == 0;
}

/* Write the CRC of the body as eight uppercase hex digits. */
static void crc_as_text(const char *body, char *crc_text, size_t room)
{
    uint32_t crc = link_test_crc32(body, strlen(body));
    snprintf(crc_text, room, "%08" PRIX32, crc);
}

/* Build a correct line: body, '*', CRC, then the line ending ("\n" or "\r\n"). */
static void make_line(char *line, size_t room, const char *body, const char *ending)
{
    char crc_text[16];
    crc_as_text(body, crc_text, sizeof(crc_text));
    snprintf(line, room, "%s*%s%s", body, crc_text, ending);
}

/* Send every byte of the text to the parser, all with the same arrival time.
 * Returns how many valid frames were completed. */
static unsigned send_text(LinkTestParser *parser, const char *text, uint32_t now_ms,
                          LinkTestFrame *frame)
{
    unsigned completed = 0u;
    size_t length = strlen(text);

    for (size_t i = 0u; i < length; ++i) {
        uint8_t byte = (uint8_t)text[i];
        bool done = link_test_receive_byte(parser, byte, now_ms, frame);
        if (done) {
            completed = completed + 1u;
        }
    }
    return completed;
}

/* Check that a body (sent with a correct CRC) is rejected.
 * Then check that a good frame right after it is still accepted:
 * one bad frame must not break the parser.
 * Returns 0 when both are true. */
static int expect_rejected(const char *body)
{
    LinkTestParser parser;
    LinkTestFrame frame;
    char line[TEXT_ROOM];

    link_test_parser_init(&parser);
    set_marker(&frame);

    /* Step 1: the bad frame gives no result and leaves the output alone. */
    make_line(line, sizeof(line), body, "\n");
    if (send_text(&parser, line, 100u, &frame) != 0u) {
        fprintf(stderr, "accepted a body that must be rejected: %s\n", body);
        return 1;
    }
    if (!is_unchanged(&frame)) {
        fprintf(stderr, "rejected body changed the output: %s\n", body);
        return 1;
    }

    /* Step 2: a good frame after it still works. */
    make_line(line, sizeof(line), HELLO_BODY, "\n");
    if (send_text(&parser, line, 101u, &frame) != 1u) {
        fprintf(stderr, "parser did not recover after body: %s\n", body);
        return 1;
    }
    return 0;
}

/* Check that a body (sent with a correct CRC) is accepted.
 * The decoded frame is returned in *frame. Returns 0 when accepted. */
static int expect_accepted(const char *body, LinkTestFrame *frame)
{
    LinkTestParser parser;
    char line[TEXT_ROOM];

    link_test_parser_init(&parser);
    set_marker(frame);

    make_line(line, sizeof(line), body, "\n");
    if (send_text(&parser, line, 100u, frame) != 1u) {
        fprintf(stderr, "rejected a body that must be accepted: %s\n", body);
        return 1;
    }
    return 0;
}


/* ------------------------------------------------------------------------
 * Test cases
 * ------------------------------------------------------------------------ */

/* The CRC is CRC-32/ISO-HDLC. Its known check value for "123456789" is
 * CBF43926 (from the contract). The two frames below have CRC values that
 * were computed outside this project (Python zlib.crc32), so the parser
 * cannot pass this test by agreeing with a wrong CRC of its own. */
static int crc_check_value(void)
{
    LinkTestParser parser;
    LinkTestFrame frame;

    CHECK(link_test_crc32("123456789", 9u) == UINT32_C(0xCBF43926));
    CHECK(link_test_crc32("", 0u) == UINT32_C(0x00000000));

    link_test_parser_init(&parser);
    set_marker(&frame);

    CHECK(send_text(&parser, "V1 HELLO " PEER "*F4A8FE34\n", 5u, &frame) == 1u);
    CHECK(frame.command == LINK_TEST_HELLO);

    CHECK(send_text(&parser, "V1 MOVE " BOOT " 7 3 42 -100 55*1866172F\r\n", 6u, &frame) == 1u);
    CHECK(frame.command == LINK_TEST_MOVE);
    return 0;
}

/* Each of the five peer commands, with all its fields. */
static int valid_commands(void)
{
    LinkTestFrame frame;

    /* HELLO <peer_id> */
    CHECK(expect_accepted("V1 HELLO " PEER, &frame) == 0);
    CHECK(frame.command == LINK_TEST_HELLO);
    CHECK(strcmp(frame.peer_id, PEER) == 0);
    CHECK(frame.received_ms == 100u);

    /* OPEN <boot_id> <peer_id> <open_ticket> */
    CHECK(expect_accepted("V1 OPEN " BOOT " " PEER " 77", &frame) == 0);
    CHECK(frame.command == LINK_TEST_OPEN);
    CHECK(strcmp(frame.boot_id, BOOT) == 0);
    CHECK(strcmp(frame.peer_id, PEER) == 0);
    CHECK(frame.ticket == 77u);

    /* TICKET <boot_id> <session> */
    CHECK(expect_accepted("V1 TICKET " BOOT " 5", &frame) == 0);
    CHECK(frame.command == LINK_TEST_TICKET);
    CHECK(strcmp(frame.boot_id, BOOT) == 0);
    CHECK(frame.session == 5u);

    /* MOVE <boot_id> <session> <sequence> <ticket> <left> <right> */
    CHECK(expect_accepted("V1 MOVE " BOOT " 5 9 12 -100 100", &frame) == 0);
    CHECK(frame.command == LINK_TEST_MOVE);
    CHECK(strcmp(frame.boot_id, BOOT) == 0);
    CHECK(frame.session == 5u);
    CHECK(frame.sequence == 9u);
    CHECK(frame.ticket == 12u);
    CHECK(frame.left_percent == -100);
    CHECK(frame.right_percent == 100);

    /* STOP <boot_id> <session> <sequence> */
    CHECK(expect_accepted("V1 STOP " BOOT " 5 10", &frame) == 0);
    CHECK(frame.command == LINK_TEST_STOP);
    CHECK(strcmp(frame.boot_id, BOOT) == 0);
    CHECK(frame.session == 5u);
    CHECK(frame.sequence == 10u);
    return 0;
}

/* LF ends a frame. CR is allowed only right before LF. */
static int line_endings(void)
{
    LinkTestParser parser;
    LinkTestFrame frame;
    char line[TEXT_ROOM];

    link_test_parser_init(&parser);
    set_marker(&frame);

    /* Good: LF alone. */
    make_line(line, sizeof(line), HELLO_BODY, "\n");
    CHECK(send_text(&parser, line, 1u, &frame) == 1u);

    /* Good: CR then LF. */
    make_line(line, sizeof(line), HELLO_BODY, "\r\n");
    CHECK(send_text(&parser, line, 2u, &frame) == 1u);

    /* Bad: two CRs before LF. */
    set_marker(&frame);
    make_line(line, sizeof(line), HELLO_BODY, "\r\r\n");
    CHECK(send_text(&parser, line, 3u, &frame) == 0u);
    CHECK(is_unchanged(&frame));

    /* CR alone does not end a frame. The frame is complete only when LF comes. */
    make_line(line, sizeof(line), HELLO_BODY, "\r");
    CHECK(send_text(&parser, line, 4u, &frame) == 0u);
    CHECK(is_unchanged(&frame));
    CHECK(send_text(&parser, "\n", 4u, &frame) == 1u);

    /* Bad: CR in the middle of the body. The CRC matches, so only the CR is wrong. */
    set_marker(&frame);
    make_line(line, sizeof(line), "V1 HELLO \r" PEER, "\n");
    CHECK(send_text(&parser, line, 5u, &frame) == 0u);
    CHECK(is_unchanged(&frame));
    return 0;
}

/* Wrong, missing or badly written CRC. */
static int crc_errors(void)
{
    LinkTestParser parser;
    LinkTestFrame frame;
    char crc_text[16];
    char changed[16];
    char line[TEXT_ROOM];

    link_test_parser_init(&parser);
    set_marker(&frame);
    crc_as_text(HELLO_BODY, crc_text, sizeof(crc_text));

    /* One byte of the body changed: the first ID digit F becomes E.
     * The CRC of the original body no longer matches. */
    snprintf(line, sizeof(line), "V1 HELLO E%s*%s\n", PEER + 1, crc_text);
    CHECK(send_text(&parser, line, 1u, &frame) == 0u);
    CHECK(is_unchanged(&frame));

    /* One CRC digit changed. */
    memcpy(changed, crc_text, sizeof(changed));
    if (changed[0] == '0') {
        changed[0] = '1';
    } else {
        changed[0] = '0';
    }
    snprintf(line, sizeof(line), "%s*%s\n", HELLO_BODY, changed);
    CHECK(send_text(&parser, line, 2u, &frame) == 0u);
    CHECK(is_unchanged(&frame));

    /* The CRC must use uppercase letters. The same value in lowercase is rejected.
     * (Only checked when the CRC contains at least one letter A..F.) */
    memcpy(changed, crc_text, sizeof(changed));
    bool has_letter = false;
    for (size_t i = 0u; i < 8u; ++i) {
        if (changed[i] >= 'A' && changed[i] <= 'F') {
            changed[i] = (char)(changed[i] - 'A' + 'a');
            has_letter = true;
        }
    }
    if (has_letter) {
        snprintf(line, sizeof(line), "%s*%s\n", HELLO_BODY, changed);
        CHECK(send_text(&parser, line, 3u, &frame) == 0u);
        CHECK(is_unchanged(&frame));
    }

    /* Only seven CRC digits: cut the text after the 7th digit. */
    memcpy(changed, crc_text, sizeof(changed));
    changed[7] = '\0';
    snprintf(line, sizeof(line), "%s*%s\n", HELLO_BODY, changed);
    CHECK(send_text(&parser, line, 4u, &frame) == 0u);
    CHECK(is_unchanged(&frame));

    /* Nine CRC digits: one extra 0 at the end. */
    snprintf(line, sizeof(line), "%s*%s0\n", HELLO_BODY, crc_text);
    CHECK(send_text(&parser, line, 5u, &frame) == 0u);
    CHECK(is_unchanged(&frame));

    /* The '*' is missing. */
    snprintf(line, sizeof(line), "%s%s\n", HELLO_BODY, crc_text);
    CHECK(send_text(&parser, line, 6u, &frame) == 0u);
    CHECK(is_unchanged(&frame));

    /* No CRC at all. */
    snprintf(line, sizeof(line), "%s\n", HELLO_BODY);
    CHECK(send_text(&parser, line, 7u, &frame) == 0u);
    CHECK(is_unchanged(&frame));

    /* After all these bad lines, the good frame is still accepted. */
    make_line(line, sizeof(line), HELLO_BODY, "\n");
    CHECK(send_text(&parser, line, 8u, &frame) == 1u);
    return 0;
}

/* Exactly one ASCII space between fields. No space at the start or the end. */
static int exact_spaces(void)
{
    CHECK(expect_rejected("V1  HELLO " PEER) == 0);                   /* two spaces */
    CHECK(expect_rejected(" V1 HELLO " PEER) == 0);                   /* space at start */
    CHECK(expect_rejected("V1 HELLO " PEER " ") == 0);                /* space at end */
    CHECK(expect_rejected("V1\tHELLO " PEER) == 0);                   /* tab, not a space */
    CHECK(expect_rejected("V1 TICKET " BOOT "  5") == 0);             /* two spaces */
    CHECK(expect_rejected("V1 MOVE " BOOT " 5 9 12 -100  100") == 0); /* two spaces */
    return 0;
}

/* uint64 fields (session, sequence, ticket) hold 0 .. 18446744073709551615.
 * A larger value makes the whole frame invalid. It is never cut or wrapped. */
static int uint64_bounds(void)
{
    LinkTestFrame frame;

    /* The largest value is accepted in every uint64 field. */
    CHECK(expect_accepted("V1 TICKET " BOOT " " MAX_U64, &frame) == 0);
    CHECK(frame.session == UINT64_MAX);

    CHECK(expect_accepted("V1 STOP " BOOT " 0 " MAX_U64, &frame) == 0);
    CHECK(frame.session == 0u);
    CHECK(frame.sequence == UINT64_MAX);

    CHECK(expect_accepted("V1 OPEN " BOOT " " PEER " " MAX_U64, &frame) == 0);
    CHECK(frame.ticket == UINT64_MAX);

    /* One above the largest value, and longer numbers, are rejected. */
    CHECK(expect_rejected("V1 TICKET " BOOT " " TOO_BIG_U64) == 0);
    CHECK(expect_rejected("V1 TICKET " BOOT " 99999999999999999999") == 0);
    CHECK(expect_rejected("V1 TICKET " BOOT " 100000000000000000000") == 0);
    CHECK(expect_rejected("V1 STOP " BOOT " 5 " TOO_BIG_U64) == 0);
    CHECK(expect_rejected("V1 MOVE " BOOT " 5 9 " TOO_BIG_U64 " 0 0") == 0);
    CHECK(expect_rejected("V1 OPEN " BOOT " " PEER " " TOO_BIG_U64) == 0);

    /* No leading zeros, so every number has one way to be written.
     * "0" itself is fine. (Decided in T029; the contract does not say.) */
    CHECK(expect_rejected("V1 TICKET " BOOT " 07") == 0);
    CHECK(expect_rejected("V1 TICKET " BOOT " 00") == 0);
    CHECK(expect_rejected("V1 STOP " BOOT " 5 010") == 0);
    CHECK(expect_accepted("V1 TICKET " BOOT " 0", &frame) == 0);
    CHECK(frame.session == 0u);

    /* Only digits: no sign, no letters, no hex prefix. */
    CHECK(expect_rejected("V1 TICKET " BOOT " -1") == 0);
    CHECK(expect_rejected("V1 TICKET " BOOT " +1") == 0);
    CHECK(expect_rejected("V1 TICKET " BOOT " 1A") == 0);
    CHECK(expect_rejected("V1 TICKET " BOOT " 0x10") == 0);
    return 0;
}

/* Wheel percent: -100 .. 100, written the normal way.
 * Zero is "0". Positive numbers have no '+'. No leading zeros. */
static int percent_bounds(void)
{
    static const char *const good_text[] = {"-100", "-99", "-1", "0", "1", "99", "100"};
    static const int16_t good_value[] = {-100, -99, -1, 0, 1, 99, 100};
    static const char *const bad_text[] = {
        "101", "-101", "1000",  /* out of range */
        "+1", "+0", "-0",       /* wrong sign */
        "01", "00", "-01",      /* leading zero */
        "1.0", "1e2", "--1",    /* not a whole number */
        "-", ""                 /* no digits */
    };
    const size_t good_count = sizeof(good_text) / sizeof(good_text[0]);
    const size_t bad_count = sizeof(bad_text) / sizeof(bad_text[0]);
    char body[TEXT_ROOM];
    LinkTestFrame frame;

    for (size_t i = 0u; i < good_count; ++i) {
        /* As the left wheel value. */
        snprintf(body, sizeof(body), "V1 MOVE " BOOT " 5 9 12 %s 0", good_text[i]);
        CHECK(expect_accepted(body, &frame) == 0);
        CHECK(frame.left_percent == good_value[i]);
        CHECK(frame.right_percent == 0);

        /* As the right wheel value. */
        snprintf(body, sizeof(body), "V1 MOVE " BOOT " 5 9 12 0 %s", good_text[i]);
        CHECK(expect_accepted(body, &frame) == 0);
        CHECK(frame.left_percent == 0);
        CHECK(frame.right_percent == good_value[i]);
    }

    for (size_t i = 0u; i < bad_count; ++i) {
        snprintf(body, sizeof(body), "V1 MOVE " BOOT " 5 9 12 %s 0", bad_text[i]);
        CHECK(expect_rejected(body) == 0);

        snprintf(body, sizeof(body), "V1 MOVE " BOOT " 5 9 12 0 %s", bad_text[i]);
        CHECK(expect_rejected(body) == 0);
    }
    return 0;
}

/* Boot ID and peer ID: exactly 32 uppercase hex digits. */
static int id_format(void)
{
    static const char *const bad_id[] = {
        "0123456789abcdef0123456789abcdef",   /* lowercase letters */
        "0123456789ABCDEF0123456789ABCDE",    /* 31 digits */
        "0123456789ABCDEF0123456789ABCDEF0",  /* 33 digits */
        "0123456789ABCDEF0123456789ABCDEG",   /* G is not a hex digit */
        "0123456789ABCDEF-123456789ABCDEF",   /* minus sign inside */
        ""                                    /* empty */
    };
    const size_t bad_count = sizeof(bad_id) / sizeof(bad_id[0]);
    char body[TEXT_ROOM];

    for (size_t i = 0u; i < bad_count; ++i) {
        /* Bad peer ID in HELLO. */
        snprintf(body, sizeof(body), "V1 HELLO %s", bad_id[i]);
        CHECK(expect_rejected(body) == 0);

        /* Bad boot ID in TICKET. */
        snprintf(body, sizeof(body), "V1 TICKET %s 5", bad_id[i]);
        CHECK(expect_rejected(body) == 0);

        /* Bad peer ID in OPEN. */
        snprintf(body, sizeof(body), "V1 OPEN " BOOT " %s 7", bad_id[i]);
        CHECK(expect_rejected(body) == 0);
    }
    return 0;
}

/* The version, the command name and the number of fields must match exactly. */
static int fields_and_names(void)
{
    /* Wrong version or command name. */
    CHECK(expect_rejected("V2 HELLO " PEER) == 0);
    CHECK(expect_rejected("v1 HELLO " PEER) == 0);
    CHECK(expect_rejected("V1 hello " PEER) == 0);
    CHECK(expect_rejected("V1 JUMP " PEER) == 0);
    CHECK(expect_rejected("HELLO " PEER) == 0);

    /* Frames that only the MCU sends are not valid input from the peer. */
    CHECK(expect_rejected("V1 ACK " BOOT " 5 9 DRIVE") == 0);
    CHECK(expect_rejected("V1 GRANT " BOOT " 5 12") == 0);

    /* One field missing, or one field too many. */
    CHECK(expect_rejected("V1 HELLO") == 0);
    CHECK(expect_rejected("V1 HELLO " PEER " 1") == 0);
    CHECK(expect_rejected("V1 OPEN " BOOT " " PEER) == 0);
    CHECK(expect_rejected("V1 OPEN " BOOT " " PEER " 7 8") == 0);
    CHECK(expect_rejected("V1 TICKET " BOOT) == 0);
    CHECK(expect_rejected("V1 TICKET " BOOT " 5 6") == 0);
    CHECK(expect_rejected("V1 MOVE " BOOT " 5 9 12 0") == 0);
    CHECK(expect_rejected("V1 MOVE " BOOT " 5 9 12 0 0 0") == 0);
    CHECK(expect_rejected("V1 STOP " BOOT " 5") == 0);
    CHECK(expect_rejected("V1 STOP " BOOT " 5 10 11") == 0);

    /* Empty body: only '*' and the CRC. */
    CHECK(expect_rejected("") == 0);
    return 0;
}

/* Bytes that are not printable ASCII make the frame invalid,
 * even when the CRC matches. The bad byte replaces one digit of the peer ID. */
static int non_ascii_bytes(void)
{
    static const uint8_t bad_bytes[] = {0x00u, 0x01u, 0x7Fu, 0x80u, 0xFFu};
    const size_t bad_count = sizeof(bad_bytes);
    const size_t body_length = strlen(HELLO_BODY);
    const size_t position = 12u; /* Inside the peer ID. */
    LinkTestParser parser;
    LinkTestFrame frame;
    uint8_t body[TEXT_ROOM];
    char crc_line[32];
    char line[TEXT_ROOM];

    link_test_parser_init(&parser);
    set_marker(&frame);

    for (size_t i = 0u; i < bad_count; ++i) {
        /* Make the body with one bad byte. Byte 0x00 cannot live inside a C
         * string, so the body is kept as a byte array with its own length. */
        memcpy(body, HELLO_BODY, body_length);
        body[position] = bad_bytes[i];

        /* Compute the CRC over exactly these bytes, so only the bad byte is wrong. */
        uint32_t crc = link_test_crc32(body, body_length);
        snprintf(crc_line, sizeof(crc_line), "*%08" PRIX32 "\n", crc);

        /* Send the body byte by byte, then the CRC and LF. */
        for (size_t k = 0u; k < body_length; ++k) {
            CHECK(!link_test_receive_byte(&parser, body[k], 1u, &frame));
        }
        CHECK(send_text(&parser, crc_line, 1u, &frame) == 0u);
        CHECK(is_unchanged(&frame));
    }

    /* The good frame still works afterwards. */
    make_line(line, sizeof(line), HELLO_BODY, "\n");
    CHECK(send_text(&parser, line, 2u, &frame) == 1u);
    return 0;
}

/* A frame may arrive in small pieces, and two frames may arrive together.
 * received_ms is the arrival time of the final LF. */
static int fragmentation(void)
{
    LinkTestParser parser;
    LinkTestFrame frame;
    char move_line[TEXT_ROOM];
    char stop_line[TEXT_ROOM];
    uint32_t now = 1000u;

    link_test_parser_init(&parser);
    set_marker(&frame);
    make_line(move_line, sizeof(move_line), "V1 MOVE " BOOT " 5 9 12 -40 40", "\r\n");
    make_line(stop_line, sizeof(stop_line), "V1 STOP " BOOT " 5 10", "\n");

    /* Part 1: the MOVE frame byte by byte, 3 ms apart (well below the 50 ms limit). */
    size_t move_length = strlen(move_line);
    size_t last = move_length - 1u;

    for (size_t i = 0u; i < last; ++i) {
        CHECK(!link_test_receive_byte(&parser, (uint8_t)move_line[i], now, &frame));
        CHECK(is_unchanged(&frame));
        now = now + 3u;
    }

    /* The final LF completes the frame. */
    CHECK(link_test_receive_byte(&parser, (uint8_t)move_line[last], now, &frame));
    CHECK(frame.command == LINK_TEST_MOVE);
    CHECK(frame.received_ms == now);
    CHECK(frame.left_percent == -40);
    CHECK(frame.right_percent == 40);

    /* Part 2: MOVE and STOP back to back, with no pause between them.
     * Each frame must be reported at its own LF, not before. */
    set_marker(&frame);
    CHECK(send_text(&parser, move_line, 2000u, &frame) == 1u);
    CHECK(frame.command == LINK_TEST_MOVE);
    CHECK(send_text(&parser, stop_line, 2000u, &frame) == 1u);
    CHECK(frame.command == LINK_TEST_STOP);
    CHECK(frame.sequence == 10u);
    return 0;
}

/* A line longer than 256 bytes (CR and LF counted) is thrown away up to and
 * including its LF. The next line is read normally. */
static int line_length(void)
{
    LinkTestParser parser;
    LinkTestFrame frame;
    char good_line[TEXT_ROOM];
    char long_line[TEXT_ROOM];

    link_test_parser_init(&parser);
    set_marker(&frame);
    make_line(good_line, sizeof(good_line), HELLO_BODY, "\n");
    size_t good_length = strlen(good_line);

    /* Part 1: 300 junk bytes and LF, then a good frame. */
    memset(long_line, 'X', 300u);
    long_line[300] = '\n';
    long_line[301] = '\0';
    CHECK(send_text(&parser, long_line, 1u, &frame) == 0u);
    CHECK(is_unchanged(&frame));
    CHECK(send_text(&parser, good_line, 2u, &frame) == 1u);

    /* Part 2: junk followed by a complete good frame, in one long line.
     * The whole line is too long, so it must be thrown away, including the
     * good frame at its end: the parser must not restart in the middle of a
     * line. Many junk lengths are tried, so any restart point would be found.
     * The good line is 51 bytes, so 206 junk bytes make a 257-byte line. */
    for (size_t junk = 206u; junk <= 300u; ++junk) {
        set_marker(&frame);
        memset(long_line, 'X', junk);
        memcpy(long_line + junk, good_line, good_length + 1u); /* +1 copies the end '\0'. */
        CHECK(strlen(long_line) > LINK_TEST_MAX_WIRE_BYTES);

        CHECK(send_text(&parser, long_line, 3u, &frame) == 0u);
        CHECK(is_unchanged(&frame));
    }

    /* The good frame alone still works afterwards. */
    CHECK(send_text(&parser, good_line, 4u, &frame) == 1u);
    return 0;
}

/* More than 50 ms between two bytes of one frame throws the partial frame away.
 * Exactly 50 ms is still allowed. The millisecond clock may wrap around. */
static int interbyte_gap(void)
{
    LinkTestParser parser;
    LinkTestFrame frame;
    char line[TEXT_ROOM];
    const uint32_t start = UINT32_MAX - 20u; /* The clock wraps during the frame. */
    uint32_t later;

    link_test_parser_init(&parser);
    set_marker(&frame);
    make_line(line, sizeof(line), HELLO_BODY, "\n");

    /* Part 1: first byte, then exactly 50 ms pause, then the rest. Kept.
     * start + 50 wraps past UINT32_MAX to a small number; that is fine. */
    later = start + 50u;
    CHECK(!link_test_receive_byte(&parser, (uint8_t)line[0], start, &frame));
    CHECK(send_text(&parser, line + 1, later, &frame) == 1u);
    CHECK(frame.received_ms == later);

    /* Part 2: same, but a 51 ms pause. The first byte is dropped,
     * so the rest ("1 HELLO ...") is not a valid frame. */
    set_marker(&frame);
    later = start + 51u;
    CHECK(!link_test_receive_byte(&parser, (uint8_t)line[0], start, &frame));
    CHECK(send_text(&parser, line + 1, later, &frame) == 0u);
    CHECK(is_unchanged(&frame));

    /* Part 3: a 51 ms pause in the middle of a frame ("V1 HEL" ... "LO ...").
     * The first 6 bytes are dropped, the rest is not a valid frame. */
    CHECK(send_text(&parser, "V1 HEL", 200u, &frame) == 0u);
    CHECK(send_text(&parser, line + 6, 251u, &frame) == 0u);
    CHECK(is_unchanged(&frame));

    /* Part 4: a long quiet time before a new frame is normal. */
    CHECK(send_text(&parser, line, 60000u, &frame) == 1u);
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
    {"crc_check_value", crc_check_value},
    {"valid_commands", valid_commands},
    {"line_endings", line_endings},
    {"crc_errors", crc_errors},
    {"exact_spaces", exact_spaces},
    {"uint64_bounds", uint64_bounds},
    {"percent_bounds", percent_bounds},
    {"id_format", id_format},
    {"fields_and_names", fields_and_names},
    {"non_ascii_bytes", non_ascii_bytes},
    {"fragmentation", fragmentation},
    {"line_length", line_length},
    {"interbyte_gap", interbyte_gap},
};

int main(int argc, char **argv)
{
    const size_t case_count = sizeof(test_cases) / sizeof(test_cases[0]);

    if (argc != 2) {
        fputs("Give one link framing case name.\n", stderr);
        return 2;
    }

    for (size_t i = 0u; i < case_count; ++i) {
        if (strcmp(argv[1], test_cases[i].name) != 0) {
            continue;
        }
        /* Only the old RED placeholder adapter stops here (test-first stage).
         * The default adapter wraps the real parser (T029). */
        if (!link_test_adapter_available()) {
            fputs("T029 link parser adapter missing: intentional RED stage, "
                  "not a passing link test.\n", stderr);
            return 1;
        }
        return test_cases[i].run();
    }

    fputs("Unknown link framing case.\n", stderr);
    return 2;
}
