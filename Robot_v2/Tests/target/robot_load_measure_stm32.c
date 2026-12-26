#include "robot_load_measure.h"

#include "cmsis_os.h"
#include "main.h"
#include "robot_link_stm32.h"

#include <stddef.h>
#include <string.h>

/* Tools/read_load_measure.py reads this record from the board as raw bytes.
 * The build stops here when the places of the fields change.
 * Then change the script too. */
_Static_assert(offsetof(RobotLoadMeasure, cycles) == 4, "change read_load_measure.py too");
_Static_assert(offsetof(RobotLoadMeasure, memory) == 72, "change read_load_measure.py too");
_Static_assert(offsetof(RobotLoadMeasure, bad_line) == 212, "change read_load_measure.py too");
_Static_assert(sizeof(RobotLoadMeasure) == 632, "change read_load_measure.py too");

/* Board part of the load measurement TEST IMAGE (ROBOT_LOAD_MEASURE=1).
 * The PC tests replace these functions. */

/* Both are created in main.c. We read the stack sizes from there,
 * so this file cannot keep an old copy of a size. */
extern const osThreadAttr_t defaultTask_attributes;
extern const osThreadAttr_t motorTask_attributes;

/* A direct register read: HAL has no function for the CPU cycle counter
 * (DWT, data watchpoint and trace unit). HAL_GetTick() counts only whole ms.
 * robot_hw_init() has already started the counter. */
uint32_t robot_lm_port_cycle_count(void)
{
    return DWT->CYCCNT;
}

uint32_t robot_lm_port_cycles_per_us(void)
{
    return SystemCoreClock / 1000000u;
}

uint32_t robot_lm_port_rx_overflows(void)
{
    return robot_link_board_rx_overflows();
}

uint32_t robot_lm_port_uart_errors(void)
{
    return robot_link_board_uart_errors();
}

/* Whole stack of a task in bytes, or 0 for a task we do not know. */
static uint32_t stack_bytes_of(const char *name)
{
    if (strcmp(name, motorTask_attributes.name) == 0) {
        return motorTask_attributes.stack_size;
    }
    if (strcmp(name, defaultTask_attributes.name) == 0) {
        return defaultTask_attributes.stack_size;
    }
    /* FreeRTOS makes the next two tasks itself. It counts stacks in words. */
    if (strcmp(name, "IDLE") == 0) {
        return configMINIMAL_STACK_SIZE * sizeof(StackType_t);
    }
    if (strcmp(name, "Tmr Svc") == 0) {
        return configTIMER_TASK_STACK_DEPTH * sizeof(StackType_t);
    }
    return 0u;
}

void robot_lm_port_read_memory(RobotLoadMemory *memory)
{
    /* static: this list must not use up the stack that we measure. */
    static TaskStatus_t status[ROBOT_LM_MAX_TASKS];

    /* FreeRTOS looks for the part of each stack that was never written.
     * It returns 0 tasks when the list is too short. */
    memory->task_count = (uint32_t)uxTaskGetSystemState(status, ROBOT_LM_MAX_TASKS, NULL);

    for (uint32_t i = 0u; i < memory->task_count; ++i) {
        memory->task[i].name = status[i].pcTaskName;
        memory->task[i].stack_bytes = stack_bytes_of(status[i].pcTaskName);
        memory->task[i].min_free_bytes = status[i].usStackHighWaterMark * sizeof(StackType_t);
    }
    memory->heap_free_bytes = xPortGetFreeHeapSize();
    memory->heap_min_free_bytes = xPortGetMinimumEverFreeHeapSize();
}
