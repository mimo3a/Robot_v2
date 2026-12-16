#ifndef ROBOT_LINK_H
#define ROBOT_LINK_H

/* Bench link between the MCU (microcontroller) and a bench computer.
 *
 * Wire: USART2, PA2 = TX (transmit), PA3 = RX (receive), 115200 baud,
 * 8 data bits, no parity, 1 stop bit. Frames are text lines.
 * Contract: specs/001-safe-motor-control/contracts/motor-link.md
 *
 * This file holds only portable code: it does not use HAL or registers,
 * so it can be tested on the PC. The board part (HAL calls, interrupt
 * callbacks) is in robot_link_stm32.c.
 *
 * Two byte queues sit between the UART interrupt and the tasks:
 *   - RX queue: the interrupt puts each received byte in, a task takes it out.
 *   - TX queue: a task puts whole frames in, the UART sends the bytes out.
 * Each queue has exactly one writer and one reader. That is why it needs
 * no lock: the writer only changes write_count, the reader only changes
 * read_count.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Sizes from the contract. Both are powers of two (512 = 2^9, 1024 = 2^10).
 * This matters: the counters below run up to 4294967295 and then wrap to 0,
 * and "count % size" stays correct across that wrap only for powers of two. */
#define ROBOT_LINK_RX_BYTES 512u
#define ROBOT_LINK_TX_BYTES 1024u

/* The longest allowed frame on the wire, CR and LF included. */
#define ROBOT_LINK_MAX_WIRE_BYTES 256u

/* The control task handles at most this many normal frames per 10 ms cycle.
 * (Used by the parser and the control task, T029/T030.) */
#define ROBOT_LINK_EVENTS_PER_CYCLE 4u

/* Boot ID and peer ID: 32 uppercase hex digits (128 bits). */
#define ROBOT_LINK_ID_CHARS 32u

/* ------------------------------------------------------------------------
 * RX queue: received bytes, each with its arrival time.
 * The arrival time is needed because a pause of more than 50 ms inside a
 * frame must throw the frame away. The task may read the bytes later, so
 * it cannot use its own clock for that.
 * ------------------------------------------------------------------------ */
typedef struct {
    volatile uint8_t byte[ROBOT_LINK_RX_BYTES];
    volatile uint32_t tick_ms[ROBOT_LINK_RX_BYTES];

    /* How many bytes were ever put in. Only the writer (interrupt) changes it. */
    volatile uint32_t write_count;

    /* How many bytes were ever taken out. Only the reader (task) changes it. */
    volatile uint32_t read_count;

    /* How many bytes were lost because the queue was full.
     * Only the writer changes it. The reader compares it with an older value
     * to see whether new losses happened. */
    volatile uint32_t overflow_count;
} RobotLinkRxQueue;

/* Make the queue empty. Call before the UART starts receiving. */
void robot_link_rx_init(RobotLinkRxQueue *queue);

/* Writer side (UART receive interrupt).
 * Puts one byte with its arrival time into the queue.
 * When the queue is full, the byte is dropped, overflow_count goes up by one,
 * and the function returns false. */
bool robot_link_rx_put(RobotLinkRxQueue *queue, uint8_t byte, uint32_t tick_ms);

/* Reader side (task).
 * Takes the oldest byte out. Returns false when the queue is empty. */
bool robot_link_rx_take(RobotLinkRxQueue *queue, uint8_t *byte, uint32_t *tick_ms);

/* How many bytes are waiting in the queue now. */
uint32_t robot_link_rx_waiting(const RobotLinkRxQueue *queue);

/* ------------------------------------------------------------------------
 * TX queue: bytes waiting to be sent.
 * A task puts in only whole frames. If a frame does not fit completely,
 * nothing of it is stored: a half frame on the wire would only be noise
 * for the bench computer.
 * ------------------------------------------------------------------------ */
typedef struct {
    volatile uint8_t byte[ROBOT_LINK_TX_BYTES];

    /* Only the writer (task) changes it. */
    volatile uint32_t write_count;

    /* Only the reader (UART send side) changes it. */
    volatile uint32_t read_count;

    /* Frames that were refused because there was not enough free room.
     * Only the writer changes it. */
    volatile uint32_t dropped_frames;
} RobotLinkTxQueue;

/* Make the queue empty. */
void robot_link_tx_init(RobotLinkTxQueue *queue);

