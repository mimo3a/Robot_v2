# Robot V2 — T023/T024 fault-injection test image

Only for logic-level measurements with **motor power physically disconnected**.
Not a powered motor test. The agent has not flashed or run this image.

## What it checks

| No. | Scenario | How it is started | Expected on the analyzer |
|-----|----------|-------------------|--------------------------|
| 1 | Healthy DISABLED | `faultInjectProbe.scenario = 1` | PE7 High for 5 s, no reset (no all-High window), EN stay Low |
| 2 | Motor task freeze | `scenario = 2` + G0 probe armed | PE7 rises while EN High; IWDG reset; all EN Low ≤ 200 ms after PE7 |
| 3 | IRQ-off hang | `scenario = 3` + G0 probe armed | same as 2 |
| 4 | Missing refresh | `scenario = 4` + G0 probe armed | same as 2; the probe may still change outputs until the reset |
| 5 | Detected fatal fault | `scenario = 5` + G0 probe armed | all EN Low a few µs after PE7; PWM keeps running unchanged (timers not waited for); IWDG reset later |
| — | Fault between left and right commit | `g0Probe.run_fault = 1` only | PE7 rises after the left timer commit; no right commit and no EN High afterwards |

FR-015 limit: all EN PD0–PD3 Low ≤ 200 ms after the last healthy control cycle.
PE7 rises right after that cycle's watchdog refresh, so measure PE7 rising → the
moment all four EN are Low for good. FR-008 limit for a detected fault: ≤ 100 ms.

In scenarios 2–5 the hang starts at G0 step 1 (both wheels forward 20 %, EN High),
about 100 ms after the probe is armed.

## Build

From the STM32 project directory:

```powershell
C:/Python314/python.exe Tests/target/build_g0_pair_probe.py --profile fi
```

Image: `Tests/build/g0-pair-probe/fi/Robot_v2_FAULT_INJECT.elf`. Use it only if
`fi/manifest.json` says PASS. The builder also checks that no fault-injection
symbol is in the normal or the G0 image.

Debug configuration in VS Code: **F407: fault injection firmware (motor power OFF)**. It builds
and flashes build/FaultInject/Robot_v2.elf (CMake preset FaultInject). Its setting
`deviceStopWDGOnHalt` stops the IWDG (independent watchdog) while the debugger halts the MCU,
so the watchdog does not reset it then.

## Wiring

Same as the G0 probe, but PE11 (left reverse PWM) is replaced by the marker:

| Analyzer | Signal |
|----------|--------|
| D0 | PE9 left forward PWM |
| D1 | **PE7 marker** (instead of PE11) |
| D2 | PB0 right PWM |
| D3 | PB1 right PWM |
| D4 | PD2 left EN |
| D5 | PD3 left EN |
| D6 | PD0 right EN |
| D7 | PD1 right EN |
| GND | STM32 GND |

PE7 is on the P1 header of the Discovery board. PE0 is not used: the accelerometer
interrupt output drives it.

## One run (repeat for each scenario; reset the board between runs)

1. Start this debug configuration (F5), press Continue (F5), then Pause (F6).
2. In the Debug Console or Watch view set: `faultInjectProbe.scenario = N`, then `faultInjectProbe.arm = 0x57444731`.
3. For scenarios 2–5 also: `g0Probe.arm = 0x47303031`.
   For the staging fault instead: `g0Probe.run_fault = 1`, then `g0Probe.arm = 0x47303031`.
4. Start the analyzer (2 MS/s, 10 s), then Continue (F5).
5. Do not halt during the capture. Save as `LogicAnaliz/Session 3N fi-<name>.sal`.

After a hang or fault the IWDG resets the MCU, so `faultInjectProbe` reads 0 again
afterwards. That is expected; the analyzer trace is the evidence. Scenario 1 must
end with `faultInjectProbe.state = 5` (DONE) and `refresh_count` about 500 or more.
