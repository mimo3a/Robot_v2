# Robot V2 — T043 load measurement test image

Measures time and memory of the real firmware on the board.
**Motor power must be physically disconnected.** The traffic below switches the EN (driver
enable) and PWM (pulse-width modulation) pins on.

The only exception is T046, with its own rules and commands: see
[t046-powered-measure.md](../../specs/001-safe-motor-control/measurements/t046-powered-measure.md).
There the results are read without a debug session:
`python Tools/read_load_measure.py --motor-power-off`.

The control code is the same as in the normal image. The test image only adds counters around
one 10 ms cycle and a memory check once per second. The memory check is not part of the
measured work time.

## Limits

| Value in `loadMeasure` | Limit |
|---|---|
| `work_max_us` | 2000 µs, interrupts included |
| `sample_gap_max_ms` | 20 ms |
| `telemetry_gap_max_ms` | 200 ms |
| `rx_overflows`, `uart_errors`, `frames_refused`, `replies_dropped` | 0 |
| `bad_lines` | 0 |
| `memory.task[i].min_free_percent` | at least 25 % for every task |
| `memory.heap_min_free_bytes` | at least 2048 bytes |

`rx_lines` and `rx_bytes` count everything that arrived since the restart. load-check prints how
much it sent. Fewer bytes on the board mean that bytes were lost on the way. The same number of
bytes with `bad_lines` above 0 means that bytes were changed on the way. `bad_line` keeps the
newest four broken lines.

`period_min_us` and `period_max_us` should be near 10000. They have no own limit.
`extra_replies_dropped` and `telemetry_waits` may be above 0: the link does this on purpose.

## Run

1. Disconnect the motor power. Connect ST-LINK and the UART adapter.
2. In VS Code choose **F407: load measurement firmware (motor power OFF)** and press F5.
   When the program stops in main, press F5 again.
3. In a terminal, from the Git root (COM3 is an example):

   ```powershell
   python Robot_v2/Tools/motor_bench.py --port COM3 load-check --no-motor-power
   ```

   ```powershell
   python Robot_v2/Tools/motor_bench.py --port COM3 link-check --no-motor-power
   ```

4. Only after both have finished press Pause (F6). Do not pause earlier: bytes that arrive
   while the CPU stands still are lost, and `uart_errors` then shows a false problem.
5. Add `loadMeasure` to the Watch view, open it and `memory` and `task`, and save a screenshot.

`verdict` must be `ROBOT_LM_PASS`. With `ROBOT_LM_FAIL`, `problems` names the broken limits.
Press RESET (or start again) before a new run: the values are kept until a restart.

Do not judge `load-check` by the simulator (`--sim`) in a full 30 s run. Simulator time runs
faster than real time, so the check of the OFFER limit fails there.

## Build without VS Code

`./build.ps1 -Preset Measure`, or with all checks
`python Tests/target/build_g0_pair_probe.py --profile lm`. Neither one flashes the board.
