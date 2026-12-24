/* T028/T029: PC tests for the bench link byte queues and the boot ID text
 * (Core/Src/robot_link.c).
 *
 * RX queue: the UART interrupt puts received bytes in, a task takes them out.
 * TX queue: a task puts whole frames in, the UART send side takes bytes out.
 * Sizes from the contract: RX 512 bytes, TX 1024 bytes, frame at most 256 bytes.
 *
 * Every test case is a function that returns 0 when it passes.
 * CTest runs each case by name, for example: link_buffer_tests rx_order
 */
#include "robot_link.h"

#include <stdio.h>
#include <string.h>

/* Stop the test case and print the failed line when a condition is false. */
#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "line %d: %s\n", __LINE__, #condition); \
        return 1; \
    } \
} while (0)

/* The queues are large, so they live here and not on the stack. */
static RobotLinkRxQueue rx;
static RobotLinkTxQueue tx;


/* ------------------------------------------------------------------------
 * RX queue
 * ------------------------------------------------------------------------ */

/* Bytes come out in the same order as they went in, each with its own time. */
static int rx_order(void)
{
    uint8_t byte = 0u;
    uint32_t tick = 0u;

    robot_link_rx_init(&rx);
    CHECK(robot_link_rx_waiting(&rx) == 0u);
    CHECK(!robot_link_rx_take(&rx, &byte, &tick)); /* empty */

    CHECK(robot_link_rx_put(&rx, 'A', 100u));
    CHECK(robot_link_rx_put(&rx, 'B', 105u));
    CHECK(robot_link_rx_put(&rx, 'C', 160u));
    CHECK(robot_link_rx_waiting(&rx) == 3u);

    CHECK(robot_link_rx_take(&rx, &byte, &tick));
    CHECK(byte == 'A');
    CHECK(tick == 100u);

    CHECK(robot_link_rx_take(&rx, &byte, &tick));
    CHECK(byte == 'B');
    CHECK(tick == 105u);

    CHECK(robot_link_rx_take(&rx, &byte, &tick));
    CHECK(byte == 'C');
    CHECK(tick == 160u);

    CHECK(robot_link_rx_waiting(&rx) == 0u);
    CHECK(!robot_link_rx_take(&rx, &byte, &tick));
    CHECK(rx.overflow_count == 0u);
    return 0;
}

/* Exactly 512 bytes fit. Byte 513 is dropped and counted as an overflow.
 * The 512 stored bytes stay correct. */
static int rx_full(void)
{
    uint8_t byte = 0u;
    uint32_t tick = 0u;

    robot_link_rx_init(&rx);

    for (uint32_t i = 0u; i < ROBOT_LINK_RX_BYTES; ++i) {
        CHECK(robot_link_rx_put(&rx, (uint8_t)i, i));
    }
    CHECK(robot_link_rx_waiting(&rx) == ROBOT_LINK_RX_BYTES);
    CHECK(rx.overflow_count == 0u);

    /* The queue is full now. */
    CHECK(!robot_link_rx_put(&rx, 0xEEu, 9999u));
    CHECK(!robot_link_rx_put(&rx, 0xEEu, 9999u));
    CHECK(rx.overflow_count == 2u);
    CHECK(robot_link_rx_waiting(&rx) == ROBOT_LINK_RX_BYTES);

    /* All stored bytes come out unchanged; the dropped ones never appear. */
    for (uint32_t i = 0u; i < ROBOT_LINK_RX_BYTES; ++i) {
        CHECK(robot_link_rx_take(&rx, &byte, &tick));
        CHECK(byte == (uint8_t)i);
        CHECK(tick == i);
    }
    CHECK(!robot_link_rx_take(&rx, &byte, &tick));

    /* After reading, there is room again. */
    CHECK(robot_link_rx_put(&rx, 'Z', 1u));
    CHECK(robot_link_rx_waiting(&rx) == 1u);
    return 0;
}

/* Many bytes pass through, so the write position goes round the
 * 512-byte buffer many times. Order and values stay correct. */
