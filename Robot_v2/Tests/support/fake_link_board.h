#ifndef FAKE_LINK_BOARD_H
#define FAKE_LINK_BOARD_H

/* Fake UART board for PC tests of robot_link_service.c (T033).
 * It implements the functions of robot_link_stm32.h without HAL:
 *   - received bytes come from fake_link_board_receive_text();
 *   - sent frames are kept as text lines the test can read;
 *   - the UART error and RX overflow counters are set by the test. */

#include <stdbool.h>
#include <stdint.h>

#define FAKE_LINK_MAX_SENT 32u
#define FAKE_LINK_LINE_CHARS 260u

/* Empty everything: no received bytes, no sent lines, counters 0. */
void fake_link_board_reset(void);

/* Bytes of this text arrive, all with the same arrival time. */
void fake_link_board_receive_text(const char *text, uint32_t tick_ms);

/* One more RX overflow or UART error, as the board would count them. */
void fake_link_board_add_rx_overflow(void);
void fake_link_board_add_uart_error(void);

/* When true, every send is refused, as with a full TX queue. */
void fake_link_board_refuse_sends(bool refuse);

/* Sent lines, oldest first. Each one is '\0'-terminated and keeps its LF. */
uint32_t fake_link_board_sent_count(void);
const char *fake_link_board_sent(uint32_t index);
void fake_link_board_clear_sent(void);

#endif
