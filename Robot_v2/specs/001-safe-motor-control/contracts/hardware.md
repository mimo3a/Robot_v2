# Contract: Hardware Mapping and Acceptance

## Evidence levels

| Function | Assignment | Evidence |
|----------|------------|----------|
| Left encoder A/C1 | PA15 AF1 TIM2_CH1 | Configured in T006; maintainer reports connection and manual counting; manual T010 procedure confirmed by user |
| Left encoder B/C2 | PB3 AF1 TIM2_CH2 | Same user-reported connection; shares JTAG/SWO role, disable JTAG/trace and keep SWD |
| Right encoder A/C1 | PB6 AF2 TIM4_CH1 | Maintainer reports connected and tested |
| Right encoder B/C2 | PB7 AF2 TIM4_CH2 | Maintainer reports connected and tested |
| Right motor RPWM / LPWM | PB0 / PB1, TIM3 CH3 / CH4 | Code/ioc plus maintainer reports tested motor; recheck wiring for new bench run |
| Right motor R_EN / L_EN | PD0 / PD1 | Code/ioc plus maintainer reports tested motor; preserve side assignment |
| Left motor RPWM / LPWM | PE9 / PE11, TIM1 CH1 / CH2 | Code/ioc plus maintainer reports tested motor; preserve side assignment |
| Left motor R_EN / L_EN | PD2 / PD3 | Code/ioc plus maintainer reports tested motor; preserve side assignment |
| Bench UART TX / RX | PA2 / PA3, USART2 | Configured baseline; adapter wiring to be verified |

Two BTS7960/IBT-2 full-bridge modules, one per JGB37-520 motor, confirmed by maintainer.
Latest maintainer-reported manual forward output-wheel revolution: raw delta left +1322,
right -1320. These are independent approximate measurements, not exact universal scales;
software signs left +1/right -1 make robot-forward positive. See validation.md T010
for method, user confirmations and evidence limits. Maximum decoded rates
are not established by these observations. Motor supply discussed as12 V but actual
voltage not confirmed.

The user explicitly clarified that forward rotation increases the left raw counter
and decreases the right raw counter. Motor-power-off, reverse direction and
simultaneous independent counting checks were confirmed by the user; T010 is closed.
This is manual functional evidence, not maximum-rate or powered-system acceptance.

## Required configuration changes

TIM2 encoder quadrature was added in T006 with32-bit reload0xFFFFFFFF, prescaler0; retain TIM4 16-bit
reload 0xFFFF and filter baseline initially, validate both filters at required edge rate.
Use SWD only on PA13/PA14; no JTAG or SWO on PA15/PB3. Add pins to ioc and regenerate HAL/MSP
initialization. Ensure source generation preserves application USER CODE and new module build
inclusion. For the later command-interface phase, enable hardware RNG and USART2 RX/TX interrupts through ioc. They are not prerequisites for TIM2/manual encoder or G0 output/fault checks. Check IRQ priorities
against FreeRTOS configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY=5 if using RTOS calls from ISRs.

PWM baseline clocks give TIM1 168 MHz/(167+1)/(99+1) and TIM3 84 MHz/(83+1)/(99+1), both 10 kHz.
Use zero duty on inactive direction, range 0..100 percent; at 100 percent compare ARR+1 must
be representable. Do not simply assume compare=ARR means exactly 100 percent. Check timer
preload/update behavior and real outputs during inhibit/direction transitions.

## Electrical state contract (conditional on verified conventional module wiring)

Implementation status T014: shared robot_hardware.c plus private robot_hw_stm32.c port
implement inhibit/zero-commit/enable. Host tests use the same staging code with
fake peripherals;15 hardware cases pass. The STM32 port forces EGR.UG and requires
UIF after DSB using bounded polling in the remaining shared1ms stage budget;
failure inhibits both. The deadline is never restarted per wheel, IRQs stay enabled,
and fatal inhibit bypasses the wait. UG resets timer phase.
GPIO/timer initialization and10kHz settings remain unchanged. T015 now calls checked
hardware init from motorTask and initializes control in INIT_DISABLED, without
automatic STOP/MOVE or production set_ready. STOP/readiness are host-tested using
the real control/hardware modules. Minimal fatal latch/inhibit exists, but complete CPU/
startup/assert hooks remain T019. All physical timing/braking gates still apply.

