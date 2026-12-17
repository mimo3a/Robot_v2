#ifndef FAKE_LINK_BOARD_H
#define FAKE_LINK_BOARD_H

/* Fake UART board for PC tests of robot_link_service.c (T033).
 * It implements the functions of robot_link_stm32.h without HAL:
 *   - received bytes come from fake_link_board_receive_text();
 *   - sent frames are kept as text lines the test can read: the replies
 *     alone (OFFER, OPENED, ACK) and every line in sending order, with the
 *     telemetry lines (V1 STATE, V1 ENC) too (T038);
 *   - the free room of the TX queue can be limited by the test;
 *   - the UART error and RX overflow counters are set by the test. */

#include <stdbool.h>
#include <stdint.h>

#define FAKE_LINK_MAX_SENT 32u
#define FAKE_LINK_MAX_ALL 512u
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

/* Limit the free TX room to this many bytes. Each sent frame uses its
 * length; a frame longer than the room left is refused. Call it again to
 * "drain" the queue. Default after reset: no limit. */
void fake_link_board_set_tx_free(uint32_t bytes);

/* Sent replies (not telemetry), oldest first. Each one is '\0'-terminated
 * and keeps its LF. */
uint32_t fake_link_board_sent_count(void);
const char *fake_link_board_sent(uint32_t index);

/* Every sent line, telemetry included, in sending order. */
uint32_t fake_link_board_all_count(void);
const char *fake_link_board_all(uint32_t index);

/* Bytes of every line sent since reset (not changed by clear_sent). */
uint32_t fake_link_board_sent_bytes(void);

/* Forget the sent lines (both lists). */
void fake_link_board_clear_sent(void);

#endif
