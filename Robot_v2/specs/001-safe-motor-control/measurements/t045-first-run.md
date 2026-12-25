# T045 first motor runs (G1)

Status (2026-12-25): **OPEN.** Right wheel: runs at 10, 15 and 20 % done, direction and stop are good.
Backward is weaker at low power (probably friction). Left wheel: its motor
wires were swapped, runs at 15 and 20 % give the right encoder direction. BRAKE and DISABLED checked by hand
on both wheels. Still open: what the owner saw on the left wheel, and output traces with the logic analyzer.

The electrical check [T044](t044-electrical-check.md) is done. The rules are G1 in the
[hardware contract](../contracts/hardware.md). Only the person at the bench starts a run, and reads each
command before pressing Enter.

## Fixed limits

| Item | Value |
|---|---|
| Motor supply | 12.0 V, current limit 1 A |
| Power | 10 %, never above 20 % |
| Time | 1 s for the first runs, never above 2 s |
| Wheels | One at a time. The other module has no 12 V (B+ disconnected), and its power in the command is 0 |
| Firmware | Normal image (preset Debug), no debug session |
| Robot | On blocks, tracks in the air |

**Switch 12 V off at once when:** the wheel turns before a command, turns the wrong way or does not stop;
the supply reaches its current limit; something smells, smokes or gets hot; the board resets or the link is
lost. Find the cause before the next run.

## Before each wheel

1. Everything off: 12 V off, USB out.
2. Remove the 10 kOhm resistor.
3. Connect the motor of this wheel: **right** motor red to M+, white to M-;
   **left** motor red to M-, white to M+ (found on 2026-12-25). The other motor stays disconnected.
4. Connect 12 V to the module of this wheel only. Check plus and minus.
5. Connect USB. The green LED blinks. Press RESET once.

## Order for one wheel

Keep one hand at the 12 V switch. Commands for the right wheel, from the folder `Robot_v2`.
For the left wheel use `--left 10 --right 0`.

| Step | Do | Expected |
|---|---|---|
| 1 | Switch 12 V on, send nothing, wait 10 s | The wheel stands still. Current near 0 |
| 2 | `python Tools/motor_bench.py --port COM3 status --listen-ms 1500 --print-every 10` | Write down the `raw` value |
| 3 | `python Tools/motor_bench.py --port COM3 move --left 0 --right 10 --duration-ms 1000` | Forward, then stop. The program says "STOP acknowledged" |
| 4 | Step 2 again | Forward: the left raw value goes up, the right raw value goes down |
| 5 | `python Tools/motor_bench.py --port COM3 move --left 0 --right -10 --duration-ms 1000` | Backward, then stop |
| 6 | Step 2 again | The raw value changes in the other direction |
| 7 | Press RESET, then turn the wheel by hand | DISABLED: turns more easily than after STOP |
| 8 | Switch 12 V off | |

If the wheel does not move at 10 %: this is normal, the power may be too low. Try 15 %, then 20 %. Change only
one value at a time. Not above 20 %.

If the wheel turns the wrong way: switch 12 V off, pull out USB, and swap the red and white wire on M+ and M-.
Do not change the code or the encoder wires.

## Results