| Mode | Both enables | RPWM | LPWM |
|------|--------------|------|------|
| DISABLED | Low | Low | Low |
| FORWARD | High | Duty | Low |
| REVERSE | High | Low | Duty |
| BRAKE | High | Low | Low |

FORWARD/REVERSE physical polarity is independently calibrated per motor. BRAKE connects both
motor terminals through low sides; this is persistent dynamic braking, not active position
control. Never use both high direction inputs or reverse propulsion as a braking shortcut.
Exception (owner decision 2026-12-16, T032): a new duty in the SAME direction (FORWARD to
FORWARD or REVERSE to REVERSE, other wheel unchanged or also same direction) is applied with
EN kept high: write the new duty to the active input, 0 to the other, commit with the bounded
forced update. Every other change keeps the inhibit -> safe commit -> enable order below.
Inhibit -> force safe outputs -> observe committed timer state -> enable; fault inhibit always
wins. Fatal disable uses direct enable reset first, guarded by enabled peripheral clock; no
blocking, locks, tick or scheduler dependency. No firmware can promise GPIO shutdown after
arbitrary power/clock damage; reset pull-downs and independent power removal are required.

## Before any powered motor acceptance

Confirm actual supply with a measurement; confirm motor voltage rating and module wiring,
input-buffer logic compatibility, common ground, encoder output electrical levels/pull-ups,
module cooling and peak braking-current limits. Do not copy generic IBT-2 pin names as proof
of board circuitry. Verify both enable inputs externally pulled low through reset, and separate
motor supply from MCU logic rail. Inspect Discovery board routing/jumpers for PA15/PB3 loading.
Update Robot_v2/BTS7960_WIRING.md to this evidence-labelled map before using it as test instructions.

Verify left by hand first; calibrate both signs; count repeated full output revolutions per
wheel. Establish maximum decoded edge rate from encoder/motor data and measurement; design
limit is 100000 counts/s per wheel and maximum sample gap 20 ms, not a claimed measured rating.
If these cannot be established, motor acceptance remains blocked while host/non-powered tests
can proceed. Encoder wiring removal may be indistinguishable from stillness; do not claim
universal cable-disconnect detection.

Verify actual BRAKE mode with current-limited supply and instrumentation before coupled load.
Check temperatures and currents at the specified worst-case operating/load envelope, including
repeated deceleration and prolonged brake state. Unknown module continuous ratings or an
unvalidated load prevent claiming indefinite brake suitability; a 60-second test alone is not
thermal qualification. Stop tests immediately upon exceeding documented component limits.


## Review decisions and gates

Repository paths are Git-root-relative: STM32 code/config under Robot_v2/, feature documents
under Robot_v2/specs/001-safe-motor-control/. Git-root README.md was updated in T003; L298N is now explicitly historical.
Robot_v2/BTS7960_WIRING.md was reconciled with current code/ioc in T002, with explicit planned-vs-tested labels and no new hardware acceptance claim. The root README now describes the current baseline with links to wiring/review/validation; neither documentation update claims new physical acceptance.

Current Motor_Stop/LeftMotor_Stop disable EN, not BRAKE. Preserve the verified PWM hardware;
new BRAKE needs distinct implementation and measurement. LEFT_MOTOR_TEST stays 0 in a normal
build. PA15/PB3 are configured left inputs with user-reported manual counts; right ~1320 is not an automatic left scale (latest left report ~1322).

Pair acceptance is atomic in software; TIM1 and TIM3 output commits need not be simultaneous.
D-SKEW is approved: physical PWM/EN application skew <=1 ms, verified by real output traces before final acceptance; software register timing or wheel mechanics is not a substitute. Keep preload
safe-state commit checks; CCR=0 followed immediately by EN is not sufficient evidence.

