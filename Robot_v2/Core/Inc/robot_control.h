#ifndef ROBOT_CONTROL_H
#define ROBOT_CONTROL_H

#include "robot_hardware.h"

#define ROBOT_CONTROL_PERIOD_MS UINT32_C(10)
#define ROBOT_CONTROL_MOVE_LEASE_MS UINT32_C(500)

typedef enum {
    ROBOT_CONTROL_INIT_DISABLED = 0,
    ROBOT_CONTROL_READY_DISABLED,
    ROBOT_CONTROL_DRIVE,
    ROBOT_CONTROL_BRAKE,
    ROBOT_CONTROL_LINK_DISABLED,
    ROBOT_CONTROL_FAULT_DISABLED
} RobotControlState;

typedef struct {
    int16_t left_percent;
    int16_t right_percent;
} RobotDriveDemand; /* Both ranges -100..100; each zero wheel is DISABLED. */

typedef enum {
    ROBOT_CONTROL_ACCEPTED = 0,
    ROBOT_CONTROL_REJECTED_NOT_READY,
    ROBOT_CONTROL_REJECTED_FAULT,
    ROBOT_CONTROL_REJECTED_INVALID,
    ROBOT_CONTROL_HARDWARE_FAILURE
} RobotControlResult;

/* Owner-private state, copied by value for observation under caller-provided
 * synchronization. Never expose a live pointer to another task/ISR; volatile
 * alone is not a coherent snapshot. Protocol session/ticket/sequence fields
 * and validated MOVE dispatch are added in later tasks, not bypassed here.
 */
typedef struct {
    RobotControlState state;
    RobotActuatorPair outputs;
    RobotFaultReason reason;
    uint32_t lease_accepted_ms; /* HAL_GetTick() snapshot when DRIVE was accepted. */

    /* For telemetry (T037): true after the first accepted MOVE with a speed
     * above 0 since start. Then lease_accepted_ms is the time of the last such
     * MOVE. Needed because a time of 0 alone cannot tell "never" from "at
     * tick 0". MOVE 0 0 changes neither. */
    bool move_seen;
} RobotControl;

typedef enum {
    ROBOT_LINK_EVENT_LOSS,
    ROBOT_LINK_EVENT_RECONNECT
} RobotLinkEvent;

/* STOP/readiness implemented in T015; tick/link/lease dispatch in T020.
 * Non-null pointers. The single control task owns this context and all normal
 * hardware application. Fatal override always wins, independent of the owner.
 * Cycle priority: fatal > validated STOP > link/lease disable > validated MOVE.
 */

/* Initialize context with zero demands and both wheels disabled, no motion.
 * Caller must establish disabled hardware with checked robot_hw_init first.
 * Does not reset hardware or clear the hardware fatal latch.
 */
void robot_control_init(RobotControl *control);

/* Owner calls only after all applicable startup/readiness checks succeed.
 * INIT_DISABLED -> READY_DISABLED, never enables outputs. Already READY is
 * idempotent. BRAKE/DRIVE/LINK_DISABLED reject; readiness cannot release BRAKE.
 * Fault rejects. A hardware failure returns an error with FAULT_DISABLED state.
 * This is not permission for diagnostics to bypass production readiness.
 */
RobotControlResult robot_control_set_ready(RobotControl *control);

/* Owner-only semantic STOP entry, after validation of active session/sequence
 * in the later command dispatcher. Not a raw transport/ISR command endpoint.
 * Reject before readiness or on fault. Otherwise BOTH zero demands + BRAKE,
 * including STOP before first MOVE. Repeated STOP preserves braking without
 * a drive pulse. Link loss, lease expiry and reconnect never release BRAKE.
 * Only fresh validated MOVE or fatal/reset may leave BRAKE; it is not a
 * parking/position-hold guarantee. Failure must not report accepted BRAKE.
 */
RobotControlResult robot_control_stop(RobotControl *control);

/* Owner-only semantic MOVE (T030). Call it only after the session code
 * (robot_session.c) has checked boot ID, session, sequence number and ticket.
 * It is not a raw transport/ISR command endpoint.
 *
 * Sets both wheels together, or nothing:
 *   - rejects when the fatal latch is set or the state is FAULT_DISABLED;
 *   - rejects before readiness (INIT_DISABLED);
 *   - rejects the whole pair when one value is outside -100..100;
 *   - otherwise writes both wheels to the hardware in one call.
 * Each zero wheel is DISABLED (not braking). When both wheels are zero the
 * state becomes READY_DISABLED and no lease runs. Otherwise the state becomes
 * DRIVE and the 500 ms lease starts at now_ms (the accepting control cycle).
 * Allowed from READY_DISABLED, LINK_DISABLED, BRAKE and DRIVE, so a fresh MOVE
 * is the normal way to leave BRAKE.
 * A hardware failure returns an error with FAULT_DISABLED state and all
 * outputs off. Only ROBOT_CONTROL_ACCEPTED may be answered with an ACK.
 */
RobotControlResult robot_control_move(RobotControl *control, RobotDriveDemand demand,
                                      uint32_t now_ms);

/* Coherent owner-side value copy; transport consumes a separately synchronized
 * copy, never this mutable context. Output is requested electrical state,
 * not proof that hardware timing, braking or wheel motion were measured.
 */
void robot_control_copy_state(const RobotControl *control, RobotControl *snapshot);

/* Called once per 10 ms control cycle. Checks fatal latch and expires DRIVE
 * after ROBOT_CONTROL_MOVE_LEASE_MS of elapsed time (unsigned modular arithmetic
 * handles HAL_GetTick() wraparound). No-op in non-DRIVE states except fatal check.
 */
void robot_control_tick(RobotControl *control, uint32_t now_ms);

/* Notify the control owner of a link event. LOSS from DRIVE transitions to
 * LINK_DISABLED (BRAKE/STOP states are unaffected). RECONNECT is a no-op
 * pending the full link-protocol implementation in later tasks.
 */
void robot_control_link_event(RobotControl *control, RobotLinkEvent event);

#endif
