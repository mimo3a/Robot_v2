#ifndef ROBOT_LINK_STM32_H
#define ROBOT_LINK_STM32_H

/* Board part of the bench link on USART2 (PA2 TX, PA3 RX).
 * CubeMX sets up the UART and its interrupt (priority 6). This file only
 * starts receiving and sending with HAL and moves bytes through the queues
 * from robot_link.h.
 *
 * Nothing here starts by itself. Until robot_link_board_start() is called,
 * the UART does not receive and these functions send nothing. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Empty both queues and start receiving one byte at a time.
 * Returns false when HAL refuses to start the reception. */
bool robot_link_board_start(void);

/* Task side: take the oldest received byte and its arrival time (ms).
 * Returns false when no byte is waiting. */
bool robot_link_board_read_byte(uint8_t *byte, uint32_t *tick_ms);

/* Task side: queue one whole frame for sending and start the UART if it is idle.
 * Returns false when the frame was refused (too long or no free room). */
bool robot_link_board_send_frame(const uint8_t *frame, size_t length);

/* Free bytes in the TX queue right now (T038). The UART interrupt only frees
 * room while we look, so the real room is never smaller than this value.
 * Used to send the three telemetry lines all together or not at all. */
size_t robot_link_board_tx_free(void);

/* Make a new random boot ID (32 uppercase hex digits, 128 bits) with the
 * hardware RNG (random number generator). Call once at startup.
 * A new ID on every start makes all frames from before a restart invalid.
 * Returns false when the RNG fails; then out is set to all zeros and the
 * bench link must not be used. Motors and diagnostics are not affected. */
bool robot_link_board_make_boot_id(char out[33]);

/* Counters for the control task: they only go up.
 * A new loss or a UART error means received data may be missing. */
uint32_t robot_link_board_rx_overflows(void);
uint32_t robot_link_board_uart_errors(void);
uint32_t robot_link_board_dropped_frames(void);

#endif
