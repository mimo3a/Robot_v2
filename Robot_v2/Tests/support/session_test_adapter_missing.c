#include "session_test_adapter.h"

#include <string.h>

/* RED placeholder for T031: the session and MOVE code (T030) does not exist yet.
 * It does nothing, so no test can pass by accident. The test runners stop
 * before any case when session_test_adapter_available() is false. */

bool session_test_adapter_available(void)
{
    return false;
}

void session_test_init(SessionTestRig *rig, const char *boot_id)
{
    (void)boot_id;
    memset(rig, 0, sizeof(*rig));
}

RobotControlResult session_test_ready(SessionTestRig *rig)
{
    (void)rig;
    return ROBOT_CONTROL_REJECTED_NOT_READY;
}

bool session_test_push(SessionTestRig *rig, const RobotLinkFrame *frame)
{
    (void)rig;
    (void)frame;
    return false;
}

void session_test_cycle(SessionTestRig *rig, uint32_t now_ms)
{
    (void)rig;
    (void)now_ms;
}

void session_test_inject_fatal(SessionTestRig *rig)
{
    (void)rig;
}

void session_test_link_loss(SessionTestRig *rig)
{
    (void)rig;
}