### T016 implementation boundary and measurement

`robot_hw_apply_pair` copies and validates both requests before normal writes;
its result represents whole-pair software/hardware-stage success, not a measured
tL/tR certificate. Session/ticket/sequence atomic acceptance remains the later
control dispatcher responsibility. Invalid pairs cause no partial normal application.

Inhibit and enable each use a single GPIOD BSRR write covering the requested wheel
EN pairs. Timer commits remain interruptible and individually checked; fatal
inhibit is never queued behind a timer pair, timing-source check or stage budget.
The core now guards each write/commit stage and the pre-enable boundary against
an internal1000us execution budget. A detected overrun returns COMMIT_FAILED with
all EN low and requires reinitialization. It cannot undo a late output edge or
establish the physical1ms requirement, even when a model test passes.

The STM32 guard uses DWT.CYCCNT, checked live during init, without resetting its
count or enabling SWO/TPIU/pin functions; PB3 remains TIM2. At168MHz the budget is
168000 cycles. Unsigned subtraction handles one wrap provided a stage is shorter
than a full counter period (~25.6s). Debugger halts/stopped counters and full-wrap
stalls are not covered by this guard; independent watchdog/hang acceptance is still
open. No IRQ mask is added around paired commits, so the guard does not require
delaying fatal handling for a synchronized update.

Real tL/tR definitions remain FR-016: the first complete new PWM period or
mode-establishing EN edge, checking applicable inhibit/commit/enable stages.
For each EN pair use the later edge; constant/no-change stages require justified
N/A or conservative bounds, not fabricated timestamps. See
[G0 capture procedure](../measurements/t016-g0.md). No trace has been collected;
T016 remains open. Normal INIT_DISABLED firmware cannot stimulate these tests.
A separate ROBOT_G0_PAIR_PROBE=1 image now supplies fixed, manually armed G0 stimuli
from motorTask, with a test-only first-commit fatal hook. Normal-image symbols are
checked absent. This is not a production readiness bypass or powered test release;
the test image has not been flashed/physically assessed. See Tests/target/G0_PAIR_PROBE.md.

G0: motor supply physically removed; UART/RNG not required for manual encoder, EN, PWM and
fatal-disable observation. Physical checks require actual equipment and results.
G2: existing full powered acceptance prerequisites above remain mandatory, including both
encoders. G1 below is approved for the first motor runs only and never replaces G2.
Encoder-dependent modes must never rely on unverified/invalid feedback.

### G1: first motor runs (D-GATE, approved by the owner 2026-12-24)

G1 is used only for the first runs in T045 and the measurements in T046. It allows no run by
itself: the checks before power (T044) must be done and recorded first.

| Item | Rule |
|------|------|
| Supply | Laboratory supply with current limit. Voltage: the measured motor rating, never higher (12 V was discussed, T044 must confirm it) |
| Current limit | Start at 1 A |
| Robot | Fixed in place, wheels in the air and free to turn |
| Wheels | One wheel at a time. The other driver has no motor supply (B+ disconnected) and gets 0 % |
| Duty | Start at 10 %, never above 20 % |
| Time | At most 2 s of driving per run |
| Power switch | A switch for the motor supply is within reach. One hand stays at it during each run |
| Firmware | Normal image, preset Debug. **For T046 only** also the Measure image (owner decision 2026-12-26, see below). Never Release, G0 or FaultInject |
| Debugger | No debug session: a halted program can leave PWM on, and the debugger also stops the watchdog |
| Encoders | Only observed. No mode may depend on them |

**Measure image in T046 (approved by the owner 2026-12-26).** All other rules of the table stay
the same. Reason: T046 must measure time, memory and UART losses while a motor runs. Checked
before the approval was used: the compiled code of the control, hardware output, encoder,
session, parser and telemetry files is the same in both images. Only robot_link_service.c and
main.c differ, by calls that count time, bytes and lines. The memory check runs after the
watchdog refresh, so a hang there is still caught by the watchdog.
Flash the image and read its results only with the motor supply switched off. Read them with
Tools/read_load_measure.py, which does not stop the program. After T046 flash the normal image.
load-check, link-check and self-test still need the motor supply off. With power use only
load-move, lease-move, move, stop and status.

