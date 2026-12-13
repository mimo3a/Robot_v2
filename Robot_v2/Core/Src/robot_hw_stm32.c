#include "robot_hardware_port.h"
#include "main.h"
#if defined(ROBOT_G0_PAIR_PROBE) && ROBOT_G0_PAIR_PROBE == 1
#include "robot_g0_pair_probe.h"
#endif

static TIM_TypeDef *wheel_timer(RobotWheel wheel)
{
    return wheel == ROBOT_WHEEL_LEFT ? TIM1 : TIM3;
}

bool robot_hw_port_prepare_timing(void)
{
    uint32_t before;
    if ((DWT->CTRL & DWT_CTRL_NOCYCCNT_Msk) != 0U) return false;
    /* DWT only: no SWO/TPIU/pin-mux changes; PB3 remains TIM2 encoder input.
     * Preserve CYCCNT so an existing debugger timestamp is not reset.
     */
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
    __DSB();
    __ISB();
    before = DWT->CYCCNT;
    __NOP();
    __NOP();
    __NOP();
    return DWT->CYCCNT != before;
}

uint32_t robot_hw_port_stage_start(void) { return DWT->CYCCNT; }

bool robot_hw_port_stage_in_budget(uint32_t started, RobotHwStageObservation *observation)
{
    /* 168MHz baseline: 168000 cycles = 1000us, exact unsigned arithmetic.
     * This detects overrun before re-enable; it cannot prove pin timing.
     * Debugger halt or a stall spanning a full CYCCNT wrap is not covered:
     * 32-bit wrap is ~25.6s, and independent watchdog acceptance remains open.
     */
    uint32_t ctrl = DWT->CTRL;
    uint32_t checked = DWT->CYCCNT;
    uint32_t budget = (SystemCoreClock / 1000000U) * ROBOT_HW_MAX_PAIR_SKEW_US;
    *observation = (RobotHwStageObservation){started, checked, checked - started, budget, ctrl};
    return (ctrl & DWT_CTRL_CYCCNTENA_Msk) != 0U && checked - started <= budget;
}

bool robot_hw_port_config_valid(void)
{
    const uint32_t ccmr_mask = TIM_CCMR1_CC1S | TIM_CCMR1_OC1M | TIM_CCMR1_OC1PE
                            | TIM_CCMR1_CC2S | TIM_CCMR1_OC2M | TIM_CCMR1_OC2PE;
    const uint32_t pwm = TIM_CCMR1_OC1M_1 | TIM_CCMR1_OC1M_2 | TIM_CCMR1_OC1PE
                       | TIM_CCMR1_OC2M_1 | TIM_CCMR1_OC2M_2 | TIM_CCMR1_OC2PE;
    const uint32_t forbidden = TIM_CR1_UDIS | TIM_CR1_URS | TIM_CR1_OPM
                              | TIM_CR1_DIR | TIM_CR1_CMS;
    if (!__HAL_RCC_GPIOD_IS_CLK_ENABLED() || !__HAL_RCC_GPIOB_IS_CLK_ENABLED()
        || !__HAL_RCC_GPIOE_IS_CLK_ENABLED() || !__HAL_RCC_TIM1_IS_CLK_ENABLED()
        || !__HAL_RCC_TIM3_IS_CLK_ENABLED()) return false;
    /* Pin modes/AF and active-high, non-complementary PWM must match baseline. */
    if ((GPIOD->MODER & 0xFFU) != 0x55U || (GPIOD->OTYPER & 15U) != 0U
        || (GPIOB->MODER & 15U) != 10U || (GPIOB->AFR[0] & 0xFFU) != 0x22U
        || ((GPIOE->MODER >> 18U) & 3U) != 2U
        || ((GPIOE->MODER >> 22U) & 3U) != 2U
        || ((GPIOE->AFR[1] >> 4U) & 15U) != 1U
        || ((GPIOE->AFR[1] >> 12U) & 15U) != 1U) return false;
    if (SystemCoreClock != 168000000U
        || (RCC->CFGR & RCC_CFGR_PPRE1) != RCC_CFGR_PPRE1_DIV4
        || (RCC->CFGR & RCC_CFGR_PPRE2) != RCC_CFGR_PPRE2_DIV2) return false;
    return TIM1->PSC == 167U && TIM3->PSC == 83U
        && TIM1->ARR == 99U && TIM3->ARR == 99U && TIM1->RCR == 0U
        && (TIM1->CR1 & (forbidden | TIM_CR1_CEN)) == TIM_CR1_CEN
        && (TIM3->CR1 & (forbidden | TIM_CR1_CEN)) == TIM_CR1_CEN
        && TIM1->DIER == 0U && TIM3->DIER == 0U
        && (TIM1->SMCR & (TIM_SMCR_SMS | TIM_SMCR_ECE)) == 0U
        && (TIM3->SMCR & (TIM_SMCR_SMS | TIM_SMCR_ECE)) == 0U
        && (TIM1->CCMR1 & ccmr_mask) == pwm
        && (TIM3->CCMR2 & ccmr_mask) == pwm /* Same bit layout for CH3/4. */
        && TIM1->CCER == (TIM_CCER_CC1E | TIM_CCER_CC2E)
        && TIM3->CCER == (TIM_CCER_CC3E | TIM_CCER_CC4E)
        && (TIM1->BDTR & TIM_BDTR_MOE) != 0U;
}

