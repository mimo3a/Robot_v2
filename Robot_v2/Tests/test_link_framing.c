/* T027: host tests for the bench link frame format (contracts/motor-link.md).
 *
 * A frame is one text line: body fields separated by one space, then '*',
 * then eight uppercase hex digits of the CRC (cyclic redundancy check), then
 * LF (line feed). An optional CR (carriage return) may stand right before LF.
 * These tests only check the format. Sessions, tickets and sequence numbers
 * are checked by the control task and have their own tests (T031).
 * No hardware RNG (random number generator) is needed here.
 */
#include "link_test_adapter.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

#define CHECK(c) do { if (!(c)) { \
    fprintf(stderr, "line %d: %s\n", __LINE__, #c); return 1; \
} } while (0)

#define BOOT "0123456789ABCDEF0123456789ABCDEF"
#define PEER "FEDCBA9876543210FEDCBA9876543210"
#define UINT64_MAX_TEXT "18446744073709551615"
#define UINT64_OVER_TEXT "18446744073709551616"

/* Room for an overlength line in tests. */
#define WIRE_ROOM (2u * LINK_TEST_MAX_WIRE_BYTES)

/* Build a wire frame: body + '*' + CRC + ending ("\n" or "\r\n"). */
static void encode(char *wire, size_t room, const char *body, const char *ending)
{
    (void)snprintf(wire, room, "%s*%08" PRIX32 "%s", body,
                   link_test_crc32(body, strlen(body)), ending);
}

/* Feed text bytes, all with the same arrival time.
 * Returns how many valid frames were completed. */
static unsigned feed(LinkTestParser *parser, const char *text, uint32_t now_ms,
                     LinkTestFrame *frame)
{
    unsigned frames = 0u;
    for (; *text != '\0'; ++text) {
        if (link_test_receive_byte(parser, (uint8_t)*text, now_ms, frame)) {
            ++frames;
        }
    }
    return frames;
}

/* Fill a frame with marker bytes. A rejected frame must leave it unchanged.
 * memset fills every byte, so the byte compare below is exact. */
static void set_marker(LinkTestFrame *frame)
{
    memset(frame, 0x5A, sizeof(*frame));
}

static bool unchanged(const LinkTestFrame *frame)
{
    LinkTestFrame marker;
    set_marker(&marker);
    return memcmp(frame, &marker, sizeof(marker)) == 0;
}

/* Encode one body with a correct CRC and check that it is rejected.
 * After the bad line, a good HELLO must still be accepted: one bad frame
 * must not break the parser for the next one. */
static int rejects_body(const char *body)
{
    LinkTestParser parser;
    LinkTestFrame frame;
    char wire[WIRE_ROOM];

    set_marker(&frame);

    link_test_parser_init(&parser);
    encode(wire, sizeof(wire), body, "\n");
    if (feed(&parser, wire, 100u, &frame) != 0u || !unchanged(&frame)) {
        fprintf(stderr, "accepted invalid body: %s\n", body);
        return 1;
    }
    encode(wire, sizeof(wire), "V1 HELLO " PEER, "\n");
    if (feed(&parser, wire, 101u, &frame) != 1u || frame.command != LINK_TEST_HELLO) {
        fprintf(stderr, "no recovery after body: %s\n", body);
        return 1;
    }
    return 0;
}

/* Encode one body and return the decoded frame, or fail. */
static int accepts_body(const char *body, LinkTestFrame *frame)
{
    LinkTestParser parser;
    char wire[WIRE_ROOM];

    link_test_parser_init(&parser);
    set_marker(frame);
    encode(wire, sizeof(wire), body, "\n");
    if (feed(&parser, wire, 100u, frame) != 1u) {
        fprintf(stderr, "rejected valid body: %s\n", body);
        return 1;
    }
    return 0;
}

/* CRC-32/ISO-HDLC check value from the contract, plus two literal frames
 * whose CRC was computed outside this project (Python zlib.crc32). */
