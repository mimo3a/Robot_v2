# T045 first motor runs (G1)

Status (2026-12-25): **OPEN. No run yet.**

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
3. Connect the motor of this wheel: red wire to M+, white wire to M-. The other motor stays disconnected.
4. Connect 12 V to the module of this wheel only. Check plus and minus.
5. Connect USB. The green LED blinks. Press RESET once.

## Order for one wheel

Keep one hand at the 12 V switch. Commands for the right wheel, from the folder `Robot_v2`.
For the left wheel use `--left 10 --right 0`.

| Step | Do | Expected |
|---|---|---|
| 1 | Switch 12 V on, send nothing, wait 10 s | The wheel stands still. Current near 0 |
| 2 | `python Tools/motor_bench.py --port COM3 status --print-every 10` | Write down the `raw` value |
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
| | | | | | | | |

## Limits of this test

It is not the full acceptance (G2). It proves nothing about heat, full load or both wheels together.