static int rx_goes_round(void)
{
    uint8_t byte = 0u;
    uint32_t tick = 0u;

    robot_link_rx_init(&rx);

    for (uint32_t i = 0u; i < 5000u; ++i) {
        CHECK(robot_link_rx_put(&rx, (uint8_t)(i * 7u), i));
        CHECK(robot_link_rx_take(&rx, &byte, &tick));
        CHECK(byte == (uint8_t)(i * 7u));
        CHECK(tick == i);
    }
    CHECK(robot_link_rx_waiting(&rx) == 0u);
    CHECK(rx.overflow_count == 0u);
    return 0;
}

/* The counters are 32 bits and wrap from 4294967295 to 0 after a very long
 * time. The queue must still work across that wrap. We start the counters
 * just below the wrap to test it without waiting years. */
static int rx_counter_wrap(void)
{
    uint8_t byte = 0u;
    uint32_t tick = 0u;

    robot_link_rx_init(&rx);
    rx.write_count = UINT32_MAX - 2u;
    rx.read_count = UINT32_MAX - 2u;

    for (uint32_t i = 0u; i < 10u; ++i) {
        CHECK(robot_link_rx_put(&rx, (uint8_t)('a' + i), i));
    }
    CHECK(robot_link_rx_waiting(&rx) == 10u);

    for (uint32_t i = 0u; i < 10u; ++i) {
        CHECK(robot_link_rx_take(&rx, &byte, &tick));
        CHECK(byte == (uint8_t)('a' + i));
        CHECK(tick == i);
    }
    CHECK(robot_link_rx_waiting(&rx) == 0u);
    return 0;
}


/* ------------------------------------------------------------------------
 * TX queue
 * ------------------------------------------------------------------------ */

/* A frame goes in whole and comes out in the same order, in pieces of any size. */
static int tx_frame_in_order(void)
{
    const char *frame = "V1 ERR CRC*12345678\n";
    const size_t length = strlen(frame);
    uint8_t out[64];
    size_t got = 0u;

    robot_link_tx_init(&tx);
    CHECK(robot_link_tx_free(&tx) == ROBOT_LINK_TX_BYTES);

    CHECK(robot_link_tx_put_frame(&tx, (const uint8_t *)frame, length));
    CHECK(robot_link_tx_waiting(&tx) == length);

    /* Take 5 bytes, then the rest. */
    got = robot_link_tx_take(&tx, out, 5u);
    CHECK(got == 5u);
    got = got + robot_link_tx_take(&tx, out + 5, sizeof(out) - 5u);
    CHECK(got == length);
    CHECK(memcmp(out, frame, length) == 0);

    /* Empty now. */
    CHECK(robot_link_tx_take(&tx, out, sizeof(out)) == 0u);
    CHECK(robot_link_tx_free(&tx) == ROBOT_LINK_TX_BYTES);
    return 0;
}

/* A frame that does not fit completely is refused as a whole.
 * Nothing of it is stored, and it is counted as dropped. */
static int tx_all_or_nothing(void)
{
    uint8_t frame[ROBOT_LINK_MAX_WIRE_BYTES];
    uint8_t out[ROBOT_LINK_TX_BYTES];

    robot_link_tx_init(&tx);
    memset(frame, 'F', sizeof(frame));

    /* Four frames of 256 bytes fill the 1024-byte queue exactly. */
    for (int i = 0; i < 4; ++i) {
        CHECK(robot_link_tx_put_frame(&tx, frame, sizeof(frame)));
    }
    CHECK(robot_link_tx_free(&tx) == 0u);

    /* Even a 1-byte frame does not fit now. */
    CHECK(!robot_link_tx_put_frame(&tx, frame, 1u));
    CHECK(tx.dropped_frames == 1u);
    CHECK(robot_link_tx_waiting(&tx) == ROBOT_LINK_TX_BYTES);

    /* Send 100 bytes. Now 100 bytes are free: a 101-byte frame is refused,
     * a 100-byte frame fits exactly. */
    CHECK(robot_link_tx_take(&tx, out, 100u) == 100u);
    CHECK(robot_link_tx_free(&tx) == 100u);
    CHECK(!robot_link_tx_put_frame(&tx, frame, 101u));
    CHECK(tx.dropped_frames == 2u);
    CHECK(robot_link_tx_free(&tx) == 100u); /* nothing was stored */
    CHECK(robot_link_tx_put_frame(&tx, frame, 100u));
    CHECK(robot_link_tx_free(&tx) == 0u);
    return 0;
}

