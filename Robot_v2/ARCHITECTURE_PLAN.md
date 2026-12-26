# Plan for the future Robot V2

Status: **a plan**, agreed with the owner on 2026-12-16. Nothing about the Raspberry Pi and ROS 2 is
built or tested yet. The current work is the feature
[001-safe-motor-control](specs/001-safe-motor-control/tasks.md).

## Overview

The robot has two levels. Each one has its own job.

```text
┌───────────────────────── Raspberry Pi 5, 8 GB ─────────────────────────┐
│ Ubuntu 24.04 + ROS 2 Jazzy                                             │
│                                                                        │
│  camera + AI HAT+ (Hailo) ──> finds objects                            │
│  lidar / depth camera     ──> SLAM Toolbox (map) ──> Nav2 (route)      │
│                                                         │              │
│                              diff_drive_controller (ros2_control)      │
│                              robot speed -> wheel speeds,              │
│                              odometry from the encoders                │
│                                                         │              │
│                              link driver (hardware interface)          │
└─────────────────────────────────────────────────────────┬──────────────┘
                                                          │ UART, 3.3 V,
                                                          │ our protocol
┌─────────────────────────── STM32F407 Discovery ─────────┴──────────────┐
│ FreeRTOS                                                               │
│  link (frames, CRC, sessions, command numbers) -> motor control        │
│  -> two BTS7960 -> JGB37-520 motors;  encoders TIM2 / TIM4             │
│  watchdog, emergency switch-off, 500 ms for every command              │
└────────────────────────────────────────────────────────────────────────┘
```

## The STM32: a simple and safe motor board

It does this:
- takes MOVE / STOP commands over UART and answers with ACK;
- drives both wheels, brakes them and switches them off;
- reads the encoders and sends their values (telemetry);
- keeps the robot safe **on its own**, without trusting the Raspberry Pi:
  - without a new command the motors go off after 500 ms;
  - STOP is more important than any MOVE;
  - the watchdog (IWDG) restarts the board if it hangs;
  - after a fault all EN pins (driver enable) go off at once.

It does not do navigation, maps, camera or route planning. That is the job of the Raspberry Pi.

Why: if the Raspberry Pi hangs, restarts or loses the link, the motors still stop. Safety does not
depend on a complex program on the Pi.

## The Raspberry Pi 5: the brain of the robot

| What | With | Note |
|-----|-----|------------|
| System | Ubuntu 24.04 | Officially supported on the Pi 5 |
| ROS 2 | Jazzy | Long support (until 2029) |
| Wheel control | `ros2_control` + `diff_drive_controller` | The standard for a robot with two driven wheels |
| Map | SLAM Toolbox | Needs a lidar or a depth camera |
| Navigation | Nav2 | Follows the map and drives around obstacles |
| AI camera | Raspberry Pi AI HAT+ (Hailo) | The accelerator finds the objects, so the processor stays free |
| Viewer | RViz on a normal PC over the network | Not needed on the Pi |

## Link between the Raspberry Pi and the STM32

- Wires: UART with 3.3 V levels on both sides (GPIO14/GPIO15 on the Pi 5) and a common ground.
  Check the wiring before the first start.
- Protocol: our own, see [contracts/motor-link.md](specs/001-safe-motor-control/contracts/motor-link.md).
  It is written, tested on the PC and checked on the board with a UART adapter (T027–T043).
- The Pi needs a **link driver** for `ros2_control` (a hardware interface). It:
  - turns the commands of `diff_drive_controller` into MOVE / STOP frames;
  - reads the encoder telemetry and gives it to ROS for the odometry.
- For now a Python program on the PC talks to the board (`Tools/motor_bench.py`, T034). The ROS 2 driver
  can be based on it later.

## Options we did not choose

| Option | Why not |
|---------|------------------|
| MAVLink | Made for drones and autopilots; ROS 2 does not use it directly |
| micro-ROS on the STM32 | Heavy: needs dynamic memory, 20–30+ KB and a complex build with Docker. We can look at it again if the STM32 must become a full ROS node |
| Modbus RTU | No command numbers and no protection against repeats; commands and telemetry only by polling |
| CAN / CANopen | Needs extra hardware on both boards |
| USB Host on the STM32 | Removed on 2026-12-16: not needed, and its task once crashed the firmware |

## Open questions (decide later)

1. **Wheel speed instead of percent.** `diff_drive_controller` and Nav2 ask for a speed (radians per
   second), but our MOVE command sets the motor power in percent. We need a speed controller (PID) that
   uses the encoders. The STM32 is the better place: it is closer to the encoders and motors and runs more
   often. This is a separate future task, and it changes the protocol.
2. **Rate.** MOVE and telemetry now run 10 times per second. For good odometry ROS often uses 50–100 Hz.
   A higher rate changes the protocol and the UART load, so it must be decided in a specification.
3. ~~**A ticket before every MOVE.**~~ Decided on 2026-12-16: no more tickets for motion.
   The driver on the Pi must send only the newest command and must not build a queue.
4. **Sensors for the map:** which lidar or depth camera.
5. **Gyroscope (IMU):** a separate module. The accelerometer on the Discovery board is not used: its start
   code was removed on 2026-12-16. If a new module uses the same SPI1 pins, pin PE3 must be set High.
6. **Power for the Raspberry Pi 5:** it needs a stable 5 V, 5 A supply, separate from the motors.

## Order of work

1. Finish feature 001 (safe motor control):
   - T001–T043: firmware, link, encoders, telemetry and checks without motor power. **Done.**
   - T044–T046: electrical checks, first short motor runs and measurements with one running motor. **Done.**
   - T047–T049: full acceptance with both motors, heat check and final documents. Open.
2. Raspberry Pi 5: install Ubuntu 24.04 and ROS 2 Jazzy, connect the UART and check the link with the
   bench tool from the PC.
3. Wheel speed controller and odometry (a new feature with its own specification).
4. Driver for `ros2_control` on the Pi, `diff_drive_controller`, driving by speed commands.
5. Lidar, SLAM Toolbox, Nav2.
6. Camera and AI HAT+.

Every new step is a separate Spec Kit feature: specification, plan, tasks and tests.