/* Writer side (task).
 * Stores the whole frame, or nothing. Returns false (and counts a dropped
 * frame) when the frame is empty, longer than ROBOT_LINK_MAX_WIRE_BYTES,
 * or does not fit into the free room. */
bool robot_link_tx_put_frame(RobotLinkTxQueue *queue, const uint8_t *frame, size_t length);

/* Reader side (UART send side).
 * Copies up to max_bytes of the oldest waiting bytes into out and removes
 * them from the queue. Returns how many bytes were copied (0 when empty). */
size_t robot_link_tx_take(RobotLinkTxQueue *queue, uint8_t *out, size_t max_bytes);

/* How many bytes are waiting to be sent. */
uint32_t robot_link_tx_waiting(const RobotLinkTxQueue *queue);

/* How many more bytes fit into the queue now. */
uint32_t robot_link_tx_free(const RobotLinkTxQueue *queue);

/* ------------------------------------------------------------------------
 * Frame parser (T029).
 *
 * A frame is one text line:
 *   body fields separated by one space, '*', CRC as 8 uppercase hex digits,
 *   then LF. A CR may stand right before LF.
 *   Example: V1 HELLO FEDCBA9876543210FEDCBA9876543210*F4A8FE34
 *
 * The parser checks only the format and the CRC (cyclic redundancy check).
 * It does not decide whether a session, open ticket or sequence number is right:
 * only the control task does that (T030). The parser never changes any
 * robot state; it only fills in a frame description.
 * ------------------------------------------------------------------------ */

/* The longest pause between two bytes of one frame. A longer pause throws
 * the partial frame away. */
#define ROBOT_LINK_MAX_GAP_MS 50u

/* Frames the bench computer (the peer) may send to the MCU.
 * There is no TICKET command: movement tickets were removed on 2026-12-16
 * (owner decision). A MOVE needs only the session and a new sequence number. */
typedef enum {
    ROBOT_LINK_HELLO,   /* V1 HELLO <peer_id> */
    ROBOT_LINK_OPEN,    /* V1 OPEN <boot_id> <peer_id> <open_ticket> */
    ROBOT_LINK_MOVE,    /* V1 MOVE <boot_id> <session> <sequence> <left> <right> */
    ROBOT_LINK_STOP     /* V1 STOP <boot_id> <session> <sequence> */
} RobotLinkCommand;

/* One checked frame. Fields that a command does not carry are not changed.
 * received_ms is the time when the last byte (LF) arrived. */
typedef struct {
    RobotLinkCommand command;
    uint32_t received_ms;
    char boot_id[ROBOT_LINK_ID_CHARS + 1u];  /* + 1 for the end '\0' */
    char peer_id[ROBOT_LINK_ID_CHARS + 1u];
    uint64_t session;
    uint64_t sequence;
    uint64_t open_ticket; /* OPEN only */
    int16_t left_percent;
    int16_t right_percent;
} RobotLinkFrame;

/* Parser state: the line received so far. */
typedef struct {
    /* Bytes of the current line, without the final LF. A line may hold at
     * most 255 bytes here, because the LF makes it 256. */
    char line[ROBOT_LINK_MAX_WIRE_BYTES];
    size_t length;

    /* Arrival time of the last byte, for the 50 ms pause rule. */
    uint32_t last_byte_ms;

    /* True after a line got too long: ignore bytes until the next LF. */
    bool skipping_long_line;
} RobotLinkParser;

/* CRC-32/ISO-HDLC over the given bytes (the same CRC as zlib and Ethernet).
 * Check value: "123456789" gives 0xCBF43926. */
uint32_t robot_link_crc32(const void *data, size_t length);

/* Start with an empty line. */
void robot_link_parser_init(RobotLinkParser *parser);

/* Give the parser one received byte and its arrival time.
 * Returns true only when this byte completes a valid frame; then *frame
 * holds it. Returns false otherwise, and *frame is not changed. */
bool robot_link_parse_byte(RobotLinkParser *parser, uint8_t byte, uint32_t now_ms,
                           RobotLinkFrame *frame);

/* Write 4 random 32-bit words as a 32-digit uppercase hex ID, for example
 * the boot ID. out must have room for 33 chars (32 digits and '\0'). */
void robot_link_format_id(const uint32_t words[4], char out[ROBOT_LINK_ID_CHARS + 1u]);

#endif
