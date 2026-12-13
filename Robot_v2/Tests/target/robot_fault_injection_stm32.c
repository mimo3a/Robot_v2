#include "robot_fault_injection.h"
#include "main.h"
#include "cmsis_os.h"

/* STM32 part of the fault-injection TEST IMAGE (ROBOT_FAULT_INJECT=1).
 * Host tests replace these three functions with fakes.
 *
 * Marker pin: PE7. It is free on the STM32F4 Discovery board and sits on the P1
 * header. PE0 is not used because the accelerometer interrupt output drives it.
 * The GPIOE clock is already on: MX_GPIO_Init() enables it for the motor pins.
 */

#define FI_MARKER_PIN 7U

void robot_fi_port_marker(bool high)
{
    static bool configured;
    if (!configured) {
        /* Set the output level Low first, then make PE7 a push-pull output,
         * so the pin never shows a short High pulse while it is set up. */
        GPIOE->BSRR = (UINT32_C(1) << FI_MARKER_PIN) << 16U;
        GPIOE->OTYPER &= ~(UINT32_C(1) << FI_MARKER_PIN);
        GPIOE->PUPDR &= ~(UINT32_C(3) << (FI_MARKER_PIN * 2U));
        GPIOE->OSPEEDR |= UINT32_C(3) << (FI_MARKER_PIN * 2U); /* Sharp edges. */
        GPIOE->MODER = (GPIOE->MODER & ~(UINT32_C(3) << (FI_MARKER_PIN * 2U)))
                     | (UINT32_C(1) << (FI_MARKER_PIN * 2U));
        configured = true;
    }
    /* One BSRR (bit set/reset register) write changes only PE7. */
    GPIOE->BSRR = high ? (UINT32_C(1) << FI_MARKER_PIN)
                       : ((UINT32_C(1) << FI_MARKER_PIN) << 16U);
    __DSB(); /* Make sure the pin changes before the next step of the scenario. */
}

/* Task freeze: the motor task only sleeps from now on. The scheduler, other tasks
 * and interrupts keep running, so only the missing watchdog refresh can stop it. */
_Noreturn void robot_fi_port_freeze_task(void)
{
    for (;;) {
        (void)osDelay(1000U);
    }
}

/* IRQ-off hang: no interrupt, no task switch, no tick. Only the IWDG (independent
 * watchdog, with its own LSI clock) still runs and will reset the MCU. */
_Noreturn void robot_fi_port_hang_irq_off(void)
{
    __disable_irq();
    for (;;) {
        __NOP();
    }
}
