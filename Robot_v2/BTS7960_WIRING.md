# Two motors with two BTS7960 (IBT-2) modules

Each motor requires its own complete BTS7960 H-bridge module.

| Module input | Motor A module | Motor B module |
| --- | --- | --- |
| RPWM | STM32 PB0 | STM32 PC4 |
| LPWM | STM32 PB1 | STM32 PC5 |
| R_EN and L_EN (joined on that module) | STM32 PB4 | STM32 PB5 |
| VCC | Regulated 5 V logic supply | Regulated 5 V logic supply |
| GND | Common STM32 / supply ground | Common STM32 / supply ground |
| M+ / M- | Motor A terminals | Motor B terminals |
| B+ / B- | Motor power supply + / - | Motor power supply + / - |

Do not tie EN inputs to 5 V: this firmware drives them from GPIO.
Motor power comes from the motor supply, not the STM32 board's logic rail.
Verify that your module accepts STM32 3.3 V control levels; if its input
buffer requires 5 V logic, use a suitable level shifter on all control inputs.
Use external pull-downs on EN inputs to keep the bridges disabled while the
STM32 is resetting and its pins are inputs.
R_IS and L_IS are unused by this firmware.

The existing startup demonstration is preserved: wait 1 second, run both
motors forward at full speed for 2 seconds, then disable both modules and
remain stopped. RPWM and LPWM use digital levels, not variable-speed PWM.
Stop disables R_EN/L_EN before clearing RPWM/LPWM, allowing the motors to
coast. Actual rotation direction depends on the motor terminal wiring.

Pin assignments are also stored in Robot_v2.ioc for CubeMX regeneration.
Motor code remains inside USER CODE sections in main.c.

Module pin reference:
https://robu.in/wp-content/uploads/2024/12/SmartElex-BTS7960-DC-Motor-Driver-Module-Manual.pdf