static int crc_check_value(void)
{
    LinkTestParser parser;
    LinkTestFrame frame;

    set_marker(&frame);

    CHECK(link_test_crc32("123456789", 9u) == UINT32_C(0xCBF43926));
    CHECK(link_test_crc32("", 0u) == UINT32_C(0x00000000));

    link_test_parser_init(&parser);
    CHECK(feed(&parser, "V1 HELLO " PEER "*F4A8FE34\n", 5u, &frame) == 1u);
    CHECK(frame.command == LINK_TEST_HELLO);
    CHECK(feed(&parser, "V1 MOVE " BOOT " 7 3 42 -100 55*1866172F\r\n", 6u, &frame) == 1u);
    CHECK(frame.command == LINK_TEST_MOVE);
    return 0;
}

/* Every peer command with all its fields. */
static int valid_commands(void)
{
    LinkTestFrame frame;

    CHECK(accepts_body("V1 HELLO " PEER, &frame) == 0);
    CHECK(frame.command == LINK_TEST_HELLO && strcmp(frame.peer_id, PEER) == 0);
    CHECK(frame.received_ms == 100u);

    CHECK(accepts_body("V1 OPEN " BOOT " " PEER " 77", &frame) == 0);
    CHECK(frame.command == LINK_TEST_OPEN);
    CHECK(strcmp(frame.boot_id, BOOT) == 0 && strcmp(frame.peer_id, PEER) == 0);
    CHECK(frame.ticket == 77u);

    CHECK(accepts_body("V1 TICKET " BOOT " 5", &frame) == 0);
    CHECK(frame.command == LINK_TEST_TICKET);
    CHECK(strcmp(frame.boot_id, BOOT) == 0 && frame.session == 5u);

    CHECK(accepts_body("V1 MOVE " BOOT " 5 9 12 -100 100", &frame) == 0);
    CHECK(frame.command == LINK_TEST_MOVE && strcmp(frame.boot_id, BOOT) == 0);
    CHECK(frame.session == 5u && frame.sequence == 9u && frame.ticket == 12u);
    CHECK(frame.left_percent == -100 && frame.right_percent == 100);

    CHECK(accepts_body("V1 STOP " BOOT " 5 10", &frame) == 0);
    CHECK(frame.command == LINK_TEST_STOP && strcmp(frame.boot_id, BOOT) == 0);
    CHECK(frame.session == 5u && frame.sequence == 10u);
    return 0;
}

/* LF ends a frame. CR is allowed only right before LF. */
static int line_endings(void)
{
    LinkTestParser parser;
    LinkTestFrame frame;
    char wire[WIRE_ROOM];

    set_marker(&frame);

    const char *body = "V1 HELLO " PEER;

    link_test_parser_init(&parser);
    encode(wire, sizeof(wire), body, "\n");
    CHECK(feed(&parser, wire, 1u, &frame) == 1u);
    encode(wire, sizeof(wire), body, "\r\n");
    CHECK(feed(&parser, wire, 2u, &frame) == 1u);

    /* Bad endings: two CRs, CR alone (no LF yet), CR in the middle of the line. */
    set_marker(&frame);
    encode(wire, sizeof(wire), body, "\r\r\n");
    CHECK(feed(&parser, wire, 3u, &frame) == 0u && unchanged(&frame));
    encode(wire, sizeof(wire), body, "\r");
    CHECK(feed(&parser, wire, 4u, &frame) == 0u && unchanged(&frame));
    CHECK(feed(&parser, "\n", 4u, &frame) == 1u); /* The LF now completes that frame. */

    set_marker(&frame);
    encode(wire, sizeof(wire), "V1 HELLO \r" PEER, "\n"); /* CRC matches, CR inside. */
    CHECK(feed(&parser, wire, 5u, &frame) == 0u && unchanged(&frame));
    return 0;
}

