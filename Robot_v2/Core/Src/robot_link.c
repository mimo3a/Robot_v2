/* Portable part of the bench link: byte queues between the UART and tasks.
 * No HAL and no registers here, so this file is also tested on the PC
 * (Tests/test_link_buffers.c). See robot_link.h for how the queues work. */

#include "robot_link.h"

/* ------------------------------------------------------------------------
 * RX queue
 * ------------------------------------------------------------------------ */

void robot_link_rx_init(RobotLinkRxQueue *queue)
{
    queue->write_count = 0u;
    queue->read_count = 0u;
    queue->overflow_count = 0u;
}

uint32_t robot_link_rx_waiting(const RobotLinkRxQueue *queue)
{
    /* Unsigned subtraction gives the right answer even after the counters
     * wrap from 4294967295 back to 0. */
    uint32_t waiting = queue->write_count - queue->read_count;
    return waiting;
}

bool robot_link_rx_put(RobotLinkRxQueue *queue, uint8_t byte, uint32_t tick_ms)
{
    uint32_t waiting = robot_link_rx_waiting(queue);

    if (waiting >= ROBOT_LINK_RX_BYTES) {
        /* Queue full: drop this byte and remember that a loss happened.
         * The control task treats any loss as a broken link (T030). */
        queue->overflow_count = queue->overflow_count + 1u;
        return false;
    }

    uint32_t position = queue->write_count % ROBOT_LINK_RX_BYTES;
    queue->byte[position] = byte;
    queue->tick_ms[position] = tick_ms;

    /* Move the counter only after the byte and its time are stored.
     * Then the reader never sees a slot that is only half written. */
    queue->write_count = queue->write_count + 1u;
    return true;
}

bool robot_link_rx_take(RobotLinkRxQueue *queue, uint8_t *byte, uint32_t *tick_ms)
{
    uint32_t waiting = robot_link_rx_waiting(queue);

    if (waiting == 0u) {
        return false;
    }

    uint32_t position = queue->read_count % ROBOT_LINK_RX_BYTES;
    *byte = queue->byte[position];
    *tick_ms = queue->tick_ms[position];

    /* Free the slot only after the byte was copied out. */
    queue->read_count = queue->read_count + 1u;
    return true;
}

/* ------------------------------------------------------------------------
 * TX queue
 * ------------------------------------------------------------------------ */

void robot_link_tx_init(RobotLinkTxQueue *queue)
{
    queue->write_count = 0u;
    queue->read_count = 0u;
    queue->dropped_frames = 0u;
}

uint32_t robot_link_tx_waiting(const RobotLinkTxQueue *queue)
{
    uint32_t waiting = queue->write_count - queue->read_count;
    return waiting;
}

uint32_t robot_link_tx_free(const RobotLinkTxQueue *queue)
{
    uint32_t free_bytes = ROBOT_LINK_TX_BYTES - robot_link_tx_waiting(queue);
    return free_bytes;
}

bool robot_link_tx_put_frame(RobotLinkTxQueue *queue, const uint8_t *frame, size_t length)
{
    /* Refuse frames that the contract does not allow. */
    if (length == 0u || length > ROBOT_LINK_MAX_WIRE_BYTES) {
        queue->dropped_frames = queue->dropped_frames + 1u;
        return false;
    }

    /* All or nothing: check the free room before storing any byte. */
    if (length > robot_link_tx_free(queue)) {
        queue->dropped_frames = queue->dropped_frames + 1u;
        return false;
    }

    uint32_t write_count = queue->write_count;
    for (size_t i = 0u; i < length; ++i) {
        uint32_t position = write_count % ROBOT_LINK_TX_BYTES;
        queue->byte[position] = frame[i];
        write_count = write_count + 1u;
    }

    /* Publish the whole frame at once, after all its bytes are stored. */
    queue->write_count = write_count;
    return true;
}

size_t robot_link_tx_take(RobotLinkTxQueue *queue, uint8_t *out, size_t max_bytes)
{
    uint32_t waiting = robot_link_tx_waiting(queue);
    size_t count = max_bytes;

    if (count > waiting) {
        count = waiting;
    }

    uint32_t read_count = queue->read_count;
    for (size_t i = 0u; i < count; ++i) {
        uint32_t position = read_count % ROBOT_LINK_TX_BYTES;
        out[i] = queue->byte[position];
        read_count = read_count + 1u;
    }

    /* Free the room only after the bytes were copied out. */
    queue->read_count = read_count;
    return count;
}
