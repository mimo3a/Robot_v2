#include "hardware_test_adapter.h"

bool hardware_test_adapter_available(void) { return false; }
void hardware_test_trigger_fatal(HardwareTestRig *rig) { (void)rig; }
void hardware_test_init(HardwareTestRig *rig) { (void)rig; }
void hardware_test_seed(HardwareTestRig *rig, RobotMotorMode mode)
{
    (void)rig;
    (void)mode;
}
RobotHwResult hardware_test_apply(HardwareTestRig *rig,
                                  const RobotActuatorPair *pair)
{
    (void)rig;
    (void)pair;
    return ROBOT_HW_NOT_INITIALIZED;
}
