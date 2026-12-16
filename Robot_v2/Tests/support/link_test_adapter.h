#ifndef LINK_TEST_ADAPTER_H
#define LINK_TEST_ADAPTER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Test observation boundary for the bench link parser (T027).
 * This is not the production API. T028/T029 add Core/Inc/robot_link.h and
 * Core/Src/robot_link.c; a new support/link_test_adapter.c then wraps them.
 * Until then support/link_test_adapter_missing.c keeps the tests RED.
 *
 * The parser reads one byte at a time from the UART (universal asynchronous
 * receiver-transmitter). It only checks the frame format and the CRC (cyclic
 * redundancy check). It does not check sessions, open tickets or sequence numbers:
 * the control task does that later (T030).
 */

#define LINK_TEST_ID_CHARS 32u
#define LINK_TEST_MAX_WIRE_BYTES 256u
#define LINK_TEST_MAX_GAP_MS 50u

/* Frames that the peer (bench computer) may send to the MCU. */
typedef enum {
    LINK_TEST_HELLO,
    LINK_TEST_OPEN,
    LINK_TEST_MOVE,
    LINK_TEST_STOP
} LinkTestCommand;

/* One checked frame. Fields that a command does not carry are left as they are.
 * received_ms is the time when the last byte (LF) of the frame arrived. */
typedef struct {
    LinkTestCommand command;
    uint32_t received_ms;
    char boot_id[LINK_TEST_ID_CHARS + 1u];
    char peer_id[LINK_TEST_ID_CHARS + 1u];
    uint64_t session;
    uint64_t sequence;
    uint64_t open_ticket; /* OPEN only */
    int16_t left_percent;
    int16_t right_percent;
} LinkTestFrame;

/* Room for the real parser state. The real adapter checks that it fits. */
typedef struct {
    uint64_t storage[96];
} LinkTestParser;

bool link_test_adapter_available(void);

/* CRC-32/ISO-HDLC over the given bytes. */
uint32_t link_test_crc32(const void *data, size_t length);

/* Start a parser with an empty line. */
void link_test_parser_init(LinkTestParser *parser);

/* Give the parser one received byte and its arrival time in milliseconds.
 * Returns true only when this byte completes a valid frame; then *frame holds it.
 * Returns false otherwise and must not change *frame. */
bool link_test_receive_byte(LinkTestParser *parser, uint8_t byte, uint32_t now_ms,
                            LinkTestFrame *frame);

#endif
