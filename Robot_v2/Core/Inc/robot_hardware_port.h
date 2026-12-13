#ifndef ROBOT_HARDWARE_PORT_H
#define ROBOT_HARDWARE_PORT_H

#include "robot_hardware.h"

/* Private link-time port, not a second output owner or a public driver API.
 * STM32 implementation is robot_hw_stm32.c; native tests link fake peripherals.
 * Configuration remains owned by CubeMX. No allocation, RTOS waits or I/O.
 */
bool robot_hw_port_config_valid(void);
/* Internal execution guard only, not a physical output-skew measurement.
 * Clock must run independently of IRQ/tick delivery; timestamps are port ticks.
 * No caller may reset/share ownership of the counter during a stage.
 */
bool robot_hw_port_prepare_timing(void);
uint32_t robot_hw_port_stage_start(void);
typedef struct {
    uint32_t started_cycles, checked_cycles, elapsed_cycles, budget_cycles, dwt_ctrl;
} RobotHwStageObservation;
typedef struct {
    uint32_t started_cycles, finished_cycles, sr_after_ug, cr1;
    bool uif_confirmed;
    uint32_t first_sr_after_ug, poll_count;
    RobotHwWaitOutcome wait_outcome;
} RobotHwCommitObservation;
bool robot_hw_port_stage_in_budget(uint32_t started, RobotHwStageObservation *observation);
void robot_hw_port_inhibit_all(void);
void robot_hw_port_write(RobotWheel wheel, uint32_t forward, uint32_t reverse);
/* Generate update once, then use the shared bounded UIF wait. stage_started is
 * the original common write/commit-stage timestamp, NEVER a per-wheel reset.
 * CCR readback is not confirmation. IRQs/fatal override remain available.
 */
bool robot_hw_port_commit(RobotWheel wheel, uint32_t stage_started,
                          RobotHwCommitObservation *observation);
bool robot_hw_port_read_uif(RobotWheel wheel, uint32_t *sr);
/* Shared production wait algorithm, also exercised by fake register tests. */
bool robot_hw_wait_uif(RobotWheel wheel, uint32_t stage_started,
                       RobotHwCommitObservation *observation);
uint32_t robot_hw_port_period_counts(RobotWheel wheel);
uint32_t robot_hw_port_lock(void);
void robot_hw_port_unlock(uint32_t key);
/* Called only while locked after core latch recheck; mask contains PD0..PD3. */
void robot_hw_port_enable(uint8_t en_mask);
_Noreturn void robot_hw_port_halt(void);
/* Feed the independent watchdog. Called only from robot_hw_wdg_refresh after latch check. */
void robot_hw_port_wdg_refresh(void);

#endif