/* Frames the contract does not allow: empty, or longer than 256 bytes. */
static int tx_bad_length(void)
{
    uint8_t frame[ROBOT_LINK_MAX_WIRE_BYTES + 1u];

    robot_link_tx_init(&tx);
    memset(frame, 'F', sizeof(frame));

    CHECK(!robot_link_tx_put_frame(&tx, frame, 0u));
    CHECK(!robot_link_tx_put_frame(&tx, frame, ROBOT_LINK_MAX_WIRE_BYTES + 1u));
    CHECK(tx.dropped_frames == 2u);
    CHECK(robot_link_tx_waiting(&tx) == 0u);

    /* Exactly 256 bytes is allowed. */
    CHECK(robot_link_tx_put_frame(&tx, frame, ROBOT_LINK_MAX_WIRE_BYTES));
    CHECK(robot_link_tx_waiting(&tx) == ROBOT_LINK_MAX_WIRE_BYTES);
    return 0;
}

/* Many frames pass through, so the positions go round the 1024-byte buffer
 * many times, also with a frame split across the end of the buffer. */
static int tx_goes_round(void)
{
    uint8_t frame[100];
    uint8_t out[100];

    robot_link_tx_init(&tx);

    for (uint32_t round = 0u; round < 100u; ++round) {
        /* Each frame has different content, so a mix-up would show. */
        for (size_t i = 0u; i < sizeof(frame); ++i) {
            frame[i] = (uint8_t)(round + i);
        }
        CHECK(robot_link_tx_put_frame(&tx, frame, sizeof(frame)));
        CHECK(robot_link_tx_take(&tx, out, sizeof(out)) == sizeof(out));
        CHECK(memcmp(out, frame, sizeof(frame)) == 0);
    }
    CHECK(robot_link_tx_waiting(&tx) == 0u);
    CHECK(tx.dropped_frames == 0u);
    return 0;
}


/* ------------------------------------------------------------------------
 * Boot ID text
 * ------------------------------------------------------------------------ */

/* Four 32-bit words become 32 uppercase hex digits, highest digit first. */
static int boot_id_text(void)
{
    const uint32_t words[4] = {0x01234567u, 0x89ABCDEFu, 0x00000000u, 0xFFFFFFFFu};
    char text[ROBOT_LINK_ID_CHARS + 1u];

    memset(text, '?', sizeof(text));
    robot_link_format_id(words, text);

    CHECK(strcmp(text, "0123456789ABCDEF00000000FFFFFFFF") == 0);
    CHECK(strlen(text) == ROBOT_LINK_ID_CHARS);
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
    {"rx_order", rx_order},
    {"rx_full", rx_full},
    {"rx_goes_round", rx_goes_round},
    {"rx_counter_wrap", rx_counter_wrap},
    {"tx_frame_in_order", tx_frame_in_order},
    {"tx_all_or_nothing", tx_all_or_nothing},
    {"tx_bad_length", tx_bad_length},
    {"tx_goes_round", tx_goes_round},
    {"boot_id_text", boot_id_text},
};

int main(int argc, char **argv)
{
    const size_t case_count = sizeof(test_cases) / sizeof(test_cases[0]);

    if (argc != 2) {
        fputs("Give one link buffer case name.\n", stderr);
        return 2;
    }

    for (size_t i = 0u; i < case_count; ++i) {
        if (strcmp(argv[1], test_cases[i].name) == 0) {
            return test_cases[i].run();
        }
    }

    fputs("Unknown link buffer case.\n", stderr);
    return 2;
}
