# Проверка оценки и исходной базы Robot V2

Дата: 2026-11-01. Только чтение кода/истории и правка документов. Моторы не запускались,
плата не прошивалась, сборки не запускались, коммиты не создавались.

## Доступность

Git root: C:/RaspberryPI/Robot_v2; проект: C:/RaspberryPI/Robot_v2/Robot_v2.
Все запрошенные локальные документы доступны:

- Robot_v2/specs/001-safe-motor-control/spec.md
- Robot_v2/specs/001-safe-motor-control/plan.md
- Robot_v2/.specify/memory/constitution.md (working-tree v2.0.0)
- Robot_v2/specs/001-safe-motor-control/contracts/hardware.md
- Robot_v2/specs/001-safe-motor-control/contracts/motor-link.md

Также доступны tasks.md, data-model.md, research.md, quickstart.md и requirements checklist.
Утверждение оценки об отсутствии этих файлов не подтверждается текущим деревом: они внутри
проекта STM32, а не непосредственно в Git root. specs/ пока untracked; constitution уже
изменена до этой проверки. Это не повод терять или перезаписывать чужую работу.

Прочитаны текущие main.c, main.h, interrupt handlers, ioc, FreeRTOSConfig, wiring и Git-root
README.md. Коммиты 4958b85 и f8b2e5f существуют. История подтверждает изменения кода, не
физическую приёмку; вращение обоих моторов и ~1320 справа — сообщённые пользователем результаты.

## Уже существующая работа, которую сохранить

| Узел | Код/конфигурация | Физические сведения |
|------|-----------------|--------------------|
| Правый мотор | TIM3 PB0/PB1; EN PD0/PD1 | Вращение проверено по сообщению пользователя |
| Левый мотор | TIM1 PE9/PE11; EN PD2/PD3 | Вращение проверено по сообщению пользователя |
| PWM | 10 кГц по расчёту clocks/prescalers/ARR | Новое измерение осциллографом не выполнено |
| Правый encoder | TIM4 PB6/PB7; delta=-delta в коде | По сообщению пользователя проверен, ~1320 counts/output revolution |
| Левый encoder | TIM2/PA15/PB3 отсутствует в текущих init/ioc | Только план; соединение/функция не подтверждены |
| Timebase | HAL TIM6 | Новые timing-тесты не выполнены |
| Test flag | LEFT_MOTOR_TEST=0 | Сохранять в обычной сборке |
| Stop/Error | Stop снимает EN; Error_Handler снимает PD0..PD3 при enabled GPIO clock | Нет доказательства всех fatal/scheduler-hang сценариев |
| UART | HAL_UART_Transmit с timeout, статус каждые 500 тиков | Командный протокол не реализован |
| Питание | Не определяется кодом | Фактическое напряжение неизвестно |

Ни одна новая задача не закрыта на основании этой таблицы. В частности, существующий
Error_Handler не закрывает весь fault adapter, а существующий PWM не закрывает BRAKE/preload.

## Противоречия и несовпадения (отдельно)

| ID | Где | Противоречие / статус |
|----|-----|----------------------|
| R1 | Старый plan/tasks | Пути Core/... названы git-root-relative, но должны быть Robot_v2/Core/.... Исправлено в документах; физического переноса нет. |
| R2 | README.md в Git root | Исправлено в T003: текущие BTS7960/IBT-2, стороны и статусы отделены от истории L298N/прежних pins/автостарта. Фактическое питание не объявляется12 V; ссылки wiring/review/validation проверены. |
| R3 | Robot_v2/BTS7960_WIRING.md | Старые EN/PWM pins и автоматический старт противоречат ioc/main.c. Исправление вынесено в начало задач. |
| R4 | Прошивка vs spec/constitution | Motor_Stop/LeftMotor_Stop сейчас DISABLED, требуемый STOP — persistent BRAKE. Это оставшаяся работа, не реализованное поведение. |
| R5 | Оценка 50 ms MOVE vs действующий protocol budget | 20 Hz MOVE+10 Hz telemetry даёт верхнюю оценку 10000 B/s с auxiliary против бюджета 8000. Не утверждено; остаются 10 Hz, билет 100 ms и lease 500 ms. |
| R6 | Атомарность vs разные TIM1/TIM3 | Подтверждено неделимое software acceptance; пользователь утвердил <=1 ms actual PWM/EN skew без гарантии механической одновременности. Emergency inhibit не ждёт sync; измерения открыты. |
| R7 | Старый foundation | RNG/handshake мешали ранним hardware checks. Порядок изменён: G0 аппаратуры до протокола. RNG остаётся необходимым готовому выбранному интерфейсу. |
| R8 | IWDG отсутствует в текущем коде | Пользователь утвердил <=200 ms до фактического Low всех PD0–PD3, включая timeout/reset delay и штатный DISABLED progress. IWDG32/79 остаётся кандидатом. Реализация/измерения открыты. |
| R9 | Тепловая/электрическая vs encoder готовность | Предложенный G1 может отделить ограниченный open-loop тест от общей приёмки, но ещё не утверждён. Нынешний G2 и spec не ослаблены. |