void robot_hw_port_inhibit_all(void)
{
    if (__HAL_RCC_GPIOD_IS_CLK_ENABLED()) {
        GPIOD->BSRR = UINT32_C(15) << 16U; /* PD0..PD3 Low, single write. */
        __DSB();
    }
}

void robot_hw_port_write(RobotWheel wheel, uint32_t forward, uint32_t reverse)
{
    TIM_TypeDef *timer = wheel_timer(wheel);
    if (wheel == ROBOT_WHEEL_LEFT) {
        timer->CCR1 = forward;
        timer->CCR2 = reverse;
    } else {
        timer->CCR3 = forward;
        timer->CCR4 = reverse;
    }
}

bool robot_hw_port_read_uif(RobotWheel wheel, uint32_t *sr)
{
    *sr = wheel_timer(wheel)->SR;
    return (*sr & TIM_SR_UIF) != 0U;
}

bool robot_hw_port_commit(RobotWheel wheel, uint32_t stage_started,
                          RobotHwCommitObservation *observation)
{
    TIM_TypeDef *timer = wheel_timer(wheel);
    uint32_t started = DWT->CYCCNT;
    /* No interrupt/DMA consumer for these timers (checked at entry).
     * Clear UIF and generate UG ONCE. UIF propagation can lag the APB write;
     * wait only inside the remaining original pair-stage budget. No IRQ mask,
     * HAL delay, timer restart/retry or per-wheel deadline reset.
     * UG restarts counter phase; PSC/ARR/frequency and pin mapping are unchanged.
     */
    *observation = (RobotHwCommitObservation){0};
    observation->started_cycles = started;
    observation->cr1 = timer->CR1;
    timer->SR = ~TIM_SR_UIF;
    timer->EGR = TIM_EGR_UG;
    __DSB();
    if (!robot_hw_wait_uif(wheel, stage_started, observation)) return false;
#if defined(ROBOT_G0_PAIR_PROBE) && ROBOT_G0_PAIR_PROBE == 1
    robot_g0_probe_after_commit(wheel);
#endif
    return true;
}

uint32_t robot_hw_port_period_counts(RobotWheel wheel)
{
    return wheel_timer(wheel)->ARR + 1U;
}

uint32_t robot_hw_port_lock(void)
{
    uint32_t key = __get_PRIMASK();
    __disable_irq();
    __DMB();
    return key;
}

void robot_hw_port_unlock(uint32_t key)
{
    __DMB();
    __set_PRIMASK(key);
}

void robot_hw_port_enable(uint8_t en_mask)
{
    GPIOD->BSRR = (uint32_t)(en_mask & 15U);
    __DSB();
}

_Noreturn void robot_hw_port_halt(void)
{
    __disable_irq();
    for (;;) { __NOP(); }
}

void robot_hw_port_wdg_refresh(void)
{
    extern IWDG_HandleTypeDef hiwdg;
    HAL_IWDG_Refresh(&hiwdg);
}