| Wheel | Power | Time | Highest current | raw before / after | Direction right? | Stopped after STOP? | Notes |
|---|---|---|---|---|---|---|---|
| Right | +10 % | 1 s | not reported | not read / 65300 | Encoder: yes. By eye: not reported | not reported | About -236 counts if the counter started at 0 |
| Right | -10 % | 1 s | not reported | 65300 / 65337 | Encoder: yes. By eye: not reported | not reported | Only +37 counts |
| Right | 3 times +10 %, then 3 times -10 % | 1 s each | not reported | 65337 / 64949 | - | not reported | Together -388 counts: forward moved more than backward |
| Right | +15 % | 1 s | not reported | not read / 64434 | not reported | not reported | -515 counts since the last reading (64949), but session 9 is missing in the log, so this may be two runs |
| Right | -15 % | 1 s | not reported | 64434 / 64783 | see notes | see notes | +349 counts. Read 304 s after the last command, with no other run in between |
| Right | +15 % (after RESET) | 1 s | - | 0 (after RESET, not read) / 64991 | - | - | -545 counts |
| Right | -15 % | 1 s | - | 64991 / 65270 | - | - | +279 counts, about half of forward |
| Right | +20 % | 1 s | - | 0 / 64779 | - | - | -757 counts |
| Right | -20 % | 1 s | - | 64779 / 65464 | - | - | +685 counts |
| Left | +15 % | 1 s | not reported | 0 / 4294966760 | **Encoder: no** | not reported | -536 counts, but forward must go up. At that time red was on M+, white on M- |
| Left | -15 % | 1 s | not reported | 4294966760 / 4294967289 | **Encoder: no** | not reported | +529 counts |
| Left, wires swapped | +15 % | 1 s | not reported | 0 (after RESET, not read) / 551 | Encoder: yes | not reported | +551 counts |
| Left, wires swapped | -15 % | 1 s | not reported | 551 / 11 | Encoder: yes | not reported | -540 counts |
| Left, wires swapped | +20 % | 1 s | not reported | 11 / 769 | Encoder: yes | not reported | +758 counts |
| Left, wires swapped | -20 % | 1 s | not reported | 769 / 14 | Encoder: yes | not reported | -755 counts |

Note on the left wheel (2026-12-25): the encoder sign is right, because one turn forward by hand gave +1320 in T044.
So the motor wires are the wrong way round. The two motors are mounted as mirror images, so this is normal.
Fix: red on M-, white on M+ for the **left** motor only. The code stays the same. The runs after the swap prove it.
Forward and backward are almost equal at 15 % and 20 %. At 20 % forward both wheels are equal too: left 758, right 757.
So the weak backward run belongs to the right wheel only, probably its motor, gearbox or track.

Notes on the right wheel (2026-12-25):
- **Seen by the owner** (for the right wheel runs as a whole): the wheel stood still with 12 V on and no command;
  forward is the right direction; after STOP it stopped at once; highest current on the supply 0.017 A.
- The supply shows an average and reacts slowly, so 0.017 A is not the peak current of the motor.
- Every MOVE got ACK DRIVE and every STOP got ACK BRAKE. The left counter stayed 0. The board did not restart.
- **Backward is weaker than forward at low power, but the gap closes at 20 %.** Counts in 1 s:

  | Power | Forward | Backward | Backward / forward |
  |---|---|---|---|
  | 10 % | 236 | 37 | 16 % |
  | 15 % | 545 | 279 | 51 % |
  | 20 % | 757 | 685 | 90 % |

  This fits friction that matters most when the motor just starts. A half of the driver that is always weaker would
  not catch up like this. The cause is still not proven, and each power has only one clean run. It does not stop
  T045. A later speed controller must handle it, because low power does not give the same speed both ways.
- One start got "no OFFER from the board", so nothing was sent and the wheel did not move. The next try worked.
  The cause is not known. If it happens again, check the UART plug and wires first.
- Some `status` runs showed one broken line. In one of them one set was also incomplete and 9 sets were complete.
  This fits a port that was opened in the middle of a set. Not proven.

## BRAKE and DISABLED by hand

Owner, 2026-12-25, 12 V on, both wheels: after `stop` (BRAKE) the track is harder to turn, after RESET (DISABLED) it is
easier. So the driver really brakes the motor and really lets it go. This is a check by feeling, not a measured force.

## Traces with the logic analyzer

Connect with all power off. Only the STM32 signal pins, never M+, M- or B+.

| Channel | Pin | Signal |
|---|---|---|
| D0 / D1 | PE9 / PE11 | Left RPWM / LPWM |
| D2 / D3 | PB0 / PB1 | Right RPWM / LPWM |
| D4 / D5 | PD2 / PD3 | Left R_EN / L_EN |
| D6 / D7 | PD0 / PD1 | Right R_EN / L_EN |
| GND | GND of the Discovery board | |

2 MS/s, digital, glitch filter off. One recording of about 40 s per wheel, with that wheel powered:
RESET, forward 20 % for 1 s, backward 20 % for 1 s, RESET.
Files: `LogicAnaliz/T045 right.sal` and `LogicAnaliz/T045 left.sal`. Not recorded yet.

## Limits of this test

It is not the full acceptance (G2). It proves nothing about heat, full load or both wheels together.
