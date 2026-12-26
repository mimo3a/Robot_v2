# T045 first motor runs (G1)

Status (2026-12-26): **DONE** for the limited first runs (G1). Both wheels drive forward and backward, stop at once,
and stand still without a command. BRAKE and DISABLED were checked by hand. The output traces are good.
Two wiring faults were found and repaired: swapped motor wires on the left, a broken PB1 wire on the right.
Not repeated after the last repair: the encoder counts of the right wheel backward. Read them in T046.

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
So the weak backward run belongs to the right wheel only, and its cause was after the STM32 pins (see the repaired fault below).

**Seen by the owner** on the left wheel (2026-12-26): forward is the right direction; after STOP it stopped at once;
highest current on the supply 0.024 A; the wheel stood still with 12 V on and no command.

## Repaired fault: right wheel did not drive backward (2026-12-26)

- The owner saw that the right wheel did not drive backward.
- The trace of the same day shows the right signals at the STM32 pins: PB1 has 20 % for 1 s, and both EN pins are High.
  So the fault was after the STM32 pin.
- Cause: no contact in the wire from PB1 to LPWM of the right module. It measured 160 kOhm, it must be about 0 Ohm.
- Repair: the owner replaced the wire. Now it measures 0 Ohm and the right wheel drives backward.
- The bad contact may also explain the weak backward runs of 2026-12-25 (see below). This is not proven, because
  the counts were not read again after the repair. Compare them in T046: 15 % backward gave 279 counts in 1 s before,
  the left wheel gives about 540.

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
Files: `LogicAnaliz/T045 right.sal` and `LogicAnaliz/T045 left.sal`. Recorded on 2026-12-26.

### Results of the traces

One sample is 0.5 us. "PWM" is the power signal, "EN" are the two enable pins of a driver module.

| Check | Right wheel | Left wheel |
|---|---|---|
| Forward 20 % | PB0: 10000 pulses of 20 us, one every 100 us | PE9: 10000 pulses of 20 us, one every 100 us |
| Backward 20 % | PB1: the same | PE11: the same |
| Real power and time | 20 %, 1.0 s | 20 %, 1.0 s |
| Forward and backward signal High together | never (0 us) | never (0 us) |
| PWM of the other wheel during a run | Low | Low |
| EN of the other wheel during a run | Low (module off) | Low (module off) |
| Start of a run | PWM first, EN 3.5 to 4 us later | PWM first, EN 11 us later |
| Stop | last pulse ends, EN goes Low 40 to 50 us later, EN High again after 20 us (BRAKE) | the same |
| Start backward from BRAKE | EN Low for 35 us, then EN High with the new direction | the same |
| RESET in BRAKE | all four EN pins go Low together and stay Low | the same |

So the outputs do what the design says: the driver is off while the direction changes, and STOP is BRAKE
(both PWM signals Low, EN High), not a drive in the other direction.

Two notes:
- During RESET, PB1 (right LPWM) reads High for 0.17 to 0.32 s, until the firmware starts. The pin is not driven at
  that time, so its level is not defined. The EN pins are Low during all of this time, so the driver stays off.
  This is why the 30 kOhm pull-downs on EN are needed.
- The left recording ended after 40 s, before the last RESET. The RESET at its start shows the same thing.

These traces show the signals of the STM32 only. They do not show the motor current. The only current value is the
highest reading on the lab supply.

## Limits of this test

It is not the full acceptance (G2). It proves nothing about heat, full load or both wheels together.
