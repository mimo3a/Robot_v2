# Quickstart Validation: Sichere Motorsteuerung für Robot V2

This guide includes future feature validation. T007/T008 implement the portable encoder module, checked dual encoder start,10ms nominal sampling and a paired debugger snapshot. T009 passed14/14 host tests and a full Debug rebuild of current generated sources without warning/error diagnostics; no fresh CubeMX generation was performed (regeneration-survival remains T042). T010 is complete by user-confirmed manual checks without motor power: approximately +1322 left/-1320 right raw counts per forward revolution, reverse directions and simultaneous independent counting. Maximum-rate bounds and powered acceptance remain unverified. Robot_v2/Tools/motor_bench.py and production motor/protocol implementations remain planned. See validation.md and Robot_v2/Tests/README.md for current evidence.
Use the feature branch 001-safe-motor-control. Motor power stays disconnected until the applicable approved electrical gate; section 3 is the full G2. The limited G1 for the first motor runs is in contracts/hardware.md, section G1.

T015 implements STOP/readiness and connects disabled-only initialization from main. Production stays INIT_DISABLED until protection/link readiness is complete; no automatic STOP/MOVE is sent. Host suite:38 PASS (9 control +15 hardware +13 encoder +smoke),8 later MOVE/link/priority cases explicitly RED,46 total. Four changed target sources compile and scratch main-call linkage passes; fresh headless CubeIDE rebuild was not established. Model traces do not establish physical braking, current/thermal behavior or1ms skew; target and powered checks remain open.

## 1. Build and host checks

Prerequisites: the firmware tools from Robot_v2/BUILD.md, C11 host compiler
and CMake/CTest for the planned portable harness, Python 3 with pyserial for the planned bench
peer, a 3.3 V TTL UART adapter, debugger and logic analyzer. The firmware and Tests are two
separate CMake projects.

After those deliverables are implemented, from Git root C:/RaspberryPI/Robot_v2 run:

```powershell
cmake -S Robot_v2/Tests -B Robot_v2/Tests/build
cmake --build Robot_v2/Tests/build --config Debug
ctest --test-dir Robot_v2/Tests/build -C Debug --output-on-failure
python Robot_v2/Tools/motor_bench.py --help
```

Expected: host tests cover startup/STOP/fatal priority, two-wheel validation, stale sessions and
open tickets, timeout arithmetic including uint32 tick wrap, counter wrap for 16/32 bits, independent
signs, discontinuity after >20 ms gap, invalid/partial protocol frames, STOP queue dominance,
64-bit position overflow and snapshot consistency. No tests energize hardware.

Build Debug with Robot_v2/build.ps1; inspect actual compiler output and linker map. No added warnings
in project-owned sources, no undefined/missing module references, flash/RAM within linker limits.
Record image identifier, toolchain version, free RTOS heap and stack high-water marks. Target
budgets: >=25% unused stack per task at peak and >=2 KiB free RTOS heap. Unavailable tooling
means unbuilt, not passed. Existing compiler shim presence alone is not a successful build.

Regenerate once from Robot_v2/Robot_v2.ioc and rebuild to confirm TIM2/RNG/UART IRQ and application code
survive. Review diff: custom generated-file edits only in USER CODE, vendor files unchanged.

## 2. Non-powered target checks

T016 preparation now has an internal stage-time guard,30 passing hardware and6
passing G0 probe host cases (full suite59 PASS/8 future-control RED). Physical skew remains UNRUN:
use [the G0 measurement record](measurements/t016-g0.md) for channels, definitions
and evidence fields. A separate manually armed G0 ELF is built; use the
[G0 build/capture guide](../../Tests/target/G0_PAIR_PROBE.md). Normal INIT_DISABLED
firmware does not generate transitions. Neither image has been flashed by the agent.
Internal DWT timestamps and host traces cannot close the1ms signal requirement.

Keep motor supply physically removed. Flash the reviewed image using the existing Debug
launch/IDE. Observe enables on startup/reset and injected startup/CPU/assert faults; they must
remain/become low, with no dependency on UART or scheduler. Validate pulse widths with a logic
analyzer rather than status labels. Record the event and electrical transition timestamps. Fatal handlers disable first and best-effort record a debugger-readable reason without waiting; after the non-returning halt no UART report is required. Normal operational state transitions still require <=200 ms feedback.

