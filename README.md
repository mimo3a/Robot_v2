# Robot V2

A mobile robot on tracks with two control levels:

- **STM32F407 Discovery**: controls the motors and encoders. Written in C with STM32 HAL and FreeRTOS.
- **Raspberry Pi 5, 8 GB** (planned, not connected yet): ROS 2 Jazzy, Nav2 navigation, maps and an
  AI camera. See [ARCHITECTURE_PLAN.md](Robot_v2/ARCHITECTURE_PLAN.md).

![Robot V2 prototype](docs/Oct%204,%202026,%2009_45_28%20PM.jpg)

**Status on 2026-12-26 (tasks T001–T046 are done):** the firmware, the UART link, the telemetry and the
emergency switch-off were checked on the board **without motor power**. The first short motor runs are done:
one wheel at a time, up to 20 % power, tracks in the air. Time, memory and the UART link were measured while a motor
ran. Next step: the full acceptance with both motors (T047).

| Chassis | Top view |
|---|---|
| ![Robot V2 chassis](docs/Oct%204,%202026,%2009_45_14%20PM.jpg) | ![Robot V2 top view](docs/Oct%204,%202026,%2009_45_50%20PM.jpg) |

## Where to find things

The STM32 project is in the folder `Robot_v2/`. Paths in this file start at the Git root.

- [Wiring of the motor drivers, motors and encoders](Robot_v2/BTS7960_WIRING.md)
- [How to build, flash and debug](Robot_v2/BUILD.md)
- [Plan for the Raspberry Pi 5, ROS 2, navigation and camera](Robot_v2/ARCHITECTURE_PLAN.md)
- [Specification of safe motor control](Robot_v2/specs/001-safe-motor-control/spec.md)
- [Plan](Robot_v2/specs/001-safe-motor-control/plan.md) and
  [tasks](Robot_v2/specs/001-safe-motor-control/tasks.md)
- [Log of all checks and their limits](Robot_v2/specs/001-safe-motor-control/validation.md)
- [Review of the first version, open points and decisions](Robot_v2/specs/001-safe-motor-control/review.md)
- [Project rules (constitution)](Robot_v2/.specify/memory/constitution.md)

## Hardware

Each **JGB37-520** motor has its own **BTS7960 / IBT-2** driver module.
EN means driver enable pin. PWM means pulse-width modulation (it sets the motor power).

| Part | Pins / timer | Status |
|------|--------------|--------|
| Right motor | RPWM PB0 TIM3_CH3; LPWM PB1 TIM3_CH4; R_EN PD0; L_EN PD1 | Set in code and CubeMX; the owner reported that the motor turned in an early test |
| Left motor | RPWM PE9 TIM1_CH1; LPWM PE11 TIM1_CH2; R_EN PD2; L_EN PD3 | Set in code and CubeMX; the owner reported that the motor turned in an early test |
| Right encoder | A/C1 PB6 TIM4_CH1; B/C2 PB7 TIM4_CH2 | Checked by turning the wheel by hand (T010, T040); about 1320 counts per turn of the output shaft |
| Left encoder | A/C1 PA15 TIM2_CH1; B/C2 PB3 TIM2_CH2 | Checked by turning the wheel by hand (T010, T040); about 1322 counts per turn of the output shaft |
| Motor PWM | TIM1 and TIM3, 10 kHz each | Calculated from the settings |
| HAL time base | TIM6 | Do not change |
| Motor power | Separate supply, 12 V motors | The motor type is from the order; the supply was about 12 V in T044 |

- Every EN pin has its own STM32 pin. Do not use the old EN jumpers and do not tie EN to power.
- Before any run with motor power, check these points with the [wiring guide](Robot_v2/BTS7960_WIRING.md):
  signal levels of the modules and encoders, external pull-down resistors on EN, common ground,
  and a separate way to cut the motor power.
- PA15 and PB3 are used by the left encoder, not by JTAG/SWO. Debugging over SWD (PA13/PA14) still works.
- Each encoder has its own scale. The encoder speed was measured at 20 % power (T046).
  Position and delta are now switched on for both wheels and checked on the board.

## What the firmware does now

A test on the PC is not the same as a test on the board.
[validation.md](Robot_v2/specs/001-safe-motor-control/validation.md) says what was measured where.

- After the start both motors are off (DISABLED). They never start on their own.
  `LEFT_MOTOR_TEST` is **0** in the normal build.
- Every 10 ms `motorTask` reads both encoders (TIM2 and TIM4), checks how old the last drive command
  is, and feeds the watchdog (IWDG, independent watchdog) at the end of each good cycle.
- Motor control is in portable code (`robot_control.c`, `robot_hardware.c`):
  - The states are DISABLED (driver off, the motor rolls freely), BRAKE, DRIVE and FAULT.
  - A mode change has a safe order: EN off, both PWM signals to 0, new values, EN on.
  - A speed change in the same direction keeps the driver on (decision of 2026-12-16).
  - Without a new command DRIVE ends after 500 ms.
  - After a fault (`Error_Handler` or a processor fault) all EN pins PD0–PD3 go off at once.
