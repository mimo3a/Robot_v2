# Minimal host harness

Current T016 preparation: native build succeeds;59 tests PASS (9 control,30 hardware,
13 encoder,1 smoke and6 G0 probe),8 future control scenarios remain explicitly RED,67 total.
STOP/readiness tests invoke actual robot_control.c and robot_hardware.c with fake
peripherals. MOVE/link/priority dispatch and physical timing/braking remain unverified.
T016 adds modeled stage-budget boundaries/preemption/wrap/failure checks. Its
DWT execution guard does not measure real output skew; T016 stays physically open.
Separate manually armed analyzer image: [G0 pair probe](target/G0_PAIR_PROBE.md).
It is never part of normal output behavior and has not been flashed or measured.

Run from Git root `C:/RaspberryPI/Robot_v2` with a native C11 compiler and CMake/CTest:

```powershell
cmake -S Robot_v2/Tests -B Robot_v2/Tests/build
cmake --build Robot_v2/Tests/build --config Debug
ctest --test-dir Robot_v2/Tests/build -C Debug --output-on-failure
```

On Windows with Visual Studio Build Tools 2022, add
`-G "Visual Studio 17 2022" -A x64` to the configure command.
If CMake/CTest are not on PATH, use the copies that the STM32Cube extension for VS Code
installs: `%LOCALAPPDATA%\stm32cube\bundles\cmake\<version>\bin`.

For an existing T012 cache, reset its missing control adapter once with
`cmake -S Robot_v2/Tests -B Robot_v2/Tests/build -U ROBOT_CONTROL_TEST_ADAPTER`.
The T015 adapter supports nine named cases; later MOVE/link/priority cases fail
at explicit capability guards. It does not emulate those future state transitions.

T014 hardware scope: `ctest --test-dir Robot_v2/Tests/build -C Debug -L hw_brake --output-on-failure`.
For a pre-T014 cache, reset its old adapter selection once with
`cmake -S Robot_v2/Tests -B Robot_v2/Tests/build -U ROBOT_HARDWARE_TEST_ADAPTER`.
The real staging code links to fake register operations; the STM32 register port
is compiled separately for ARM. Fatal injection runs real inhibit/latch and exits
the final host halt via longjmp; no firmware test hook is introduced.

The smoke test checks only the harness: fake time rollover, GPIO state and explicit PWM commit. T007 connects the real portable encoder module to the twelve T005 scenarios plus one configuration/capture-age case. All14 tests pass (13 encoder + smoke).
There is no HAL/FreeRTOS dependency. Fake fields can be set directly by future scenario tests;
the fake is not a production driver interface or a timing-accurate STM32 simulation.

Firmware compilation and flashing are described in [BUILD.md](../BUILD.md). These host commands never flash,
connect to the board or run motors. No new compiler/dependency is downloaded by this project.

## Encoder scenarios and T007 implementation

`test_encoder.c` contains literal expected results for initialization, independent signed
wheels,16-/32-bit wrap in both directions, half-range ambiguity, int64 accumulator overflow,
20ms gap and100ms age boundaries, tick wrap, capture failure, unverified hardware/rate and
rate/zero-pulse behavior. There is no encoder reference algorithm in the fake or tests.
Direct accumulator injection covers INT64 limits without a 2^63-step loop; T007's test adapter
must propagate the observed accumulator field to the real module for this boundary test.

`support/encoder_test_adapter.h` is a test observation boundary. The default adapter is
`encoder_test_adapter.c`, which wraps Core/Src/robot_encoder.c with per-instance state.
The historical missing adapter remains available to reproduce an explicit RED stage;
CTest has no WILL_FAIL, DISABLED or skip-return-code override.

The host target compiles the actual production module; no second encoder algorithm lives
in the adapter. The cache variable `ROBOT_ENCODER_TEST_ADAPTER` selects an adapter source.
For an existing T005 build cache, reset the old selection once with
`cmake -S Robot_v2/Tests -B Robot_v2/Tests/build -U ROBOT_ENCODER_TEST_ADAPTER`.
Per-instance state remains independent; explicit init resets
position/continuity. Capture validity does not certify cable health or mechanical standstill.

From Git root, these commands select distinct scopes:

```powershell
ctest --test-dir Robot_v2/Tests/build -C Debug -R "^harness_smoke$" --output-on-failure
ctest --test-dir Robot_v2/Tests/build -C Debug -L encoder --output-on-failure
```

The first scope cannot establish encoder acceptance. The second checks portable arithmetic
and validity rules only; no board or HAL is accessed by either command. Hardware rate bounds,
left polarity/scale and physical wiring still need independent evidence.
