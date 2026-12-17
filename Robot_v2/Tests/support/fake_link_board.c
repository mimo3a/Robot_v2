#include "fake_link_board.h"

#include "robot_link_stm32.h"

#include <string.h>

/* Received bytes waiting for the service, with their arrival times. */
#define FAKE_RX_BYTES 2048u

static uint8_t rx_byte[FAKE_RX_BYTES];
static uint32_t rx_tick[FAKE_RX_BYTES];
static uint32_t rx_written;
static uint32_t rx_read;

static char sent[FAKE_LINK_MAX_SENT][FAKE_LINK_LINE_CHARS];
static uint32_t sent_count;
static char all[FAKE_LINK_MAX_ALL][FAKE_LINK_LINE_CHARS];
static uint32_t all_count;
static uint32_t sent_bytes;
static bool tx_limited;
static uint32_t tx_free;
static bool refuse_sends;
static uint32_t dropped_frames;

static uint32_t rx_overflows;
static uint32_t uart_errors;

void fake_link_board_reset(void)
{
    rx_written = 0u;
    rx_read = 0u;
    sent_count = 0u;
    all_count = 0u;
    sent_bytes = 0u;
    tx_limited = false;
    tx_free = 0u;
    refuse_sends = false;
    dropped_frames = 0u;
    rx_overflows = 0u;
    uart_errors = 0u;
}

void fake_link_board_receive_text(const char *text, uint32_t tick_ms)
{
    size_t length = strlen(text);

    /* All earlier bytes were read: start again at the front of the buffer,
     * so a long simulator run never fills it up. */
    if (rx_read == rx_written) {
        rx_read = 0u;
        rx_written = 0u;
    }

    for (size_t i = 0u; i < length; ++i) {
        if (rx_written >= FAKE_RX_BYTES) {
            return; /* tests never send this much */
        }
        rx_byte[rx_written] = (uint8_t)text[i];
        rx_tick[rx_written] = tick_ms;
        rx_written = rx_written + 1u;
    }
}

void fake_link_board_add_rx_overflow(void)
{
    rx_overflows = rx_overflows + 1u;
}

void fake_link_board_add_uart_error(void)
{
    uart_errors = uart_errors + 1u;
}

void fake_link_board_refuse_sends(bool refuse)
{
    refuse_sends = refuse;
}

uint32_t fake_link_board_sent_count(void)
{
    return sent_count;
}

const char *fake_link_board_sent(uint32_t index)
{
    if (index >= sent_count) {
        return "";
    }
    return sent[index];
}

uint32_t fake_link_board_all_count(void)
{
    return all_count;
}

const char *fake_link_board_all(uint32_t index)
{
    if (index >= all_count) {
        return "";
    }
    return all[index];
}

uint32_t fake_link_board_sent_bytes(void)
{
    return sent_bytes;
}

void fake_link_board_set_tx_free(uint32_t bytes)
{
    tx_limited = true;
    tx_free = bytes;
}

void fake_link_board_clear_sent(void)
{
    sent_count = 0u;
    all_count = 0u;
}

/* True for the telemetry lines, which are kept only in the "all" list. */
static bool is_telemetry(const uint8_t *frame, size_t length)
{
    if (length >= 9u && memcmp(frame, "V1 STATE ", 9u) == 0) {
        return true;
    }
    if (length >= 7u && memcmp(frame, "V1 ENC ", 7u) == 0) {
        return true;
    }
    return false;
}

/* ------------------------------------------------------------------------
 * The board functions from robot_link_stm32.h
 * ------------------------------------------------------------------------ */

bool robot_link_board_start(void)
{
    return true;
}

bool robot_link_board_read_byte(uint8_t *byte, uint32_t *tick_ms)
{
    if (rx_read == rx_written) {
        return false;
    }
    *byte = rx_byte[rx_read];
    *tick_ms = rx_tick[rx_read];
    rx_read = rx_read + 1u;
    return true;
}

bool robot_link_board_send_frame(const uint8_t *frame, size_t length)
{
    bool telemetry = is_telemetry(frame, length);

    if (refuse_sends || length >= FAKE_LINK_LINE_CHARS) {
        dropped_frames = dropped_frames + 1u;
        return false;
    }
    if (tx_limited && length > tx_free) {
        dropped_frames = dropped_frames + 1u;
        return false;
    }
    if (all_count >= FAKE_LINK_MAX_ALL) {
        dropped_frames = dropped_frames + 1u;
        return false;
    }
    if (!telemetry && sent_count >= FAKE_LINK_MAX_SENT) {
        dropped_frames = dropped_frames + 1u;
        return false;
    }

    if (tx_limited) {
        tx_free = tx_free - (uint32_t)length;
    }
    sent_bytes = sent_bytes + (uint32_t)length;

    memcpy(all[all_count], frame, length);
    all[all_count][length] = '\0';
    all_count = all_count + 1u;

    if (!telemetry) {
        memcpy(sent[sent_count], frame, length);
        sent[sent_count][length] = '\0';
        sent_count = sent_count + 1u;
    }
    return true;
}

size_t robot_link_board_tx_free(void)
{
    if (tx_limited) {
        return tx_free;
    }
    return 1000000u;   /* no limit set: plenty of room */
}

bool robot_link_board_make_boot_id(char out[33])
{
    memset(out, '0', 32u);
    out[32] = '\0';
    return true;
}

uint32_t robot_link_board_rx_overflows(void)
{
    return rx_overflows;
}

uint32_t robot_link_board_uart_errors(void)
{
    return uart_errors;
}

uint32_t robot_link_board_dropped_frames(void)
{
    return dropped_frames;
}
