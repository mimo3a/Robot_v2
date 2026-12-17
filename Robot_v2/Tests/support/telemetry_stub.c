/* T036 only: an empty stand-in for robot_telemetry.c, so that the telemetry
 * tests can be built before the real code exists. Every test must fail
 * against it ("red" first). T037/T038 replace it with Core/Src/robot_telemetry.c
 * and then delete this file. */
#include "robot_telemetry.h"

#include <string.h>

void robot_telemetry_take(RobotTelemetrySnapshot *out, uint32_t snapshot_id, uint32_t now_ms,
                          const RobotControl *control, const RobotSession *session,
                          const RobotEncoder *left, const RobotEncoder *right)
{
    (void)snapshot_id;
    (void)now_ms;
    (void)control;
    (void)session;
    (void)left;
    (void)right;
    memset(out, 0, sizeof(*out));
}

size_t robot_telemetry_format_set(const RobotTelemetrySnapshot *snapshot, const char *boot_id,
                                  char out[ROBOT_TELEMETRY_SET_MAX_BYTES])
{
    (void)snapshot;
    (void)boot_id;
    (void)out;
    return 0u;
}
