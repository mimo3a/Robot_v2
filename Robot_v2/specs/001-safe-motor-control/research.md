# Research: Sichere Motorsteuerung für Robot V2

Date: 2026-11-01. Repository review revised the execution order. Existing protocol settings remain the baseline; D-WDG200 ms and D-SKEW1 ms are approved targets awaiting implementation/measurement; IWDG32/79 remains a candidate. Only D-RATE alternative and G1 proposal remain unapproved.

## 1. Platform and ownership

**Decision**: Retain HAL/CMSIS-RTOS2. Use one 10 ms control task, a lower-priority bounded
communication task, and minimal fatal disable independent of scheduling.
**Rationale**: Existing main.c owns both PWM timers and one sampled encoder. Blocking UART
messages every 500 ms cannot satisfy 200 ms status reporting. No additional RTOS/framework is
needed. **Alternatives considered**: Linux-based local shutdown, multiple peripheral writers,
and an RTOS replacement add risk or scope.

## 2. Hardware map and evidence levels

**Decision**: TIM2 CH1 PA15 / CH2 PB3 for left, TIM4 CH1 PB6 / CH2 PB7 for right. Retain the
existing motor PWM/enable map. The maintainer reports right connected/tested and approximately
1320 counts/output revolution; left is planned and unconfirmed. Motors are JGB37-520 with one
BTS7960/IBT-2 full bridge each. Actual motor supply is unconfirmed; do not assume 12 V.
**Rationale**: ST's alternate-function table permits PA15/PB3 AF1 TIM2 and PB6/PB7 AF2 TIM4.
PA15/PB3 overlap JTAG/SWO roles, so select SWD-only and disable trace output on PB3. Maintain
PA13/PA14 SWD. Check board jumpers/loading and actual connector routing before wiring.
**Alternatives considered**: Reusing LED pins or inventing a second connected encoder is rejected.
Primary source: [ST STM32F407 datasheet, alternate-function mapping](https://www.st.com/resource/en/datasheet/stm32f407vg.pdf).
Repository evidence: Robot_v2/Robot_v2.ioc, Robot_v2/Core/Inc/main.h and timer MSP initialization.

## 3. Persistent brake is not static holding

**Decision**: Implement a persistent dynamic-brake electrical state. The maintainer explicitly
excluded active position holding. For a verified conventional IBT-2, both half bridges enabled
with both direction inputs low selects both low-side switches; disables instead turn outputs
off. Entry sequence: inhibit both, force both PWM outputs low, confirm low outputs have taken
effect, then enable both for brake. Leaving brake first inhibits, sets safe direction/PWM,
then enables. Timer preload/update semantics must prevent residual PWM pulses.
**Rationale**: This follows the BTS7960 chip truth table, conditional on module buffering and
wiring. It must not be described as guaranteed parking torque. Thermal shutdown, supply limits
and peak brake current require real module/load assessment; 60 seconds is only a functional
check, not proof of indefinite thermal suitability.
**Alternatives considered**: Coast violates user preference; reverse-drive braking and a
position/current controller change the requirement and are excluded.
Primary source: [Infineon BTS7960 datasheet, control truth table and protection/thermal sections](https://www.infineon.com/assets/row/public/documents/10/57/infineon-bts7960-ds-en.pdf).
Governance resolution: the maintainer explicitly approved constitution v2.0.0, which now distinguishes persistent normal BRAKE from reset/fault/drive-expiry DISABLED. The former E-001 exception is superseded; no deviation remains.

## 4. Counter width, wrap and observability

**Decision**: TIM2 free-running 32-bit left; TIM4 free-running 16-bit right, both quadrature.
Use width-aware unsigned modular difference and signed 64-bit positions. Positive means wheel
rotation producing robot forward travel; polarity is independently calibrated per wheel.
Initial engineering operating envelope is <=100,000 decoded counts/second per encoder,
sampling every 10 ms with maximum accepted gap 20 ms. These are design limits to verify on
hardware, not measurements. At that limit, 20 ms implies <=2000 counts, below TIM4 half range
32768 (and TIM2 half range). If actual maximum edge rate exceeds the envelope, revise the
sampling design before powered runs. Do not use the approximate 1320 as an exact universal scale.
**Rationale**: Endpoint differences cannot reveal multiple missed wraps. A proven physical
edge bound and scheduling-gap checks are needed. Mark continuity invalid after a missed bound;
keep raw counts and require explicit reinitialization to re-establish relative position.
A stationary or disconnected encoder may produce identical counter values. Validity denotes
successful timely capture within the verified envelope, not guaranteed cable health. Reject
known capture failures; do not fabricate universal disconnect detection.
**Alternatives considered**: Simply testing the modular delta or using volatile as a coherent
snapshot is insufficient. Motor stall/cable fault inference from speed is a separate feature.

## 5. Commands, freshness and transport

**Decision**: USART2 PA2/PA3 at 115200 8N1, 3.3 V TTL for a bench peer, not an assumed Pi link.
CRC-protected bounded ASCII lines keep test tooling simple. Use a 128-bit hardware-RNG boot
nonce, explicit open/ack session, monotonic sequence, and MCU-issued one-use challenge tokens
valid for 100 ms on the MCU clock. This rejects previously unseen delayed moves without clock
synchronization. STOP invalidates pending movement records; MOVEs with a lower sequence are refused.
**Rationale**: A sequence alone rejects duplicates but not a delayed previously unseen command.
Boot/session IDs prevent replay across restarts. Enable RNG in CubeMX; failed RNG initialization,
health checks or nonce generation leaves the system disabled. Nonces are freshness mechanisms,
not authentication. Physical trusted bench access is the threat model.
**Alternatives considered**: USB Host CDC is initialized but not a proven Pi transport; full
network stacks/navigation frameworks exceed this feature. Sender timestamps alone require an
additional clock-sync design. Fixed-size binary framing is possible but less inspectable here.

## 6. Faults, scheduling and memory

**Decision**: Fatal fault latch and direct GPIOD enable reset before any diagnostic work; cover
Error_Handler, applicable CPU faults, allocation/startup failures, assert/stack-overflow hooks.
Do not call RTOS/HAL delays from fatal handlers. Check peripheral clocks before register access.
Fault latch can only be cleared by restart in the first implementation (allowed by FR-009).
**Rationale**: Existing CPU faults/configASSERT only halt; osThreadNew results are unchecked.
A returning task must never re-enable after a fatal ISR; fault latch check plus output writes
need a short atomic section, with non-returning fatal handlers and fault-priority override.
**Alternatives considered**: Queued fatal disable or UART-first reporting depends on components
that may already have failed. Static buffers and startup-only resource creation avoid recurring
allocation jitter. Budget and verification gates are in plan.md and quickstart.md.

## Remaining physical acceptance gates (not unresolved design choices)

- Confirm motor supply and module/buffer wiring, voltage compatibility and continuous ratings.
- Verify actual left encoder connection/function, both signal levels and maximum decoded rates.
- Confirm low-side brake truth table at actual module outputs with current-limited supply.
- Verify reset pull-downs, independent motor-power removal, thermal limits and fault behavior.
- Validate resource budgets, timing under USB/UART load, and target build/regeneration.

No hardware tests, firmware builds or source modifications were performed during planning.

## 7. Review corrections: bandwidth and atomic acceptance

**Decision**: Publish complete telemetry at 10 Hz and renew MOVE at 10 Hz (Owner decision 2026-12-16: movement tickets (TICKET/GRANT) are removed; see contracts/motor-link.md, section "no movement tickets".). Reserve <=480 wire bytes per snapshot and <=210 per ACK/GRANT pair including optional CR: normal <=6900 bytes/s plus <=1000 bytes/s bounded auxiliary traffic, total <=7900 against design budget 8000 and 11520-byte/s physical capacity. Confirm exact encoded maxima and burst deadlines during implementation.
**Rationale**: Earlier 20 Hz telemetry plus 20 Hz ACK/GRANT traffic could exceed the selected UART capacity. The 100 ms publication period retains the <=200 ms operational feedback requirement.
**Alternatives considered**: Higher baud or binary compression are unnecessary for the current scope if bounded output scheduling meets measured deadlines.
**Decision**: Control alone owns all semantic protocol state. Parser events carry full-frame receipt time; control rejects queue age >100 ms, atomically accepts paired demand/sequence/lease, then queues ACK. CRC-valid but semantically invalid events do not mutate accepted state.
**Rationale**: This removes parser/control races and defines command acceptance as one event rather than separate validation and lease updates.


## 8. Current repository review and remaining decisions

Both referenced commits exist; STM32 sources are under Robot_v2/ relative to Git root. Feature
artifacts and .specify are under that project too, not missing. README.md at Git root is old
L298N guidance; Robot_v2/BTS7960_WIRING.md also conflicts with present code. Fix documentation
before the next hardware connection; see review.md for the exact evidence table.

**Decision**: Preserve current PWM/maps and prior user-reported rotation; prioritize TIM2 left
manual capture before RNG/handshake. Do not close entire safety tasks for existing Error_Handler.
**Rationale**: The current firmware has one encoder path, disabled/coast Stop functions and
blocking UART, not the specified command/BRAKE system. Baseline is useful evidence, not completion.
**Alternatives considered**: A full protocol foundation before hardware diagnostics adds no
value to manually verifying the second encoder and delays the nearest independently useful step.

**Approved D-WDG**: all four EN PD0-PD3 Low <=200 ms from last healthy completed control cycle (including normal DISABLED), including IWDG expiry/reset-to-output delay. Refresh only at the end of the same proven healthy cycle. IWDG32/79 is only a candidate; prove actual LSI bounds, startup/refresh minimum and maximum shutdown. Emergency inhibit never waits for timer sync.

**Pending D-RATE alternative**: At 20 Hz MOVE and 10 Hz telemetry, conservative traffic is
4800+4200+1000=10000 B/s, exceeding the existing 8000 B/s budget. Retain current 10 Hz MOVE and
500 ms lease and measure the full exchange before proposing a change. (The ticket-age concern
was removed with movement tickets on 2026-12-16; this estimate still counts GRANT bytes.)

**Approved D-SKEW / pending D-GATE**: physical output skew <=1 ms is approved and must be measured, not inferred from register writes. It does not guarantee mechanical simultaneity. Keep complete
G2 acceptance for the full two-encoder system; a separate limited open-loop G1 needs explicit
agreement and does not close encoder-dependent requirements. Host/non-powered work can proceed.
Repeat scheduling/diagnostic/electrical timing measurements after powered release under real
motor interference and load. These decisions are carried consistently in spec/plan/contracts/tasks.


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
Без трасс физические задачи остаются открытыми. D-RATE20 Hz и G1 по-прежнему не утверждены;
10 Hz MOVE/telemetry, open ticket 100 ms, lease 500 ms и полный G2 сохраняются.

## E-UIF-20261102: authorized bounded peripheral polling

Affected rule: Constitution II prohibits busy loops in control paths. The maintainer
explicitly directed on2026-11-02 that immediate UIF confirmation be replaced by a
bounded wait inside the remaining original1ms pair-stage budget, preserving fatal
disable and without resetting the start for each wheel. This user instruction
authorizes this narrow exception, not a general relaxation of control-loop timing.

Scope: only post-UG peripheral confirmation in shared robot_hw_wait_uif. Risks:
control CPU occupancy and increased call-stack depth. Compensation: same DWT
deadline across both wheels, no IRQ mask/HAL delay/RTOS lock, per-sample fatal and
time checks, disabled outputs throughout staging, fail closed on absent/late UIF,
counter stall and finite read cap, and motorTask stack1024B after static analysis.
The first-failure diagnostic is retained. Runtime stack/heap and physical timing
remain separate acceptance gates. No watchdog completion or powered release claim.

Evidence: ST confirmed the immediate-check problem in
[driver issue31](https://github.com/STMicroelectronics/stm32f4xx-hal-driver/issues/31).
Their [HAL initialization fix](https://github.com/STMicroelectronics/stm32f4xx-hal-driver/commit/43edf38f6974481fea9692afc5afc06f060d6df7)
uses URS handling; this project instead keeps required UIF confirmation and does
not patch vendor code. Exact CPU-cycle propagation delay is not specified here.
Remove the exception when a validated non-polling confirmation mechanism replaces
it, or when the maintainer explicitly revises this requirement. Until then it is
limited to this bounded port handshake; other busy-wait control paths stay prohibited.