Verify [hardware contract](contracts/hardware.md): left PA15/PB3 with SWD-only/no SWO; right
PB6/PB7. Left connection is unconfirmed until this check passes. Rotate wheels separately and
simultaneously by hand. Verify independent signs/counts; right should reproduce approximately
1320 counts/output revolution under recorded counting method. Measure left independently.
Missing/unverified capture must appear invalid; zero count must not be called proven standstill.

For the current T008 debugger view, use `encoderSnapshot` and
`encoderSnapshotSequence` in main.c. Accept a snapshot only if the sequence read
before/after is equal and even. Raw registers are `raw_left` (TIM2) and `raw_right`
(TIM4); per-wheel module state and validity are in `left`/`right`. Published age
is relative to `captured_tick_ms`; account for elapsed time when observing later.
Left hardware and both rate bounds are intentionally unverified, so position
continuity is currently invalid. Right sign remains -1; left +1 is provisional.
Do not enable evidence flags without the corresponding physical verification.

Connect UART adapter TX -> PA3, RX <- PA2, common ground with verified 3.3 V levels. Use
[link contract](contracts/motor-link.md) for framing/handshake/sequence rules. Bench tool (T034):

```powershell
python -m pip install -r Robot_v2/Tools/requirements.txt
python Robot_v2/Tools/motor_bench.py --port COM7 status
python Robot_v2/Tools/motor_bench.py --port COM7 self-test --no-motor-power
```

T035 link check (motor power removed; EN/PWM pins of the left wheel switch on for about
1 s; the program asks you to press RESET):

```powershell
python Robot_v2/Tools/motor_bench.py --port COM7 link-check --no-motor-power --with-reset
```

Without a board, `--sim <path of link_sim.exe>` (built by the host tests, target link_sim)
replaces `--port COM7` and runs the real firmware link code on the PC.

COM7 is an example; select the actual adapter. status never sends MOVE or STOP. self-test
runs in a deliberate exclusive session and tests protocol/fault injection with motor power
removed. It must clearly report missing target/harness support rather than invent results.

## 3. Powered-test release gate

Complete and record every prerequisite in contracts/hardware.md: measured supply (12 V not
assumed), motor/module voltage and peak/continuous current limits, encoder levels, both enable
pull-downs, independent power removal, left connection, max edge-rate bound, corrected wiring
guide, module brake truth table and current/thermal assessment. Secure robot or unload the
drivetrain. Start with limited supply current and supervised single-wheel tests.

If any prerequisite is unconfirmed, do not proceed to powered acceptance; host and non-powered
validation remain useful. This is a physical test prerequisite, not a request to guess hardware.

## 4. Motor and timing acceptance

Explicit-duration bench commands (implemented in T034):

```powershell
python Robot_v2/Tools/motor_bench.py --port COM7 move --left 10 --right 0 --duration-ms 1000
python Robot_v2/Tools/motor_bench.py --port COM7 stop --observe-ms 60000
```

move renews at 10 Hz with new sequence numbers and ends by STOP, not by silently holding its last MOVE.
An explicit STOP selects persistent BRAKE. The test peer must print that it remains electrically
braked after exit; loss of the peer does not release BRAKE. Independent power removal remains
available. Fault/reset disables. Never equate CLI success or ACK with measured stopped wheels.

| Coverage | Procedure | Required evidence |
|----------|-----------|-------------------|
| SC-001 | 20 power-ons and 20 resets with no MOVE/STOP; separate STOP-before-first-MOVE case | Disabled until readiness; valid explicit STOP after readiness selects BRAKE without a drive pulse; pre-ready commands rejected |
| SC-002 | 20 STOP, 20 detected fatal faults, 20 lost-command runs | Brake begins <=100 ms after STOP; fatal disable <=100 ms; lost-command disable <=600 ms from last accepted MOVE |
| SC-003 | Zero, signed extremes and beyond-range values, independent wheels | Pair atomic, zero wheel disabled, valid apply <=100 ms; rejected frames never refresh lease |
| SC-004 | 20 reconnects/resets, replay old frames and concurrent STOP/MOVE | No automatic resumption; STOP wins, only a MOVE with a higher sequence than the STOP can move |
| SC-005 | 20 direction changes per wheel; 20 STOP observations >=60 s each | No direction overlap, brake uninterrupted while healthy, fresh MOVE exits brake; 60 s is not thermal lifetime proof |
| SC-006 | Both directions/wraps per wheel, delayed/failed capture, independent rotation | Correct sign/delta; invalid/stale/continuity flags per wheel, no invented cable-health claims |
| SC-007 | Saturate UART/USB and pause/disconnect peer/diagnostics | <=200 ms state availability while control/communication/link remain operational; 100 ms publication at <=7900 total bytes/s including bounded auxiliary traffic; all electrical deadlines preserved |
| SC-008 | Before every powered run | Supply/wiring/independent removal evidence and actual motion vs brake state distinguished |

