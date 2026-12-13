#include "robot_fault_injection.h"

/* G0 ONLY: ROBOT_FAULT_INJECT=1 required. Never in normal Debug/Release build.
 * Scenarios are armed via debugger by setting faultInjectProbe.arm = ROBOT_FI_ARM_KEY
 * and faultInjectProbe.scenario before releasing the CPU. Logic analyzer must be
 * connected to PD0-PD3 (EN lines) and armed before releasing.
 *
 * SKIP_REFRESH scenario: the MCU will IWDG-reset if one refresh is missed and LSI is
 * slow enough that the timeout fires before the next normal refresh. With prescaler=32
 * and reload=79, worst-case timeout is 150.59 ms (LSI=17 kHz). Set a logic analyzer
 * trigger on falling edge of any EN pin and measure from the last rising edge of the
 * WDG-refresh GPIO probe point (or from normal cycle completion) to the EN falling edge.
 * Result must be <= 200 ms for FR-015 compliance.
 */

volatile RobotFaultInjectProbe faultInjectProbe;
static uint32_t s_cycles;
static bool s_skipped;

bool robot_fault_inject_poll(void)
{
    if (faultInjectProbe.state == ROBOT_FI_IDLE) {
        if (faultInjectProbe.arm != ROBOT_FI_ARM_KEY) return true;
        s_cycles = 0;
        s_skipped = false;
        RobotFaultInjectState sc = (RobotFaultInjectState)faultInjectProbe.scenario;
        if (sc != ROBOT_FI_NORMAL_REFRESH && sc != ROBOT_FI_SKIP_REFRESH) {
            faultInjectProbe.state = ROBOT_FI_FAILED;
            return true;
        }
        faultInjectProbe.state = sc;
        faultInjectProbe.cycle = 0;
        return true;
    }

    if (faultInjectProbe.state == ROBOT_FI_DONE
        || faultInjectProbe.state == ROBOT_FI_FAILED) return true;

    ++s_cycles;
    ++faultInjectProbe.cycle;

    switch (faultInjectProbe.state) {
    case ROBOT_FI_NORMAL_REFRESH:
        /* Call robot_hw_wdg_refresh() every cycle; confirms normal healthy-cycle path. */
        if (s_cycles >= 10U) faultInjectProbe.state = ROBOT_FI_DONE;
        return true;

    case ROBOT_FI_SKIP_REFRESH:
        if (!s_skipped) {
            /* Skip exactly one refresh. If IWDG fires, MCU resets; this branch is
             * never reached again. The logic analyzer captures EN going Low.
             * If IWDG does NOT fire (unlikely: LSI very fast), scenario completes.
             */
            s_skipped = true;
            return false; /* Caller skips robot_hw_wdg_refresh() this cycle. */
        }
        /* Reached here: IWDG did not fire within one cycle (LSI very fast corner case).
         * Resume normal refresh and report done. */
        faultInjectProbe.state = ROBOT_FI_DONE;
        return true;

    default:
        faultInjectProbe.state = ROBOT_FI_FAILED;
        return true;
    }
}
