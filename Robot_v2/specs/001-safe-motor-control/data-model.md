# Data Model: Sichere Motorsteuerung für Robot V2

## Control state and ownership

A single control task owns normal motor writes, both encoder states, sessions, challenges, sequence numbers and command lease state. Fatal disable has
priority over every task/state and is non-returning until restart. Fatal handling disables first, then best-effort stores a debugger-readable reason without waiting; periodic UART reporting is not guaranteed once execution has halted. Each control iteration
checks the fatal latch atomically with hardware state application. Never clear that latch
in normal code. Startup checks all kernel/thread/queue, timer and RNG results before READY.

States: INIT_DISABLED, READY_DISABLED, DRIVE, BRAKE, LINK_DISABLED, FAULT_DISABLED.

| Event | Transition / action |
|-------|---------------------|
| Successful startup | INIT_DISABLED -> READY_DISABLED; no automatic drive/brake |
| Valid fresh MOVE after readiness in active session | READY_DISABLED/LINK_DISABLED/BRAKE/DRIVE -> DRIVE or READY_DISABLED for both zero; apply each zero wheel as disabled |
| Valid STOP in an active session after readiness | READY_DISABLED/DRIVE/BRAKE/LINK_DISABLED -> BRAKE, including before the first MOVE; both demands zero, refuse queued moves of the same batch and every MOVE with a lower sequence; remain BRAKE without timeout |
| 500 ms movement lease expiry | DRIVE -> LINK_DISABLED; inhibit both by 600 ms since last accepted MOVE; invalidate session |
| Explicit link loss / RX overflow | DRIVE -> LINK_DISABLED within 100 ms; BRAKE remains BRAKE but invalidates session |
| Peer reconnect (accepted OPEN) | New session; DRIVE becomes LINK_DISABLED, BRAKE remains BRAKE, other disabled states remain disabled; a fresh MOVE in the new session is required for propulsion |
| Fatal failure | Any state -> FAULT_DISABLED within 100 ms of detection; motor enables low |
| MCU restart | INIT_DISABLED; new boot nonce, positions reset, no automatic resumption |

Priority per cycle: fatal > STOP > link/expiry disable > MOVE. Healthy STOP supersedes a drive
lease and remains latched; expiry never releases BRAKE. Unknown-version or invalid STOP frames
are not accepted commands. Session management does not itself enable outputs. STOP/MOVE before readiness or in FAULT_DISABLED are rejected.

## Entities

### Session

- boot_nonce: 128 random bits generated once per successful boot using hardware RNG.
- session_id: uint64 incremented per OPEN, never reused within boot; overflow locks link disabled.
- peer_open_id: peer-generated 128-bit value echoed in ACK; not authentication.
- active: boolean; invalidated on drive expiry, overflow/disconnect, or replacement OPEN.
- last_sequence: uint64; accepted commands strictly increase; wrap requires new session.
- open ticket: uint64 MCU monotonic counter, issued_tick_ms uint32; one pending open ticket, valid <=100 ms, consumed by matching OPEN.
- Owner decision 2026-12-16: movement tickets (TICKET/GRANT) are removed; see contracts/motor-link.md, section "no movement tickets".

An OPEN challenge is required even when replacing a session; receipt of bare HELLO has no
motor effects. Valid replacement OPEN disables DRIVE but preserves BRAKE. On MCU boot a new
nonce invalidates old sessions. Freshness counters must never wrap silently.

### Command

- kind: MOVE or STOP.
- boot_nonce, session_id, sequence: as contract.
- MOVE only: left_percent/right_percent int16, range -100..100 (no ticket since 2026-12-16).
- received_tick_ms: local time when the last frame byte arrived; semantic validation never treats an old queued event as newly received.
- accepted_tick_ms: control-task time of final semantic acceptance and atomic commit, not UART first-byte time.
- lease: 500 ms from acceptance of valid nonzero MOVE; invalid traffic never refreshes it.

Both-zero MOVE explicitly disables both, unlike STOP which brakes. Mixed MOVE drives one wheel
and disables the zero wheel. Communication owns only framing/CRC and captures immutable timestamped events. Only the control task validates boot/session/sequence and ranges against its own live state. It rejects a complete frame queued for >100 ms before any semantic state change. It checks the fault latch, advances sequence, stores both demands and accepted_tick_ms in one bounded commit; only then is ACK queued. Before staged hardware application recheck the accepted command deadline/fatal latch. A rejected event changes no session/sequence/lease state. STOP refuses earlier
queued moves (lower sequence). A MOVE request concurrent in the same processing batch with STOP
is rejected; the peer sends a new MOVE with a higher sequence after the STOP ACK.

