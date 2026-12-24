# Robot V2 — T016 G0 pair probe

Only for logic-level measurements with motor power physically disconnected.
Not a powered motor test, production command path, or proof of hardware timing.
Prepared 2026-11-02. No flashing or physical capture has been performed by the agent.

## Images and reproducible build

From the STM32 project directory:

```powershell
C:/Python314/python.exe Tests/target/build_g0_pair_probe.py --profile both
```

The builder uses the CMake presets Debug (normal) and G0 with the GCC that the STM32Cube
extension for VS Code installs. CMake decides which sources are compiled. Each run builds
from zero into build/, then copies the checked image into ignored Tests/build output.
It never flashes a board. For another GCC supply `--toolchain-bin <GCC bin directory>`.
Each profile has build.log and manifest.json with status, compiler, source hashes,
ELF SHA256 and symbol-exclusion checks. Use an image only if its manifest says PASS.

- Test image: `Tests/build/g0-pair-probe/g0/Robot_v2_G0_PAIR_PROBE.elf`.
- Normal image: `Tests/build/g0-pair-probe/normal/Robot_v2_NORMAL.elf`.
- Test macro: `ROBOT_G0_PAIR_PROBE=1`. Normal build has no test symbols.
- CMakeLists.txt adds the test source only for the presets G0 and FaultInject.

Normal images never include the probe. G0 main invokes the probe only from existing
motorTask; it is the single normal output owner in this test profile. Fixed stimuli
call actual robot_hardware.c and the actual STM32 port, without changing .ioc,
TIM6, PWM frequency or pins. Production control state remains INIT_DISABLED:
g0Probe is the test state, not a production READY/STOP/MOVE acceptance record.

## Connect while power is off

| Analyzer input | STM32 signal |
|----------------|--------------|
| D0 | PE9 left RPWM |
| D1 | PE11 left LPWM |
| D2 | PB0 right RPWM |
| D3 | PB1 right LPWM |
| D4 | PD2 left R_EN |
| D5 | PD3 left L_EN |
| D6 | PD0 right R_EN |
| D7 | PD1 right L_EN |
| GND | STM32 GND |

Use MCU logic signals only, never motor terminals or motor-supply voltage.
Confirm the actual clone's input compatibility and common reference ground.
The reported instrument is a24MHz/8-channel clone; its exact model, thresholds,
time-base accuracy and calibration are still unrecorded. It is not automatically
credited with a specified measurement uncertainty.

## First capture: no injected fault

### Startup failure diagnostic (updated image 2026-11-02)

If init enters fail_disabled/Error_Handler, inspect `robotHwCommitDiagnostic`.
It stores the first failed commit stage in RAM until MCU reset; ordinary init or
failure cleanup cannot overwrite it. `valid=1` is published last. Read with the
debugger halted after failure; it is not a live synchronized cross-task API.

| Field | Meaning |
|-------|---------|
| stage |0 init,1 safe-zero stage,2 propulsion stage,3 pre-enable |
| wheel |0 left TIM1,1 right TIM3,2 pair/pre-enable (no single wheel) |
| failure |1 fault before commit;2 timing guard before commit;3 UIF not confirmed;4 timing guard after commit;5 timing guard before enable |
| commit_attempted / commit_ok | Whether commit was called / returned success |
| uif_sampled / uif_confirmed | Whether any post-UG SR read occurred / UIF bit in the last sample; late UIF alone is not commit success |
| timer_sr_after_ug / timer_cr1 | Raw SR used for confirmation and captured CR1; ignore when uif_sampled=0 |
| stage_elapsed_cycles | Elapsed DWT cycles at the recorded timing check |
| commit_elapsed_cycles | DWT cycles from before SR-clear/UG through final wait observation |
| stage_started_cycles / checked_cycles | Raw DWT endpoints of recorded stage observation |
| budget_cycles / dwt_ctrl | Unchanged budget168000 cycles at168MHz; raw DWT CTRL (bit0 enables CYCCNT) |
| first_sr_after_ug / uif_poll_count | First SR sample and number of samples, preserving initial clear UIF even if later set |
| wait_outcome |0 not started,1 UIF ready within budget,2 timing guard rejected,3 fault,4 stalled clock,5 independent read cap |

Failure2/4/5 also covers a disabled timing source; inspect dwt_ctrl and elapsed
cycles. The user subsequently authorized bounded UIF polling: UG is issued once,
then the shared production wait samples SR inside the remaining ORIGINAL pair-stage
budget. Neither wheel receives a fresh1ms deadline. Delayed UIF is accepted only
within that budget; missing or late UIF fails with EN low. UIF failure3 with outcome2
means the flag was still clear when the timing guard rejected the wait. A flag set
after the deadline yields failure4, uif_confirmed=1 but commit_ok=0. For commit failure
the saved stage observation follows EN inhibit. No HAL delay, UG retry, IRQ masking,
UIF bypass or increased1ms limit. Stalled clocks and an independent finite read cap
also terminate waiting. Fatal handling can interrupt the wait and never waits for UIF.
The image manifest now checks that the diagnostic symbol is retained in the ELF.

