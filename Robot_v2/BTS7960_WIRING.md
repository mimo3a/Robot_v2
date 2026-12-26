# Robot V2: two motors and two BTS7960 / IBT-2 modules

Updated: 2026-12-24. The STM32 project is in `Robot_v2/` inside the Git root.

This file shows the current pins and the known connections. It is not a record of new hardware tests, and
it does not allow a motor run. Each JGB37-520 motor has its own complete IBT-2 module (H-bridge).
Sources: `Robot_v2.ioc`, `Core/Inc/main.h`, `Core/Src/main.c` and reports of the owner, marked as such.

Words used here:
- **EN**: driver enable pin (R_EN and L_EN on the module).
- **PWM**: pulse-width modulation. It sets the motor power (RPWM and LPWM on the module).
- **Pull-down**: a resistor to GND that keeps a pin Low when nobody drives it.

## Motors

| Module pin | Right motor | Left motor |
|-------------|------------------|-----------------|
| RPWM | PB0, TIM3_CH3 | PE9, TIM1_CH1 |
| LPWM | PB1, TIM3_CH4 | PE11, TIM1_CH2 |
| R_EN | PD0 | PD2 |
| L_EN | PD1 | PD3 |
| M+ | **Red** wire of the right motor | **White** wire of the left motor |
| M- | **White** wire of the right motor | **Red** wire of the left motor |
| B+ / B- | Separate motor supply; measure the real voltage | The same |
| VCC | **3V** pin of the Discovery board, not 5V (see "Power and reset") | The same |
| GND | Common signal ground of the STM32, the module and the supply | The same |

The pins match the code and the CubeMX file. The owner reported that both motors turned in an early test.
The motor wires differ on purpose: the motors are mounted as mirror images. With this wiring "forward" gave the
right encoder direction on both wheels (T045, 2026-12-25).
The names Forward and Reverse do not replace a check of the real direction. Do not swap the wheel sides
or change the known calibration without a check.

Rules for EN:
- Connect every EN pin to its own STM32 pin from the table.
- Do not connect R_EN and L_EN to each other.
- Do not connect the EN pins of different modules to each other.
- Do not tie EN to a constant 5 V. The STM32 must control all four pins PD0–PD3.

The old pins PC4/PC5 for the second motor and PB4/PB5 for EN do not belong to this robot.

Both motors use 10 kHz PWM. This is calculated from the settings:

- TIM3: 84 MHz / (83 + 1) / (99 + 1).
- TIM1: 168 MHz / (167 + 1) / (99 + 1).

TIM6 is the HAL time base. Do not use it for anything else.

## Encoders

| Signal | Right encoder | Left encoder |
|--------|----------------|---------------|
| A / C1 | PB6, TIM4_CH1 (AF2) | PA15, TIM2_CH1 (AF1) |
| B / C2 | PB7, TIM4_CH2 (AF2) | PB3, TIM2_CH2 (AF1) |
| Check by hand | Done by the owner (T010, T040) | Done by the owner (T010, T040) |
| Counts per turn of the output shaft | About 1320 | About 1322 |
| Raw counter when the wheel turns forward | Goes down (−1320) | Goes up (+1322) |
| Sign in `robot_encoder` | −1, so forward is positive | +1, forward is positive |

- The checks were done without motor power: both directions, and both encoders at the same time.
- The numbers are approximate. Do not use the value of one wheel for the other.
- Encoder speed: measured at 20 % power (about 810 counts per second). At full power about 4400 are expected,
  the firmware limit is 100000 (T046).
- PA15 and PB3 are also JTAG/SWO pins. Here TIM2 uses them, so debug over SWD (PA13/PA14).
- Before you connect an encoder, check its supply voltage and its output type, and if it needs pull-up
  resistors or a level shifter. Do not put an unknown voltage on an STM32 pin.

Details: [validation.md](specs/001-safe-motor-control/validation.md).

## Power and reset

The motors are 12 V, 200 rpm (from the order, 2026-12-24). The supply was about 12 V in T044.
Measure it before every new setup. It must not be higher than 12 V.

