# T046 measurements with a running motor (G1)

Status (2026-12-26): **DONE** for what G1 allows. Both wheels: board counters PASS, load-move 8 of 8, lease-move PASS.
The owner allowed valid wheel positions, and main.c is changed and checked on the board. The powered checks that G1 does not allow stay open for G2 (see the end).

T043 measured time, memory and UART losses without motor power. Here the same values are measured while a motor
runs, because a motor makes electrical noise. The rules are G1 in the [hardware contract](../contracts/hardware.md),
with the owner decision of 2026-12-26: the Measure image is allowed for this task only.

## Limits

12.0 V, current limit 1 A, one wheel at a time (B+ of the other module disconnected), at most 20 % and 2 s,
tracks in the air, one hand at the 12 V switch, **no debug session while 12 V is on**.

**Switch 12 V off at once when:** the wheel turns before a command, turns the wrong way or does not stop; the supply
reaches its current limit; something smells, smokes or gets hot; the board resets or the link is lost.

## 1. Flash the Measure image (12 V off)

1. In VS Code choose **F407: load measurement firmware (motor power OFF)**, press F5. When it stops in main, press F5 again.
2. End the debug session (Shift+F5). Press RESET on the board. The green LED blinks.
3. Wait 10 s and check that the results can be read. Expected: `verdict: PASS`, `problems: none`.

   `python Tools/read_load_measure.py --motor-power-off`

## 2. Runs, first the right wheel, then the left

Change the wheel only with 12 V off and USB out. For the left wheel use `--left 20 --right 0` and `--left -20 --right 0`.

| Step | Do | Expected |
|---|---|---|
| 1 | Press RESET. Switch 12 V on. Wait 10 s | The wheel stands still |
| 2 | 3 times: `python Tools/motor_bench.py --port COM3 load-move --left 0 --right 20 --duration-ms 2000` | 8 of 8 passed, forward |
| 3 | 3 times: `python Tools/motor_bench.py --port COM3 load-move --left 0 --right -20 --duration-ms 2000` | 8 of 8 passed, backward |
| 4 | `python Tools/motor_bench.py --port COM3 lease-move --left 0 --right 20` | The wheel turns for about half a second, then stops by itself. PASS |
| 5 | Switch 12 V **off**. Do **not** press RESET: it deletes the results | |
| 6 | `python Tools/read_load_measure.py --motor-power-off` | `verdict: PASS` |
| 7 | Press RESET, 12 V on. Start step 2 once more and press RESET while the wheel turns | The motor loses power at once. The program reports an error, this is right |
| 8 | Switch 12 V off | |

For the right wheel also run once, to compare with T045 (279 counts before the PB1 wire was replaced):
`python Tools/motor_bench.py --port COM3 load-move --left 0 --right -15 --duration-ms 1000`

## 3. After the runs

12 V off. Flash the normal image again (**F407: flash and debug (motor power OFF)**), end the debug session, press RESET.

## Results

| Value | T043, no motor power | Right wheel | Left wheel | Limit |
|---|---|---|---|---|
| Longest work in one cycle | 1849 us | 1848 us, 0 cycles over the limit | 1817 us, 0 cycles over the limit | 2000 us |
| Cycle period | 9987 to 10012 us | 9979 to 10020 us | 9971 to 10028 us | goal 10000 us |
| Encoder sample gap | 10 ms | 10 ms | 10 ms | 20 ms |
| Telemetry gap on the board | 100 ms | 100 ms | 100 ms | 200 ms |
| UART errors, lost bytes, broken lines | 0 | 0 (2016 lines, 104262 bytes received) | 0 (1854 lines, 95913 bytes received) | 0 |
| Refused commands, dropped ACKs | 0 | 0 | 0 | 0 |
| Smallest free stack (motorTask) | 58 % | 60 % (1240 of 2048 B) | 60 % (1240 of 2048 B) | 25 % |
| RTOS heap, smallest free part | 12568 B | 12568 B | 12568 B | 2048 B |
| Slowest MOVE ACK / STOP ACK | 58.0 ms / - | 48.4 ms / 93.8 ms | 47.5 ms / 93.8 ms | 100 ms |
| End of DRIVE without new MOVE, seen on the PC | - | 557 ms | 550 and 587 ms | 500 ms on the board |
| Counts of the resting wheel | - | 0 in every run | 0 in every run | 0, one count is allowed |
| Fastest encoder step in about 100 ms | - | 81 counts | 81 counts | see below |

### Right wheel, 2026-12-26

Highest current on the supply 0.027 A. The owner saw the right direction in the runs.