motorTask now has1024 bytes of stack: static G0 call-chain usage with the shared wait
is528 bytes before exception/context overhead, exceeding the old512-byte allocation.
This is a stack-capacity correction, not a timing-limit change or runtime headroom proof.

For a clean failure report send the entire struct (or at least valid, stage,
failure, wheel, commit_attempted, uif_sampled/uif_confirmed, timer_sr_after_ug,
stage_elapsed_cycles, commit_elapsed_cycles, budget_cycles and dwt_ctrl).
Reset clears the snapshot, so record it before resetting or loading another image.

### Capture steps

1. Physically remove motor power. Keep only the necessary MCU/logic power.
2. In VS Code select the debug configuration "F407: G0 test firmware (motor power OFF)"
   and press F5. It builds, flashes and debugs build/G0/Robot_v2.elf.
   Loading/debugging is a separate user operation; the builder does not do it.
3. Run to allow initialization, then Suspend while the probe is idle. Inspect
   `g0Probe.state` (0=WAIT), `g0Probe.arm` (0), `g0Probe.run_fault` (0).
   If startup is in Error_Handler, resolve it before arming; do not bypass checks.
4. With motor power still removed, leave `g0Probe.run_fault=0` and explicitly write
   `g0Probe.arm=0x47303031` in the debugger. This is a manual G0-only arm command.
5. Start analyzer recording BEFORE resuming the MCU. As an initial setting, use
   all8 channels,2MS/s if available, and5s capture: sample spacing0.5us gives200
   samples per nominal100us PWM period. Verify the actual selected rate and that
   data were not dropped. These numbers are sampling arithmetic, not a claim of
   the clone's calibration/trigger capability.
6. Resume (F5 in VS Code) and let the one-shot finish, without breakpoints or halts during
   the timing capture. Then inspect `g0Probe.state=2` (DONE), `step=10`, `arm=0`,
   `last_result=0` (HW_OK). All four EN should be Low at the end of the trace.
7. Save the raw capture (for example `.sr` if your program supports it), plus
   channel mapping, sample rate and the manifest/ELF hash. A screenshot alone may
   not retain enough information for uncertainty and per-stage timing analysis.

The pattern starts at arm consumption, nominally one step every100ms:

| Step / nominal time | Both-wheel request, unless noted |
|---------------------|-----------------------------------|
| 0 / 0ms | DISABLED |
| 1 /100ms | Forward20% |
| 2 /200ms | BRAKE |
| 3 /300ms | Identical BRAKE, no output interruption expected |
| 4 /400ms | Reverse30% |
| 5 /500ms | Forward40% |
| 6 /600ms | Left forward20%, right DISABLED |
| 7 /700ms | DISABLED |
| 8 /800ms | Forward20% |
| 9 /900ms | Reverse20% |
|10 /1000ms | DISABLED and DONE |

It does not repeat; reset is required for another run. Clearing arm during RUN
requests DISABLED and ABORTED at the next owner poll. A detected poll gap >250ms
or total run >2000ms yields DISABLED/FAILED. These checks require tick/task progress
and are NOT independent watchdog/hang protection. This image must not be used with
motor power attached. DWT/internal timestamps do not measure physical tL/tR.

## Second capture: optional explicit fault injection

After reviewing the first capture, reset to idle and repeat with
`g0Probe.run_fault=1` BEFORE arming. At step10 the probe requests BRAKE and calls
real fatal disable immediately after the first (left TIM1) safe commit, before
waiting for TIM3. Expected outcome: all PD0–PD3 Low, no re-enable, firmware in its
non-returning fault halt; `g0Probe.state=5` (FAULT_PENDING) is retained. This halt is
intentional. Reset is needed afterward; the probe does not auto-arm after reset.
The hook exists only in the test image; symbol checks exclude it from normal.

## What this can and cannot close

Use [the measurement record](../../specs/001-safe-motor-control/measurements/t016-g0.md)
to evaluate actual EN/PWM edges and uncertainty, not debugger labels or CCR writes.
Record all applicable inhibit/commit/enable stages. Repeated BRAKE has no new edge;
do not fabricate a timing difference. This pattern does not yet inject artificial
target scheduling overload, right-first commit order, or verify powered conditions.
T016 remains open until adequate real captures are assessed; this image alone does
not close it. Full production state/STOP/lease/fault acceptance remains later work.