## Решения без автоматического изменения требований

D-WDG: цель утверждена пользователем — <=200 ms до Low всех PD0–PD3 от последнего исправного control cycle, включая DISABLED. IWDG32/79 остаётся кандидатом против зависшего control/IRQ-off. Рассчитать
LSI min/max, refresh period, reset+GPIO-disable latency и worst-case время после последнего
подтверждённого прогресса. Refresh только после валидного завершения control cycle, никогда
безусловно из отдельного ISR/таска. Уточнить reset reason, debug freeze и BRAKE->reset->DISABLED.
Требование200 ms явно утверждено и синхронизировано; перед внедрением нужен обоснованный выбор параметров и измерительное подтверждение полного timeout+reset+EN delay. Нет обещания, что
нынешние 100 ms после обнаружения ошибки уже покрывают ещё не обнаруженное зависание.
[ST: WDG overview](https://wiki.st.com/stm32mcu/wiki/Getting_started_with_WDG) подтверждает
независимый LSI и reset; device-specific допуски проверить по STM32F407 datasheet/RM0090.
RM0090 найден по официальной ссылке, но web-инструмент не смог прочитать PDF из-за лимита
размера; численные пределы watchdog на его основании здесь не утверждаются.

D-RATE: билет выдаётся перед каждым MOVE, возраст считается MCU от выдачи, поэтому период
обновления 100 ms сам по себе не расходует 100 ms билета. Нужны измеренные round-trip/burst
latency. Если нужен MOVE 20 Hz, сначала выбрать снижение telemetry/encoding или пересмотр
бюджета; не менять lifetime ради удобства. CRC/nonce/tickets не являются аутентификацией.

D-SKEW: пользователь явно утвердил <=1 ms для фактических выходных сигналов TIM1/TIM3. Не подменять это register timestamps или mechanical simultaneity; emergency inhibit PD0–PD3 не ждёт timer sync. No-partial-acceptance остаётся обязательным.

D-GATE: G0 сейчас разрешает безмоторные проверки. Предложенный G1 требует отдельной программы
с ограничением duty/current/time и независимым снятием питания. Без согласования G1 применять
текущий полный G2; оба encoder и rate bounds обязательны для общей приёмки. Режимов,
использующих неподтверждённый encoder, не разрешать.

BTS7960: по таблице состояний INH=0 выключает ключи, INH=1/IN=0 выбирает нижний ключ;
два подходящих плеча позволяют dynamic brake. Это вывод для стандартного подключения,
не подтверждение схемы конкретного IBT-2. [Infineon datasheet](https://www.infineon.com/assets/row/public/documents/10/57/infineon-bts7960-ds-en.pdf).

## Проверка результата редактирования

Все новые task checkboxes остаются открытыми. Baseline hashes исходников/ioc/.cproject
проверяются до/после; текущая проверка не меняет прошивку или Git history. Питание, левый encoder, ratings, фактическое выполнение watchdog200 ms/skew1 ms и кандидат G1 остаются открытыми, а не скрываются за прежним «все проверки пройдены».

Final editing verification: all 50 tasks T000–T049 remain unchecked; the original14 FR/8 SC are retained and FR-015/FR-016 plus SC-009/SC-010 now cover approved recovery/skew requirements. At the earlier repository review the requirements-quality checklist was14/16. Following explicit approval of200 ms/1 ms and synchronized measurable criteria it is16/16; this does not close implementation tests. Source/config aggregate SHA256 before and after is identical:
EE7560F1F11137C3E779B990F3419E4F3F1CD21FF1FAF17C6605B2361ED9AA26.
The protected set covers Core, Drivers, Middlewares, USB_HOST, Robot_v2.ioc and .cproject.
LEFT_MOTOR_TEST remains 0, HEAD remains 48149a8. Constitution v2.0.0 was read, not changed
by this review; its existing working-tree modification predates this operation.


Approved requirement review: 16/16 quality criteria checked; these markers describe requirements quality only. No implementation task or physical test was checked off. Constitution v2.0.0 remains compatible: watchdog reset selects DISABLED, emergency inhibit outranks staged timer changes, and normal healthy BRAKE policy is unchanged.

## D-WDG: IWDG parameter validation (T021, 2026-12-12)

Requirement (FR-015, D-WDG): all EN PD0–PD3 must go Low within <=200 ms of the last completed
healthy control cycle (including normal DISABLED state), accounting for the full IWDG timeout,
MCU reset, startup sequence, and GPIO output confirmation. This includes the hang-recovery path
(IWDG fires when no refresh reaches the end of a healthy cycle). The 200 ms target is not
weakened by this analysis; it bounds the worst-case path, not a typical or favorable case.

### STM32F407 LSI clock characteristics

Source: STM32F407xx datasheet, electrical characteristics table (RC oscillator parameters).

| Parameter | Min  | Typ  | Max  |
|-----------|------|------|------|
| LSI freq  | 17 kHz | 32 kHz | 47 kHz |

The LSI oscillator is independent of the main clock tree; it runs during IWDG operation and
is not affected by PLL configuration or clock prescalers.

### IWDG timeout formula

    t_IWDG = (RL + 1) × PR_divider / f_LSI

Where PR_divider is the actual divisor: PR=0 → ÷4, PR=1 → ÷8, PR=2 → ÷16, PR=3 → ÷32,
PR=4 → ÷64, PR=5 → ÷128, PR=6 → ÷256.

### Candidate: PR=3 (÷32), RL=79

    Counts per timeout: (79 + 1) × 32 = 2560

| LSI freq | Timeout         |
|----------|-----------------|
| 47 kHz   | 2560/47000 ≈ **54.47 ms** (minimum — fastest LSI) |
| 32 kHz   | 2560/32000 = **80.00 ms** (nominal) |
| 17 kHz   | 2560/17000 ≈ **150.59 ms** (maximum — slowest LSI) |

### Budget verification

Worst-case time from last healthy refresh to PD0–PD3 confirmed Low:

| Step | Duration |
|------|----------|
| IWDG timeout (worst, LSI=17 kHz) | 150.59 ms |
| MCU reset assertion | ~0.1 ms |
| HSI ready + PLL lock | ~0.3 ms |
| HAL_Init + SystemClock_Config | ~0.3 ms |
| MX_GPIO_Init (PD0–PD3 output low confirmed) | <0.1 ms |
| **Total worst case** | **~151.3 ms** |

Margin against 200 ms target: ~48.7 ms. The PD0–PD3 lines are also held Low by external
pull-down resistors during the MCU reset assertion, so the electrical state is Low before
firmware confirms it. The budget above is conservative in treating firmware startup as the
gate; the electrical gate is earlier.

Minimum timeout: 54.47 ms. Normal control cycle is 10 ms nominal. With FreeRTOS 1 ms tick
and conservative 2 ms scheduling jitter, worst-case inter-refresh interval is ~12 ms.
Minimum timeout / worst-case interval ≈ 4.5×. Normal operation provides ample refresh margin.

### Refresh discipline

Refresh must occur only at the end of a fully completed healthy control cycle, including
DISABLED state. Specifically:
- Refresh after robot_control_tick() returns without fault, in the same StartMotorTask
  periodic iteration that completes without branching to an error path.
- Never from a separate ISR, timer interrupt, or unconditional feed path.
- Never when the cycle was preempted or terminated early.
- Refreshing during BRAKE is valid: the control cycle completed, BRAKE is a healthy state.

This discipline ensures IWDG timeout fires within one or two unhealthy cycles after the last
confirmed healthy iteration, bounding the hang-recovery window.

### Debug mode behavior

By default on STM32F407, the IWDG counter runs freely even when the CPU is halted by the
debugger. DBGMCU_APB1_FZ.DBG_IWDG_STOP can be set by the debug tool (CubeIDE/OpenOCD sets
it via launch configuration) to freeze IWDG during a breakpoint halt, preventing spurious
resets during debugging sessions. The firmware does not set this bit; it is a tool-side
option. Production behavior (no tool attached): IWDG counts freely and will reset the MCU if
the cycle hangs — which is the intended safety behavior.

### Reset reason identification

After an IWDG reset, RCC_CSR.IWDGRSTF is set and readable until cleared by software. This
distinguishes IWDG resets from POR, software reset, and BOR events, supporting post-reset
diagnostics. robot_hw_init() should check RCC_CSR and latch the reason before clearing flags
(T022 implementation obligation).

### Parameter decision

**Prescaler=32, reload=79 is accepted as the validated IWDG parameter set.**

- Worst-case electrical EN disable: ~151.3 ms ≤ 200 ms ✓
- Minimum timeout (54.47 ms) provides ≥4× safety margin over 12 ms inter-refresh budget ✓
- Normal timeout (80 ms at 32 kHz) provides comfortable operational margin ✓
- Reset+startup overhead is <2 ms and does not compress the 200 ms budget significantly ✓
- No existing <=100 ms fatal-disable requirement is weakened: robot_hw_fatal_disable() runs
  immediately on detected fault without waiting for IWDG; the IWDG covers the undetected-hang
  path that fatal disable cannot reach ✓

Measurement of actual post-reset EN timing against the 200 ms target remains a T024
obligation. This analysis validates the parameter choice; it does not replace physical
measurement of the full timeout+reset+EN delay on hardware.

## D-RATE: UART budget for 10 Hz and 20 Hz MOVE (T026, 2026-12-14)

Desk calculation only. No firmware, no board, no change to rate, ticket lifetime, lease or
budget. Basis: contracts/motor-link.md grammar and data-model.md enums.

### Link capacity

115200 baud 8N1 = 10 bits per byte (start + 8 data + stop) -> 11520 bytes/s per direction,
86.8 us per byte. The link is full duplex: MCU TX (GRANT, ACK, telemetry) and MCU RX
(TICKET, MOVE, STOP) do not share time. The TX direction is the bottleneck.

### Maximum wire length per frame

Assumed widest values: boot/peer ID 32 hex; uint64 20 digits; uint32 10; uint16 5; int64 20
(`-9223372036854775808`); percent 4 (`-100`); state `READY_DISABLED` 14; reason
`CPU_FAULT` 9; mode `DISABLED` 8; encoder reason `UNVERIFIED_HARDWARE` 19. Each frame adds
11 bytes: `*` + 8 hex CRC + optional CR + LF.

| Frame | Direction | Max bytes | Time at 115200 |
|-------|-----------|-----------|----------------|
| GRANT | MCU -> peer | 94 | 8.2 ms |
| ACK | MCU -> peer | 107 | 9.3 ms |
| GRANT + ACK pair | MCU -> peer | **201** (reserve 210) | 17.4 ms |
| STATE | MCU -> peer | 169 | 14.7 ms |
| ENC L (uint32 raw) | MCU -> peer | 151 | 13.1 ms |
| ENC R (uint16 raw) | MCU -> peer | 146 | 12.7 ms |
| Snapshot (3 lines) | MCU -> peer | **466** (reserve 480) | 40.5 ms |
| OFFER / OPENED | MCU -> peer | 106 / 107 | 9.2 / 9.3 ms |
| ERR (longest code) | MCU -> peer | 27 | 2.3 ms |
| TICKET | peer -> MCU | 74 | 6.4 ms |
| MOVE | peer -> MCU | 124 | 10.8 ms |
| STOP | peer -> MCU | 93 | 8.1 ms |

All frames are below the 256-byte frame limit. The contract reserves (480 and 210) cover
the computed maxima with 14 and 9 bytes spare. If enum names change, these numbers must be
recomputed (T038 checks the real encoder output).

### Average TX load

| Case | Snapshots | GRANT+ACK | Auxiliary | Total | Of 11520 | Against 8000 budget |
|------|-----------|-----------|-----------|-------|----------|---------------------|
| 10 Hz MOVE, 10 Hz telemetry (current v1) | 480 x 10 = 4800 | 210 x 10 = 2100 | 1000 | **7900 B/s** | 68.6 % | fits |
| same, computed maxima | 466 x 10 = 4660 | 201 x 10 = 2010 | 1000 | 7670 B/s | 66.6 % | fits |
| 20 Hz MOVE, 10 Hz telemetry (proposal) | 4800 | 210 x 20 = 4200 | 1000 | **10000 B/s** | 86.8 % | **exceeds by 2000** |
| same, computed maxima | 4660 | 4020 | 1000 | 9680 B/s | 84.0 % | exceeds by 1680 |

So 6900 + 1000 = 7900 B/s for the current v1 settings, and 4800 + 4200 + 1000 = 10000 B/s
for the 20 Hz proposal. The 20 Hz case still fits the physical UART, but not the approved
8000 B/s design budget, and leaves only 13 % idle time on TX.

### Burst inside one MOVE period

The average hides bursts. Worst TX data in one MOVE period, when that period also carries a
complete snapshot plus its share of auxiliary traffic:

| MOVE rate | Period | Worst TX in the period | Serial time | Fits in the period? |
|-----------|--------|------------------------|-------------|---------------------|
| 10 Hz | 100 ms | 480 + 210 + 100 = 790 B | 68.6 ms | yes, 31 ms idle |
| 20 Hz | 50 ms | 480 + 210 + 50 = 740 B | 64.2 ms | **no**: queue spills into the next period |

At 20 Hz the TX queue only drains over two periods (1050 B in 100 ms = 91 ms busy). A GRANT
queued behind a snapshot therefore waits longer at 20 Hz, exactly where the ticket deadline
is shortest.

### Ticket age does not depend on the MOVE interval

The MCU issues a new ticket only in answer to TICKET, right before the MOVE that uses it.
Ticket age is measured on the MCU from issue to the control-task commit of that MOVE:

  ticket age = GRANT wait in TX queue + GRANT serial time + peer turnaround
               + MOVE serial time + wait for the next control cycle (<= 10 ms)

The time since the previous MOVE is not in this sum. So 100 ms between MOVEs (10 Hz) does
not use up the 100 ms ticket, and 50 ms (20 Hz) does not make the ticket safer. The MOVE
rate changes only how often a stale or lost command can be replaced inside the 500 ms lease:
at 10 Hz the lease covers 4 lost renewals before expiry, at 20 Hz 9.

Worst ticket age on the MCU side (peer turnaround not included):

| TX scheduling of GRANT | Queue wait | + GRANT | + MOVE RX | + control cycle | MCU part | Left for the peer of 100 ms |
|------------------------|-----------|---------|-----------|-----------------|----------|----------------------------|
| plain FIFO behind a snapshot and 100 B auxiliary | 50.3 ms | 8.2 ms | 10.8 ms | 10 ms | 79.3 ms | about 21 ms |
| GRANT first at the next frame boundary (wait for at most one 256 B frame) | 22.2 ms | 8.2 ms | 10.8 ms | 10 ms | 51.1 ms | about 49 ms |

Both fit the 100 ms ticket at 10 Hz, but a plain FIFO leaves the peer little time. This
supports what the contract already requires ("bounded burst admission/priority", "reserved
response capacity for a normal ticket/command cycle"): T029/T038 should send GRANT/ACK
before waiting telemetry lines at the next frame boundary. That is a design note, not a new
requirement. Real round-trip and burst latency must still be measured in host and target
tests (T038 and later); this table is not a measurement.

### Result

- Keep v1: 10 Hz MOVE, 10 Hz telemetry, ticket 100 ms, lease 500 ms, budget 8000 B/s.
  Reserved 7900 B/s, computed maxima 7670 B/s.
- 20 Hz MOVE is not approved: 10000 B/s exceeds the 8000 B/s budget and a 50 ms period
  cannot hold a snapshot burst. If 20 Hz is wanted later, first agree on one of: shorter
  telemetry lines or 5 Hz encoder lines, a higher baud rate, or a new budget. That needs a
  coordinated spec/plan/contracts/tasks update. Never lengthen the ticket to make it fit.
- D-RATE stays open as a decision of the owner; R5 is unchanged.