| Run | Counts | Result |
|---|---|---|
| +20 %, 2 s | -1580, -1601 (output of one more run not saved) | 8 of 8 |
| -20 %, 2 s | +1584, +1571, +1561 | 8 of 8 |
| -15 %, 1 s | +579 | 8 of 8 |
| lease-move +20 % | - | DRIVE ended after 557 ms, state LINK_DISABLED |

- Forward and backward are now equal at 20 %. Backward at 15 % gives 579 counts, before the PB1 wire was replaced it
  gave 279. So the weak backward runs of T045 came from this wire, not from friction.
- **lease-move said FAIL, but the board was right.** data-model.md asks for LINK_DISABLED after the lease. The tool
  expected READY_DISABLED. The tool is corrected and a test with the real firmware code was added.
  Second run with the corrected tool: PASS, 556 ms, LINK_DISABLED, reason TIMEOUT.
- RESET while the wheel turned (+20 %): the first 3 MOVE got ACK DRIVE. After the restart the board refused the next
  3 MOVE and the STOP of the old session, so it did not start to drive again by itself. The FAIL lines of this run are
  expected. The step of 580 counts is not a movement: the counter starts again at 0. The owner saw that the wheel lost
  its drive at once.
- STOP ACK 77 to 94 ms is not the reaction time of the board. The tool sends STOP right after 15 HELLO frames, and
  these need about 70 ms on the line. STOP waits behind them.
- The received traffic was compared with the runs: 8 runs give 2015 lines and 104211 bytes. The board got one line of
  51 bytes more. A HELLO has exactly this length, so probably one more start of the tool sent a HELLO and got no
  answer. The same was seen in T043 and as "no OFFER" in T045. The cause is not known. No run was disturbed.

### Left wheel, 2026-12-26

| Run | Counts | Result |
|---|---|---|
| +20 %, 2 s | +1615 (output of two more runs not saved) | 8 of 8 |
| -20 %, 2 s | -1561, -1574, -1601 | 8 of 8 |
| lease-move +20 %, 2 times | - | PASS: 550 and 587 ms, LINK_DISABLED, reason TIMEOUT |

- The received traffic is exactly what the 8 runs send: 1854 lines. No line is lost and there is no extra line.
- Highest current on the supply 0.025 A. The owner saw the right direction, and the wheel stopped by itself after
  lease-move.
- Both wheels drive equally fast at 20 %: about 1560 to 1615 counts in 2 s.

## Encoder speed limit

The firmware accepts at most 100000 counts per second. The motor from the order turns 200 times per minute at 12 V,
which is about 4400 counts per second. So there should be a reserve of about 20 times. This is calculated. The runs
must confirm two things: the encoder sample gap stays at or below 20 ms, and the motor noise makes no false counts.
Only then the owner decides about LEFT/RIGHT_ENCODER_RATE_VERIFIED in main.c.

Result 2026-12-26: both are confirmed at 20 % power.

- Longest sample gap: 10 ms on both wheels.
- The counter of the resting wheel stayed at 0 while the other motor ran.
- Fastest speed: 81 counts in about 100 ms, about 810 counts per second. Five times more (100 % power, estimated)
  is about 4050. This fits the 4400 from the order. The limit is more than 20 times higher.
- Not measured: the real speed and the noise at 100 % power, because G1 stops at 20 %. The firmware checks every sample.
  If a step is too large, it marks the position as not valid.

**Owner decision 2026-12-26: allowed for both wheels.** LEFT/RIGHT_ENCODER_RATE_VERIFIED are now true in main.c.
All four images build without warnings, host tests 210 of 210. New normal image: Robot_v2.bin SHA256 ab2cd7ec009f15ec....

### Check on the board (12 V off, normal image)

Listen with `status` for 10 s and turn both wheels one turn forward by hand. Expected: quality OK, position about +1322
on the left and about +1320 on the right.

Result 2026-12-26 (owner): quality OK on both wheels in every set shown, no restart, no missing set. The first run had
one broken line at its start, probably because the port was opened in the middle of a set.

- Left: 1317 counts for one turn. Right: position 1377 at the end, 1319 of them while the tool listened.
- **Both positions went down (minus), so both wheels were turned backward, not forward as planned.** The sign is
  right: in the motor runs above, forward gives raw + on the left and raw - on the right, and the firmware turns
  the right one round. So forward counts up on both wheels.
- The resting wheel stayed at 0 each time.

## What this test does not cover

- Watchdog and fault tests with motor power: they need the FaultInject image, and G1 does not allow it. They stay open
  for G2. Without motor power they were measured in T024.
- Time difference between the left and right PWM with both motors running: G1 allows only one wheel. Open for G2.
  Without motor power it was measured in T016.
- Heat, full load and speeds above 20 %.