Test mathematical wrap with host vectors or non-powered debugger-controlled counter setup;
never alter a live driving timer counter for a wrap test. Half-range and multiple-wrap cases
must validate the operational-envelope rule, not pretend endpoint subtraction detects them.
For load testing, log control iteration duration (target <=2 ms), sample gaps, RX/TX overflows,
heap, stacks, actual currents/temperatures and electrical output timing. Overload fails the run;
it must not be reported as a passed deadline because a state message looked correct.

## 5. Result record and completion

Record build/commit, hardware revisions, supply measurement, wiring/sign calibration, maximum
edge-rate evidence, load/cooling conditions, expected/observed values, timestamps, instrument
traces and unrun cases. Separate host, target-only, test-source integration and later Pi results.
Implementation acceptance needs all FR/SC checks and hardware limits satisfied. This plan makes
no claim of safety certification, parking hold, exact wheel speed or proven braking distance.

## 6. Remediation verification

Verify constitution v2.0.0 alignment without E-001. Test STOP in READY before any MOVE; fresh MOVE leaves BRAKE, reconnect alone does not. Control alone commits protocol session/sequence/lease state: exercise parser/control interleavings, stale queued frames and STOP/MOVE in the same cycle, including a fault immediately before commit. ACK must not precede acceptance and invalid input must not mutate sequence or lease. Keep a framed event receipt timestamp and reject queue age >100 ms.

At maximum encoded widths including optional CR, measure the three-line snapshot <=480 bytes and the command reply <=210 bytes (ACK only). Ten of each per second use <=6900 bytes/s; auxiliary traffic is capped at 1000 bytes/s, for <=7900 combined. Verify normal traffic plus auxiliary bursts preserve <=200 ms complete snapshots and <=100 ms open-ticket lifetime; do not merely compare average baud rates. A burst test must show reserved response capacity and discarded/coalesced auxiliary messages rather than missing control deadlines.


## 7. Repository-review execution order and decisions

This guide describes future validation, not operations performed during plan revision. Git-root
paths include Robot_v2/; STM32/Spec Kit commands run within that subdirectory. All requested
spec/plan/constitution/contracts were found there; see review.md for availability and conflicts.

Before link/RNG work, preserve baseline commits 4958b85/f8b2e5f, correct
Robot_v2/BTS7960_WIRING.md and stale Git-root README.md, prepare TIM2 PA15/PB3 and perform
manual encoder G0 only when actual board access is available. LEFT_MOTOR_TEST stays 0 in a
normal build; retain existing motor maps/PWM and TIM6. Debugger capture does not require UART
protocol or successful nonce generation. Hardware-test checkboxes remain open without evidence.

Sections 1–2 are G0. Section 3 remains mandatory G2 for full powered system acceptance, including
both verified encoders/rate bounds. The limited open-loop G1 was
approved on 2026-12-24 for the first motor runs only (contracts/hardware.md, section G1).
It cannot close SC-001..SC-008 or permit modes that depend on an invalid encoder.

D-WDG is approved: <=200 ms from last completed healthy control cycle (including DISABLED) to actual Low of all PD0-PD3, inclusive of IWDG/reset/output latency; external pull-downs hold reset Low. Test task freeze, IRQ-off and missing refresh. IWDG32/79 stays a candidate until LSI/startup/minimum refresh and maximum disable are validated.
D-SKEW is approved: <=1 ms on actual paired PWM/EN output changes, not registers or mechanical wheel response. Fault disable does not wait for sync.
D-RATE: existing 10 Hz MOVE/telemetry and lease 500 ms remain unchanged (movement tickets removed
2026-12-16). Measure send-to-ACK latency, not just inter-MOVE interval. 20 Hz renewal would require
a new coordinated budget/format/rate decision; it is not implicitly enabled by test-tool examples.

Run non-powered scheduling/UART/fault/resource baseline first, then repeat the same timing and
resource checks with motors running only after applicable electrical release. Record EMI/error
and supply conditions; host/no-power timing does not establish powered timing. Thermal limits
must be established before load tests; a 60-second brake observation is not continuous-rating
proof. None of these future tests was executed in this revision.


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
10 Hz MOVE/telemetry, open ticket 100 ms, lease 500 ms и полный G2 сохраняются.