/* Wrong, missing or badly written CRC. */
static int crc_errors(void)
{
    LinkTestParser parser;
    LinkTestFrame frame;
    char wire[WIRE_ROOM];
    char text[WIRE_ROOM];
    size_t star;

    set_marker(&frame);

    link_test_parser_init(&parser);
    encode(wire, sizeof(wire), "V1 HELLO " PEER, "\n");
    star = (size_t)(strchr(wire, '*') - wire);

    /* One changed body byte: the CRC no longer matches. */
    (void)snprintf(text, sizeof(text), "%s", wire);
    text[9] = (text[9] == 'F') ? 'E' : 'F';
    CHECK(feed(&parser, text, 1u, &frame) == 0u && unchanged(&frame));

    /* One changed CRC digit. */
    (void)snprintf(text, sizeof(text), "%s", wire);
    text[star + 1u] = (text[star + 1u] == '0') ? '1' : '0';
    CHECK(feed(&parser, text, 2u, &frame) == 0u && unchanged(&frame));

    /* CRC must be uppercase hex: the same value in lowercase is rejected,
     * unless it contains no letters at all. */
    (void)snprintf(text, sizeof(text), "%s", wire);
    for (size_t i = star + 1u; i < star + 9u; ++i) {
        if (text[i] >= 'A' && text[i] <= 'F') {
            text[i] = (char)(text[i] - 'A' + 'a');
        }
    }
    if (strcmp(text, wire) != 0) {
        CHECK(feed(&parser, text, 3u, &frame) == 0u && unchanged(&frame));
    }

    /* Seven or nine CRC digits, missing '*', no CRC at all. */
    (void)snprintf(text, sizeof(text), "%.*s\n", (int)(star + 8u), wire);
    CHECK(feed(&parser, text, 4u, &frame) == 0u && unchanged(&frame));
    (void)snprintf(text, sizeof(text), "%.*s0\n", (int)(star + 9u), wire);
    CHECK(feed(&parser, text, 5u, &frame) == 0u && unchanged(&frame));
    (void)snprintf(text, sizeof(text), "%.*s%s", (int)star, wire, wire + star + 1u);
    CHECK(feed(&parser, text, 6u, &frame) == 0u && unchanged(&frame));
    CHECK(feed(&parser, "V1 HELLO " PEER "\n", 7u, &frame) == 0u && unchanged(&frame));

    /* The good frame still works after all of that. */
    CHECK(feed(&parser, wire, 8u, &frame) == 1u);
    return 0;
}

/* Exactly one ASCII space between fields; no space at the start or the end. */
static int exact_spaces(void)
{
    CHECK(rejects_body("V1  HELLO " PEER) == 0);
    CHECK(rejects_body(" V1 HELLO " PEER) == 0);
    CHECK(rejects_body("V1 HELLO " PEER " ") == 0);
    CHECK(rejects_body("V1\tHELLO " PEER) == 0);
    CHECK(rejects_body("V1 TICKET " BOOT "  5") == 0);
    CHECK(rejects_body("V1 MOVE " BOOT " 5 9 12 -100  100") == 0);
    return 0;
}

/* uint64 fields: 0 .. 18446744073709551615. A larger value makes the whole
 * frame invalid; it is never cut down or wrapped. */
static int uint64_bounds(void)
{
    LinkTestFrame frame;

    CHECK(accepts_body("V1 TICKET " BOOT " " UINT64_MAX_TEXT, &frame) == 0);
    CHECK(frame.session == UINT64_MAX);
    CHECK(accepts_body("V1 STOP " BOOT " 0 " UINT64_MAX_TEXT, &frame) == 0);
    CHECK(frame.session == 0u && frame.sequence == UINT64_MAX);
    CHECK(accepts_body("V1 OPEN " BOOT " " PEER " " UINT64_MAX_TEXT, &frame) == 0);
    CHECK(frame.ticket == UINT64_MAX);

    CHECK(rejects_body("V1 TICKET " BOOT " " UINT64_OVER_TEXT) == 0);
    CHECK(rejects_body("V1 TICKET " BOOT " 99999999999999999999") == 0);
    CHECK(rejects_body("V1 TICKET " BOOT " 100000000000000000000") == 0);
    CHECK(rejects_body("V1 STOP " BOOT " 5 " UINT64_OVER_TEXT) == 0);
    CHECK(rejects_body("V1 MOVE " BOOT " 5 9 " UINT64_OVER_TEXT " 0 0") == 0);
    CHECK(rejects_body("V1 OPEN " BOOT " " PEER " " UINT64_OVER_TEXT) == 0);

    /* No signs and no other characters in unsigned fields. */
    CHECK(rejects_body("V1 TICKET " BOOT " -1") == 0);
    CHECK(rejects_body("V1 TICKET " BOOT " +1") == 0);
    CHECK(rejects_body("V1 TICKET " BOOT " 1A") == 0);
    CHECK(rejects_body("V1 TICKET " BOOT " 0x10") == 0);
    return 0;
}