The values 1 A, 10-20 % and 2 s are careful starting values, not measured limits. If the motor
does not start, raise only one value at a time, in small steps, and write down the result
before the next step. More than 20 % or more than 2 s needs a new owner decision here.
load-move and lease-move refuse more than 20 %, more than 2000 ms or two wheels, without exception.
motor_bench.py move refuses more than 20 % or 2000 ms. The flag --above-g1-limits switches this
check off and needs a new owner decision first. The firmware itself does not enforce the G1
limits, and move does not check that only one wheel is used. The person at the bench must
still read each command before it is sent.

Switch the motor supply off at once when: the wheel turns before a command, turns the wrong way
or does not stop; the supply reaches its current limit; something smells, smokes or gets too
hot to touch; the board resets or the link is lost. Find the cause before the next run.

Order for each wheel: outputs off (DISABLED) with supply on, wheel must stand still; forward
10 %; STOP (BRAKE); reverse 10 %; STOP. Only then other duty values up to 20 %.

G1 closes no acceptance criterion (SC) and is not proof of heat limits, full load or both
wheels together. That stays in G2.

D-WDG is approved as a <=200 ms total target to all four EN PD0-PD3 Low from the last completed healthy control cycle, including normal DISABLED; IWDG32/79 remains a candidate pending LSI/startup/shutdown checks. No emergency inhibit waits for pair/timer synchronization.
Repeat electrical deadline/load tests after powered approval under actual running-motor noise;
non-powered timing results alone do not close powered operation acceptance.


### Согласованные D-WDG / D-SKEW

Пользователь утвердил целевые требования FR-015/SC-009 и FR-016/SC-010, не результаты тестов.
Все EN PD0–PD3 должны фактически стать и удерживаться Low в пределах 200 ms от последнего
завершённого исправного control cycle, включая штатный DISABLED. Refresh разрешён только
при таком прогрессе в конце того же цикла; безусловный feed из другой задачи/ISR запрещён.
В 200 ms включены timeout IWDG и задержка до реального снятия EN. При reset внешние
pull-downs удерживают все EN Low; автоматический возврат DRIVE/BRAKE запрещён.
Emergency disable имеет приоритет и не ждёт согласованного обновления TIM1/TIM3.

При принятом парном изменении максимум физического skew <=1 ms на реальных PWM/EN сигналах,
не на timestamps записей CCR и не на механике колёс. tL/tR определены в spec FR-016;
проверять применимые парные стадии inhibit/commit/enable, а fault прерывает staging немедленно.
Текущая цель реакции <=100 ms после принятого STOP/команды и detected fatal fault остаётся;
новая 200 ms цель относится к потере прогресса, а не ослабляет прежнюю границу.

IWDG prescaler32/reload79 остаётся кандидатом. Перед выбором проверить применимый LSI
min/max, минимальное окно startup/refresh и максимальное expiry+reset+EN-disable. Расчёт
54.47–150.59 ms для LSI17–47 kHz и проектный post-expiry бюджет20 ms — расчёт кандидата,
не измерение и не отдельные утверждённые пользователем настройки. IWDG запускается до первого
DRIVE/BRAKE; ранние G0 диагностики не требуют протокола/RNG. Обычная сборка не freeze IWDG
при debugger halt; отдельный freeze debug profile допустим только без motor power.

Приёмка: control-task freeze, IRQ-off, missing refresh, штатный DISABLED, reset/boot,
output skew и fault-during-staging; host/G0, затем повтор в разрешённом powered/load режиме.
Без трасс физические задачи остаются открытыми. D-RATE20 Hz по-прежнему не утверждён; G1 утверждён 2026-12-24 (contracts/hardware.md, раздел G1);
10 Hz MOVE/telemetry, ticket100 ms, lease500 ms и полный G2 сохраняются.
