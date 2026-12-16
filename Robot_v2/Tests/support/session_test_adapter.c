#include "session_test_adapter.h"

#include "robot_session.h"

#include <string.h>

/* T030: real adapter for the session and MOVE/STOP tests.
 * It only calls the real code (robot_session.c, robot_control.c) and copies
 * values between the test types and the real types. It makes no decisions. */

/* The real session state and inbox live inside rig->adapter_storage. */
typedef struct {
    RobotSession session;
    RobotSessionInbox inbox;
} SessionAdapterState;

_Static_assert(sizeof(SessionAdapterState) <= sizeof(((SessionTestRig *)0)->adapter_storage),
               "adapter_storage is too small for the session state");

static SessionAdapterState *state_of(SessionTestRig *rig)
{
    return (SessionAdapterState *)(void *)rig->adapter_storage;
}

/* Copy one real reply into the test reply list. */
static void store_reply(SessionTestRig *rig, const RobotSessionReply *real)
{
    SessionReply *reply;

    if (rig->reply_count >= SESSION_TEST_MAX_REPLIES) {
        return;
    }
    reply = &rig->replies[rig->reply_count];
    rig->reply_count = rig->reply_count + 1u;

    memset(reply, 0, sizeof(*reply));
    switch (real->kind) {
    case ROBOT_SESSION_REPLY_OFFER:
        reply->kind = SESSION_REPLY_OFFER;
        break;
    case ROBOT_SESSION_REPLY_OPENED:
        reply->kind = SESSION_REPLY_OPENED;
        break;
    case ROBOT_SESSION_REPLY_GRANT:
        reply->kind = SESSION_REPLY_GRANT;
        break;
    case ROBOT_SESSION_REPLY_ACK:
    default:
        reply->kind = SESSION_REPLY_ACK;
        break;
    }
    memcpy(reply->boot_id, real->boot_id, sizeof(reply->boot_id));
    memcpy(reply->peer_id, real->peer_id, sizeof(reply->peer_id));
    reply->session = real->session;
    reply->sequence = real->sequence;
    reply->ticket = real->ticket;
    reply->state = real->state;
}

static void make_fatal_fault(void *argument)
{
    (void)argument;
    robot_hw_fatal_disable(ROBOT_FAULT_CPU_FAULT);
}

bool session_test_adapter_available(void)
{
    return true;
}

void session_test_init(SessionTestRig *rig, const char *boot_id)
{
    memset(rig, 0, sizeof(*rig));
    control_test_init(&rig->control);
    robot_session_init(&state_of(rig)->session, boot_id);
    robot_session_inbox_init(&state_of(rig)->inbox);
}

RobotControlResult session_test_ready(SessionTestRig *rig)
{
    return control_test_ready(&rig->control);
}

bool session_test_push(SessionTestRig *rig, const RobotLinkFrame *frame)
{
    return robot_session_push(&state_of(rig)->inbox, frame);
}

void session_test_cycle(SessionTestRig *rig, uint32_t now_ms)
{
    RobotSessionReply replies[ROBOT_SESSION_MAX_REPLIES];
    uint32_t count;

    count = robot_session_cycle(&state_of(rig)->session, &state_of(rig)->inbox,
                                &rig->control.control, now_ms, replies);
    control_test_observe(&rig->control);

    for (uint32_t i = 0u; i < count; ++i) {
        store_reply(rig, &replies[i]);
    }
}

void session_test_inject_fatal(SessionTestRig *rig)
{
    (void)hardware_test_run_callback(&rig->control.hardware, make_fatal_fault, NULL);
    control_test_observe(&rig->control);
}

void session_test_link_loss(SessionTestRig *rig)
{
    robot_session_report_link_loss(&state_of(rig)->inbox);
}
