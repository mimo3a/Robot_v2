# Contract: Motor Bench Link v1

## Transport and trust

USART2 PA2 TX / PA3 RX, 115200 baud, 8 data bits, no parity, 1 stop bit; common ground,
3.3 V TTL adapter, not RS-232. This is a selected bench transport, not a verified Pi cable.
Only one physically trusted bench peer is supported. CRC, random nonce and tickets protect
integrity/freshness, not against malicious authenticated or physical peers. No network exposure.
Current human UART messages must be replaced or encoded as protocol diagnostics; never mix
unframed printf output with this stream. USB Host CDC is not the selected link.

## Wire framing

ASCII, one frame per LF, optional CR immediately before LF. Maximum wire length 256 bytes
including CR/LF. Body fields separated by exactly one ASCII space. Append `*` and eight uppercase
hex digits of CRC-32/ISO-HDLC over body bytes only, then LF. CRC parameters: reflected polynomial
0xEDB88320, initial 0xFFFFFFFF, final xor 0xFFFFFFFF; check value for ASCII 123456789 is CBF43926.
No whitespace inside fields, no signs except signed wheel values, no trailing/unknown fields.
Integers decimal unless explicitly hex; input overflow invalidates the whole frame.

Boot and peer IDs: exactly 32 uppercase hex digits (128 bits). CRC exactly 8 hex digits.
Session/ticket/sequence: decimal uint64. Percent: canonical signed decimal -100..100 (zero `0`,
positive values without plus, no leading zeroes). Version is literal `V1`.
On overlength line discard through LF; inter-byte gap >50 ms discards partial frame. Invalid
frames have no command/state/lease effects. Ring overflow invalidates the session and disables
DRIVE, preserving already latched BRAKE. Parser processes <=4 frames per iteration; use fixed
512 B RX ring and 1024 B TX ring, no heap allocation. RX bytes use IRQ capture; control never
waits for parsing/TX. Queue exhaustion rejects MOVE and does not extend lease; STOP uses an
independent latch and cannot be lost behind queued moves.

## Handshake and messages

Each body below requires CRC suffix and newline; angle-bracket field names are grammar
notation, not literal transmitted characters. Returned errors never refresh drive lifetime.

| Direction | Body | Semantics |
|-----------|------|-----------|
| peer -> MCU | `V1 HELLO <peer_id>` | No motor effect; request short-lived open challenge. |
| MCU -> peer | `V1 OFFER <boot_id> <peer_id> <open_ticket>` | Unique outstanding open ticket, <=100 ms local lifetime. |
| peer -> MCU | `V1 OPEN <boot_id> <peer_id> <open_ticket>` | Consume current unexpired open ticket; establish new session. Replacement OPEN disables DRIVE, preserves BRAKE. |
| MCU -> peer | `V1 OPENED <boot_id> <peer_id> <session>` | Confirm the session; no drive permission without MOVE ticket. |
| peer -> MCU | `V1 TICKET <boot_id> <session>` | Request a one-use movement ticket. |
| MCU -> peer | `V1 GRANT <boot_id> <session> <ticket>` | Ticket age measured on MCU from issuance, <=100 ms; issuing a new one invalidates the previous one. |
| peer -> MCU | `V1 MOVE <boot_id> <session> <seq> <ticket> <left> <right>` | Validate all fields; consume ticket once; accepted pair applied together within <=100 ms. |
| peer -> MCU | `V1 STOP <boot_id> <session> <seq>` | Fresh increasing sequence required; latch BRAKE, invalidate all movement tickets and earlier queued moves. |
| MCU -> peer | `V1 ACK <boot_id> <session> <seq> <state>` | Acceptance, not proof of physical motion or completed stop. |
| MCU -> peer | `V1 ERR <code>` | Bounded optional rejection: FRAME, CRC, VERSION, SESSION, SEQUENCE, STALE, RANGE, BUSY, NOT_READY, FAULT. |

MOVE/STOP sequence starts at 1 and strictly increases within a session. Validate CRC, syntax,
version, boot/session, sequence, ticket/framing age and ranges before advancing sequence or
refreshing lease. Only the control task owns this semantic state: the communication parser passes immutable framing/CRC-checked events, including receipt timestamp, without consuming identifiers or changing sequence/lease. Control validates and atomically commits the paired demand, sequence, consumed ticket and acceptance tick, then emits ACK. Rejection changes none of these. A matching current-session STOP is always
prioritized over MOVEs in the same control batch, even if a higher-sequence MOVE is queued;
reject that MOVE and require a new post-STOP ticket. Tickets are expired/cleared by local
maintenance so old tickets cannot resurrect after tick wrap. uint64 counter overflow closes
session, and ticket-counter exhaustion requires restart; never wrap identifiers silently.