### Per-wheel ActuatorState

- wheel: LEFT or RIGHT.
- demand_percent: signed -100..100, propulsion demand only.
- electrical_mode: DISABLED, FORWARD, REVERSE, BRAKE.
- enable_requested: boolean; brake mode can be enabled at zero demand.
- fault_reason: enum (NONE, STARTUP, CAPTURE, LINK, TIMEOUT, ASSERT, CPU_FAULT, RESOURCE).

Never infer physical movement or standstill from electrical_mode. Wheel sign calibration maps
robot-forward convention to direction outputs independently of encoder sign.

### EncoderSample (one per wheel)

- timer_width: 32 left TIM2; 16 right TIM4.
- raw_count, previous_count: unsigned at timer width.
- delta_counts: int64 signed modular difference, independently calibrated sign.
- position_counts: int64 relative to boot; checked addition, overflow invalidates continuity.
- sampled_tick_ms: uint32; age derived at snapshot time with unsigned subtraction.
- capture_valid, continuity_valid: booleans; reason INITIALIZING, OK, GAP, RATE_BOUND,
  CAPTURE_FAILURE, POSITION_OVERFLOW, UNVERIFIED_HARDWARE.
- scale_counts_per_output_rev: optional measured metadata, left approximately 1322,
  right approximately 1320, each measured on its own by hand (T010, T040). Raw counts do not depend on scale.

10 ms nominal period, gap <=20 ms and externally verified rate <=100000 decoded counts/s.
At startup last count is initialized before integrating. At exact half-range delta reject as
ambiguous. Missing/unverified left hardware reports invalid, never a fabricated zero position.
Gap violations preserve last known position with invalid continuity, not estimated missing motion.
Sample freshness >100 ms is stale regardless of capture validity. Cable health is not proven by
an unchanged counter; no universal disconnect detector is claimed.

### Snapshot

- local_tick, boot_nonce/session, control_state, stop_reason, both actuator records,
  both encoder records, last accepted sequence, command_age_ms, RX/TX error counters.
- Fixed-size copied snapshot under a bounded critical section or RTOS-safe double buffer.
  No pointer into mutable encoder state; no torn 64-bit reads. UART formatting occurs outside
  synchronization. Communication cannot block control while formatting/transmitting.
- Publish every 100 ms while control/communication/link are operational; bounded TX queue prioritizes current STATE over replaceable diagnostics.

Session management events (HELLO, OPEN), decoded commands and link-error events are processed by the same control owner. The communication task never reads live session state to approve or consume a command; it formats immutable responses returned by control. A reserved bounded STOP event slot/latch is handled ahead of the movement queue. Within a processing batch, validate STOP against the last committed sequence before considering queued MOVEs; an invalid STOP cannot suppress an otherwise valid MOVE. Valid STOP invalidates movement candidates before ACK. Define batch as the events selected at the start of one control cycle (at most four normal records plus the reserved STOP slot); events arriving after that boundary wait for the next cycle. No task holds a protocol lock while doing UART I/O.


## Repository-review boundaries

Early diagnostic encoder capture/output observation with motor supply removed precedes
production link readiness; it requires neither a session nor RNG. Production MOVE/STOP still
require normal readiness, validated current session and the approved contract. No diagnostic
shortcut exposes unrestricted propulsion while software protections are incomplete.

Atomic paired acceptance is a software property. Physical TIM1/TIM3 commit skew is measured
and its approved bound is <=1 ms on physical output signals, not mechanical response. D-WDG is approved: all EN PD0-PD3 Low <=200 ms from the last healthy completed control cycle, including DISABLED. IWDG/reset and actual EN delay are included; candidate32/79 is not finalized. Watchdog reset transitions to INIT_DISABLED,
including from BRAKE. Current open ticket 100 ms, command lease 500 ms and10 Hz cadences are unchanged.
G1 is a limited electrical trial, approved 2026-12-24 for the first motor runs only; G2 still requires verified left/right capture
for system acceptance. See plan.md/review.md for the decision register.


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