/* Wheel percent: canonical signed decimal -100 .. 100. */
static int percent_bounds(void)
{
    static const struct {
        const char *text;
        int16_t value;
    } good[] = {
        {"-100", -100}, {"-99", -99}, {"-1", -1}, {"0", 0}, {"1", 1}, {"99", 99}, {"100", 100}
    };
    static const char *const bad[] = {
        "101", "-101", "1000", "+1", "+0", "-0", "01", "00", "-01", "1.0", "1e2", "--1", "-", ""
    };
    char body[WIRE_ROOM];
    LinkTestFrame frame;

    for (size_t i = 0u; i < sizeof(good) / sizeof(good[0]); ++i) {
        (void)snprintf(body, sizeof(body), "V1 MOVE " BOOT " 5 9 12 %s 0", good[i].text);
        CHECK(accepts_body(body, &frame) == 0);
        CHECK(frame.left_percent == good[i].value && frame.right_percent == 0);
        (void)snprintf(body, sizeof(body), "V1 MOVE " BOOT " 5 9 12 0 %s", good[i].text);
        CHECK(accepts_body(body, &frame) == 0);
        CHECK(frame.left_percent == 0 && frame.right_percent == good[i].value);
    }
    for (size_t i = 0u; i < sizeof(bad) / sizeof(bad[0]); ++i) {
        (void)snprintf(body, sizeof(body), "V1 MOVE " BOOT " 5 9 12 %s 0", bad[i]);
        CHECK(rejects_body(body) == 0);
        (void)snprintf(body, sizeof(body), "V1 MOVE " BOOT " 5 9 12 0 %s", bad[i]);
        CHECK(rejects_body(body) == 0);
    }
    return 0;
}

/* Boot and peer IDs: exactly 32 uppercase hex digits. */
static int id_format(void)
{
    static const char *const bad[] = {
        "0123456789abcdef0123456789abcdef",   /* lowercase */
        "0123456789ABCDEF0123456789ABCDE",    /* 31 digits */
        "0123456789ABCDEF0123456789ABCDEF0",  /* 33 digits */
        "0123456789ABCDEF0123456789ABCDEG",   /* G is not hex */
        "0123456789ABCDEF-123456789ABCDEF",   /* sign inside */
        ""
    };
    char body[WIRE_ROOM];

    for (size_t i = 0u; i < sizeof(bad) / sizeof(bad[0]); ++i) {
        (void)snprintf(body, sizeof(body), "V1 HELLO %s", bad[i]);
        CHECK(rejects_body(body) == 0);
        (void)snprintf(body, sizeof(body), "V1 TICKET %s 5", bad[i]);
        CHECK(rejects_body(body) == 0);
        (void)snprintf(body, sizeof(body), "V1 OPEN " BOOT " %s 7", bad[i]);
        CHECK(rejects_body(body) == 0);
    }
    return 0;
}

/* Version, command name and number of fields must match exactly. */
static int fields_and_names(void)
{
    CHECK(rejects_body("V2 HELLO " PEER) == 0);
    CHECK(rejects_body("v1 HELLO " PEER) == 0);
    CHECK(rejects_body("V1 hello " PEER) == 0);
    CHECK(rejects_body("V1 JUMP " PEER) == 0);
    CHECK(rejects_body("HELLO " PEER) == 0);
    /* Frames that only the MCU sends are not valid input. */
    CHECK(rejects_body("V1 ACK " BOOT " 5 9 DRIVE") == 0);
    CHECK(rejects_body("V1 GRANT " BOOT " 5 12") == 0);
    /* One field missing or one field too many. */
    CHECK(rejects_body("V1 HELLO") == 0);
    CHECK(rejects_body("V1 HELLO " PEER " 1") == 0);
    CHECK(rejects_body("V1 OPEN " BOOT " " PEER) == 0);
    CHECK(rejects_body("V1 OPEN " BOOT " " PEER " 7 8") == 0);
    CHECK(rejects_body("V1 TICKET " BOOT) == 0);
    CHECK(rejects_body("V1 TICKET " BOOT " 5 6") == 0);
    CHECK(rejects_body("V1 MOVE " BOOT " 5 9 12 0") == 0);
    CHECK(rejects_body("V1 MOVE " BOOT " 5 9 12 0 0 0") == 0);
    CHECK(rejects_body("V1 STOP " BOOT " 5") == 0);
    CHECK(rejects_body("V1 STOP " BOOT " 5 10 11") == 0);
    /* Empty line and a line with only the CRC. */
    CHECK(rejects_body("") == 0);
    return 0;
}