- The motors use a separate motor supply, not the logic supply of the STM32.
- VCC of both driver modules is on the **3V** pin (owner, 2026-12-24). The logic chip SN74HC244 on the module
  needs about 3.5 V for a sure High when it gets 5 V, but the STM32 gives only about 3 V. With 3 V supply it
  needs only about 2.1 V. Checked with 12 V and without motors: both modules
  switch correctly between DISABLED and BRAKE (T044).
- The encoder supply is on the **3V** pin too, so the encoder signals are safe for the STM32.
- Check the common ground and the signal levels of the encoders and drivers.
- All four EN pins need pull-downs. They keep EN Low during reset, when the STM32 does not
  drive the pins yet. The modules have them: 30 kOhm from each EN input to GND, measured without
  power on 2026-12-24 (about 26 kOhm on 2026-12-13). During reset EN stays at 0.1 V or less (T044).
- There must be a separate way to cut the motor power.
- The firmware does not use R_IS / L_IS. So it does not measure the motor current and cannot protect
  the motor from too much current.

## DISABLED and BRAKE are different

| Mode | R_EN / L_EN | RPWM / LPWM | Effect |
|-------|-------------|-------------|--------|
| DISABLED | Low / Low | 0 / 0 | The driver is off. The motor can roll on |
| BRAKE | High / High | Low / Low, after the timer has really taken the new value | The driver brakes the motor electrically |

- After the start both motors are DISABLED. They never start on their own. `LEFT_MOTOR_TEST` is **0**
  in the normal build.
- `Motor_Stop()` and `LeftMotor_Stop()` run before the scheduler starts. They give DISABLED, not BRAKE.
- A STOP command over the UART selects BRAKE. This was checked on the PC and on the board without motor
  power (the board answered BRAKE; the pin levels were not measured in that test). In T045 the brake was checked by hand on both wheels: the track is harder to turn. The braking force is not measured.
- The table is for the usual circuit with two BTS7960 chips. Check that your modules work like this
  before you use motor power.
- After a fault `Error_Handler()` sets PD0–PD3 Low. The PWM timers may keep running, but the drivers are off.
- BRAKE does **not** promise that the robot holds on a slope, stands still, or that both wheels react at
  the same moment.
- Never drive backwards instead of braking.
- A mode change has a fixed order: EN off, then the new PWM values, wait until the timers use them, then
  EN on. Writing 0 to the timer register alone does not prove that the output pin is already Low.

## Requirements and limits

- A normal STOP of a working system gives BRAKE and keeps it. A fault, a reset or an old MOVE during DRIVE
  gives DISABLED. If the link is lost after an accepted STOP, BRAKE stays.
- If the control makes no progress, all EN pins PD0–PD3 must really be Low within 200 ms, with the watchdog
  time and the reset included. Measured on the test image without motor power: at most 82.7 ms (T024).
- The PWM and EN signals of the two wheels (TIM1 / TIM3) must change within 1 ms of each other. Measured on
  the test image without motor power: 7.0–7.5 µs (T016). The emergency switch-off does not wait for the timers.
- Before any motor power: a measured supply voltage, checked pull-downs, the real circuit and levels of the
  module, and limits for current and heat.
- First motor runs: only by the limited rules **G1**, approved by the owner on 2026-12-24, and only after T044.
  The rules are in the [hardware contract](specs/001-safe-motor-control/contracts/hardware.md).
- Full acceptance (**G2**) also needs both encoders and a proven limit for the encoder speed.

Step-by-step list for the checks before motor power:
[T044 electrical check](specs/001-safe-motor-control/measurements/t044-electrical-check.md).

More: [hardware contract](specs/001-safe-motor-control/contracts/hardware.md),
[specification](specs/001-safe-motor-control/spec.md),
[log of checks](specs/001-safe-motor-control/validation.md).
The chip datasheet does not replace the circuit of your IBT-2 module:
[Infineon BTS7960](https://www.infineon.com/assets/row/public/documents/10/57/infineon-bts7960-ds-en.pdf).