A peer normally sends MOVE at 10 Hz, requesting a new ticket each time. Keep at most one
MOVE outstanding and wait for ACK. Nonzero MOVE lease is 500 ms from the control-task atomic semantic commit. The parser supplies the complete-frame receipt tick; events waiting >100 ms are rejected, and ticket age must still be <=100 ms at commit. Control rechecks the accepted deadline and fatal latch before applying staged hardware changes. A stale queued command never starts a new 500 ms period.
Both-zero MOVE disables (not BRAKE); STOP brakes indefinitely while healthy. A new valid MOVE
may leave BRAKE. No session refresh or telemetry request can keep DRIVE alive.

No STOP-timeout release: a persistent accepted STOP remains BRAKE after link loss; fatal fault
or restart overrides it to DISABLED. A reconnect requires new OPEN, ticket and MOVE for motion.
Power loss never guarantees a braking state. Explicit link errors disable DRIVE <=100 ms;
undetected cable loss is bounded by 500 ms lease plus <=100 ms disable latency.

## Telemetry

Every 100 ms publish a snapshot as three individually CRC-protected lines. A uint32 snapshot ID
links them, and boot_id disambiguates wrap/restart. Each frame <=256 bytes. Partial snapshots
must not be combined across IDs; after 200 ms without a complete set the peer marks status
unavailable. Droppable diagnostic frames are lowest priority. Target sustained output budget
<=8000 bytes/s. Conservative bounds including optional CR are <=480 bytes per three-line snapshot and <=210 bytes per ACK/GRANT pair. At 10 Hz each, normal traffic is <=6900 bytes/s. Optional diagnostics, ERR and handshake responses together are limited to <=1000 extra bytes/s, with reserved response capacity for a normal ticket/command cycle and complete snapshots. Total stays <=7900 bytes/s, below both the 8000-byte design budget and UART capacity 11520 bytes/s. Apply bounded burst admission/priority so auxiliary traffic cannot consume a ticket lifetime or delay a complete snapshot beyond 200 ms; overload drops/coalesces auxiliary output first. Verify actual worst-case serialization and burst latency in host and target tests.

- `V1 STATE <boot_id> <snap> <session> <state> <reason> <left_pct> <right_pct> <left_mode> <right_mode> <last_seq> <command_age_ms>`
- `V1 ENC <boot_id> <snap> L <raw> <delta> <position> <age_ms> <capture_valid> <continuity_valid> <reason>`
- `V1 ENC <boot_id> <snap> R <raw> <delta> <position> <age_ms> <capture_valid> <continuity_valid> <reason>`

Raw uint32/uint16 respectively; delta and position signed int64 decimal; booleans 0/1.
State/mode enums follow data-model.md. session=0 means none; last_seq=0 means none;
command_age_ms=4294967295 means no accepted nonzero movement command since current startup/session.
Age saturates for display; freshness is local timer based. Encoder capture validity and
continuity do not prove cable health or physical standstill. Metadata may report the right
~1320 counts/revolution as approximate; left scale must not inherit it automatically.

## Required contract checks

CRC known vector; all numeric/length bounds; fragmented and concatenated frames; inter-byte
timeout; overflow recovery; bad CRC; old boot/session; duplicate and out-of-order sequence;
old but unseen MOVE; consumed ticket; expired ticket; queue delay; stale OPEN; STOP dominance;
link loss in DRIVE versus BRAKE; partial telemetry; maximum-width line and bandwidth budgets.
Session freshness assumes healthy hardware RNG and physically trusted peer; entropy failure
leaves INIT_DISABLED. No guarantees against deliberate nonce prediction/replay attackers.

Fatal CPU/system failures: direct disable is mandatory; periodic UART STATE/ACK delivery is not guaranteed after the non-returning fault halt. A debugger-readable reason is recorded best-effort after disable with no waiting. The <=200 ms feedback guarantee requires functioning control task, communication task and link. An observer marks status unavailable after missing complete snapshots rather than assuming a stopped or healthy robot.


## Review of proposed command-rate change

Current v1 settings remain 10 Hz MOVE, 10 Hz complete telemetry, 100 ms ticket lifetime and
500 ms movement lease. A ticket is issued immediately before its MOVE, not at the previous
renewal; 100 ms between renewals is not itself 100 ms ticket age. Verify issuance-to-commit
latency under bursts. The proposal to renew every 50 ms is not an approved v1 change.
At 20 Hz MOVE the conservative total would be 480*10 + 210*20 + 1000 = 10000 bytes/s,
above the current 8000-byte/s design budget, although below raw UART TX capacity. Any rate,
encoding, telemetry or budget change requires a coordinated spec/plan/contracts/tasks update;
never extend the 100 ms ticket implicitly. CRC/nonce/tickets remain non-authenticating.

Physical hardware/encoder G0 checks precede this interface. A debugger or fake adapter can
observe output/capture state without exposing an unprotected production MOVE command.
Independent watchdog recovery is approved D-WDG: <=200 ms total to EN PD0-PD3 Low from last healthy completed control cycle, including normal DISABLED; IWDG32/79 is not a finalized configuration; the wire protocol does
not claim it can enforce timeout when the control owner is hung. Software paired acceptance
is atomic; physical timer skew <=1 ms follows approved D-SKEW/FR-016 in the hardware contract. Emergency disable never waits for synchronized timer output updates.