/* Bytes that are not printable ASCII make the frame invalid, even when the
 * CRC matches. The bad byte replaces one digit of the peer ID. */
static int non_ascii_bytes(void)
{
    static const uint8_t bad_bytes[] = {0x00u, 0x01u, 0x7Fu, 0x80u, 0xFFu};
    static const char good_body[] = "V1 HELLO " PEER;
    const size_t body_length = sizeof(good_body) - 1u;
    LinkTestParser parser;
    LinkTestFrame frame;
    char wire[WIRE_ROOM];
    char crc_text[16];
    uint8_t body[sizeof(good_body)];

    set_marker(&frame);
    link_test_parser_init(&parser);
    for (size_t i = 0u; i < sizeof(bad_bytes); ++i) {
        memcpy(body, good_body, body_length);
        body[12] = bad_bytes[i];
        (void)snprintf(crc_text, sizeof(crc_text), "*%08" PRIX32 "\n",
                       link_test_crc32(body, body_length));
        for (size_t k = 0u; k < body_length; ++k) {
            CHECK(!link_test_receive_byte(&parser, body[k], 1u, &frame));
        }
        CHECK(feed(&parser, crc_text, 1u, &frame) == 0u && unchanged(&frame));
    }
    encode(wire, sizeof(wire), good_body, "\n");
    CHECK(feed(&parser, wire, 2u, &frame) == 1u);
    return 0;
}

/* A frame may arrive in pieces, and several frames may arrive together.
 * received_ms is the arrival time of the final LF. */
static int fragmentation(void)
{
    LinkTestParser parser;
    LinkTestFrame frame;
    char first[WIRE_ROOM];
    char second[WIRE_ROOM];
    char both[2u * WIRE_ROOM];
    size_t length;
    uint32_t now = 1000u;

    set_marker(&frame);

    link_test_parser_init(&parser);
    encode(first, sizeof(first), "V1 MOVE " BOOT " 5 9 12 -40 40", "\r\n");
    length = strlen(first);

    /* Byte by byte, 3 ms apart (well below the 50 ms gap limit). */
    for (size_t i = 0u; i + 1u < length; ++i) {
        CHECK(!link_test_receive_byte(&parser, (uint8_t)first[i], now, &frame));
        CHECK(unchanged(&frame));
        now += 3u;
    }
    CHECK(link_test_receive_byte(&parser, (uint8_t)first[length - 1u], now, &frame));
    CHECK(frame.command == LINK_TEST_MOVE && frame.received_ms == now);
    CHECK(frame.left_percent == -40 && frame.right_percent == 40);

    /* Two frames back to back in one chunk: each is reported at its own LF. */
    encode(second, sizeof(second), "V1 STOP " BOOT " 5 10", "\n");
    (void)snprintf(both, sizeof(both), "%s%s", first, second);
    set_marker(&frame);
    for (size_t i = 0u; both[i] != '\0'; ++i) {
        const bool done = link_test_receive_byte(&parser, (uint8_t)both[i], 2000u, &frame);
        CHECK(done == (i == length - 1u || both[i + 1u] == '\0'));
        if (i == length - 1u) {
            CHECK(frame.command == LINK_TEST_MOVE);
        }
    }
    CHECK(frame.command == LINK_TEST_STOP && frame.sequence == 10u);
    return 0;
}

/* A line longer than 256 bytes (CR and LF included) is thrown away up to and
 * including its LF. The next line is read normally. */