- `defaultTask` only blinks the green LED LD4.
- UART link on USART2, 115200 baud: the board takes HELLO / OPEN / MOVE / STOP and answers with
  OFFER / OPENED / ACK. Every line has a CRC (check sum). See the
  [protocol](Robot_v2/specs/001-safe-motor-control/contracts/motor-link.md). The link opens only if
  the random number generator made a boot ID and the UART receiver runs.
- Telemetry (STATE, ENC L, ENC R) goes out every 100 ms.

USB Host, I2S3 audio and the SPI1 accelerometer were removed with CubeMX on 2026-12-16. They were
not needed, and a problem at their start could stop the firmware.

## Safety requirements

- A normal STOP selects BRAKE and keeps it, as long as the control works.
- A fault, a restart or an old drive command during DRIVE gives DISABLED.
- BRAKE does not promise that the robot holds on a slope, stands still, or that both wheels react
  at the same moment.
- If the control fails, all EN pins PD0–PD3 must really be Low within 200 ms. This time includes the
  watchdog and the restart.
- The two wheels (TIM1 and TIM3) must get a change within 1 ms of each other. The emergency
  switch-off does not wait for the timers.

Measured on the board without motor power:

| What | Result | Limit |
|---|---|---|
| EN off after the program hangs (T024) | at most 82.7 ms | 200 ms |
| Difference between the wheels (T016) | 7.0–7.5 µs | 1 ms |
| Longest work in one 10 ms cycle (T043) | 1.849 ms | 2 ms |
| Gap between telemetry sets on the board (T043) | 100 ms | 200 ms |
| Free stack of the tasks (T043) | 58 % or more | 25 % |

The first short runs (T045) showed that both wheels drive, stop and brake. Braking force, heat, motor current and
work under load are **not measured yet** (T047–T048).

## Build and flash

CMake builds the firmware, in VS Code on the PC and in GitHub Actions. [BUILD.md](Robot_v2/BUILD.md)
explains the setup. In short, from the folder `Robot_v2`:

- `./build.ps1` builds the normal firmware. It never touches the board.
- `F5` in VS Code writes the firmware to the board and starts debugging. Disconnect the motor power first.

Do not use just any Arm GCC from PATH. On the development PC there is also an old GCC 10.2.1.
The project uses GCC 13.3.1.

Until December 2026 the project was built with CubeIDE. T001 recorded the first build with those tools
(GCC 13.3.1, GNU Make 4.4.1, Debug `gnu11`). A good build does not prove that the board was flashed or
that the hardware was checked.

**Tests on the PC, no board needed:** see [Tests/README.md](Robot_v2/Tests/README.md). On 2026-12-24
209 of 209 pass.

**All four images** (normal, G0 for the logic analyzer, fault injection, load measurement), from the
folder `Robot_v2`: `python -I Tests/target/build_g0_pair_probe.py --profile all`

**Bench tool** to talk to the board: `Robot_v2/Tools/motor_bench.py`. This example only listens and
sends nothing: `python Robot_v2/Tools/motor_bench.py --port COM3 status`

## History

This part is about the old robot. **Do not use it for wiring.** The current pins are in the table above.

- The first version used an L298N driver, motor A on PB0/PB1, motor B on PC4/PC5 and EN jumpers. Its
  demo waited 1 s, drove for 2 s and stopped. Do not use its EN wiring, power or sequence with the
  IBT-2 modules.
- Two motor signals moved from PB4/PB5 to PC4/PC5, because PB4 is a JTAG pin and the motor moved for a
  moment during reset. These pins have nothing to do with the left motor of today (TIM1).
- `MOTOR_GPIO_Port` was once defined twice, and the second definition replaced the first. So every
  motor must keep its own port and pin names.
- A USB power bank switched itself off, and the board restarted again and again. Check the board supply on
  the real robot. After a restart EN must stay off, and the motors must not start on their own.

Old commits: `4958b85` added the motor PWM, the TIM4 encoder and the TIM6 time base. `f8b2e5f` added the
left motor on TIM1 and an optional test flag. A commit proves a code change, not a hardware check.

## Folders

```text
README.md                              this file, Git root
docs/                                  photos of the robot
.github/workflows/ci.yml               build and tests on GitHub
Robot_v2/
  Robot_v2.ioc                          STM32CubeMX settings
  CMakeLists.txt, CMakePresets.json     firmware build; CubeMX makes cmake/
  build.ps1, BUILD.md                   build script and guide
  Core/Inc/, Core/Src/, Core/Startup/   STM32 firmware
  Drivers/, Middlewares/                HAL, CMSIS, FreeRTOS
  Tests/                                tests on the PC; Tests/target/ has the test images
  Tools/                                bench tool, scripts for logic analyzer files
  ARCHITECTURE_PLAN.md                  plan for the Pi 5 and ROS 2
  BTS7960_WIRING.md                     wiring and its status
  .specify/                             Spec Kit and project rules
  specs/001-safe-motor-control/         specification, plan, tasks and test results
```