static int line_length(void)
{
    LinkTestParser parser;
    LinkTestFrame frame;
    char wire[WIRE_ROOM];
    char line[2u * WIRE_ROOM];

    set_marker(&frame);

    link_test_parser_init(&parser);

    /* 300 junk bytes and LF, then a valid frame. */
    memset(line, 'X', 300u);
    line[300] = '\n';
    line[301] = '\0';
    CHECK(feed(&parser, line, 1u, &frame) == 0u && unchanged(&frame));
    encode(wire, sizeof(wire), "V1 HELLO " PEER, "\n");
    CHECK(feed(&parser, wire, 2u, &frame) == 1u);

    /* An overlength line whose end is a complete valid frame is still thrown
     * away: the parser must not restart in the middle of a line. Try many junk
     * lengths so that any restart point would be hit. */
    for (size_t junk = 206u; junk <= 300u; ++junk) {
        set_marker(&frame);
        memset(line, 'X', junk);
        (void)snprintf(line + junk, sizeof(line) - junk, "%s", wire);
        CHECK(strlen(line) > LINK_TEST_MAX_WIRE_BYTES);
        CHECK(feed(&parser, line, 3u, &frame) == 0u && unchanged(&frame));
    }
    CHECK(feed(&parser, wire, 4u, &frame) == 1u);
    return 0;
}

/* More than 50 ms between two bytes of one frame throws the partial frame away.
 * Exactly 50 ms is still allowed. The millisecond counter may wrap. */
static int interbyte_gap(void)
{
    LinkTestParser parser;
    LinkTestFrame frame;
    char wire[WIRE_ROOM];
    const uint32_t start = UINT32_MAX - 20u; /* The clock wraps during the frame. */

    set_marker(&frame);

    link_test_parser_init(&parser);
    encode(wire, sizeof(wire), "V1 HELLO " PEER, "\n");

    /* Gap of exactly 50 ms after the first byte, across the clock wrap: kept. */
    CHECK(!link_test_receive_byte(&parser, (uint8_t)wire[0], start, &frame));
    CHECK(feed(&parser, wire + 1, start + 50u, &frame) == 1u);
    CHECK(frame.received_ms == start + 50u);

    /* Gap of 51 ms: the first byte is dropped, so the rest is not a valid frame. */
    set_marker(&frame);
    CHECK(!link_test_receive_byte(&parser, (uint8_t)wire[0], start, &frame));
    CHECK(feed(&parser, wire + 1, start + 51u, &frame) == 0u && unchanged(&frame));

    /* A gap in the middle of a frame works the same way. */
    CHECK(feed(&parser, "V1 HEL", 200u, &frame) == 0u);
    CHECK(feed(&parser, wire + 6, 251u, &frame) == 0u && unchanged(&frame));

    /* A long quiet time before a new frame is normal. */
    CHECK(feed(&parser, wire, 60000u, &frame) == 1u);
    return 0;
}

int main(int argc, char **argv)
{
    static const struct {
        const char *name;
        int (*run)(void);
    } cases[] = {
        {"crc_check_value", crc_check_value}, {"valid_commands", valid_commands},
        {"line_endings", line_endings}, {"crc_errors", crc_errors},
        {"exact_spaces", exact_spaces}, {"uint64_bounds", uint64_bounds},
        {"percent_bounds", percent_bounds}, {"id_format", id_format},
        {"fields_and_names", fields_and_names}, {"non_ascii_bytes", non_ascii_bytes},
        {"fragmentation", fragmentation}, {"line_length", line_length},
        {"interbyte_gap", interbyte_gap}
    };
    if (argc != 2) {
        fputs("Specify a link framing case name.\n", stderr);
        return 2;
    }
    for (size_t i = 0u; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        if (strcmp(argv[1], cases[i].name) == 0) {
            if (!link_test_adapter_available()) {
                fputs("T029 link parser adapter missing: intentional RED stage, "
                      "not a passing link test.\n", stderr);
                return 1;
            }
            return cases[i].run();
        }
    }
    fputs("Unknown link framing case.\n", stderr);
    return 2;
}
