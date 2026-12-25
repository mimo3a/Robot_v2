# T044 electrical check before the first motor run

Status (2026-12-25): **DONE.** The wiring is good enough for the limited first runs in T045 (G1).
Two faults were found and repaired: flux between LPWM and L_EN on the left side, and a bad left driver module.
All values are reports from the owner. Where the owner gave no number, the table says so.

This check answers one question: is the wiring safe enough for the first short motor runs (T045)?
The rules for those runs are G1 in the [hardware contract](../contracts/hardware.md).
No motor runs in T044. In part 5 the motor supply is on, but **both motors are disconnected**.

You need: a multimeter, a laboratory supply with current limit, one 10 kOhm resistor, the UART adapter.

## Rules

- Do the parts in this order. If a value is outside its limit, stop, switch everything off and write it down.
- Change wires only with all power off: motor supply off, USB cables out.
- Measure resistance only with all power off.
- Voltages are measured against GND of the Discovery board, unless the table says something else.
- Hold only one probe tip on a pin at a time. A slip between two pins can damage the board.
- Use the normal firmware (preset Debug). Do not start a debug session.

## Part 1: read the labels (all power off)

| No. | What | Limit | Right | Left |
|---|---|---|---|---|
| 1.1 | Voltage on the motor label | Must be readable or known from the seller | 12 V (from the order) | 12 V (from the order) |
| 1.2 | Current on the motor label or seller page (normal / stall) | Write "unknown" if not given | Seller page: 0.04 A no load, 0.3 A normal, 1.4 A stall | The same |
| 1.3 | Text on the small logic chip of the driver module (near the 8 signal pins) | See the note | SN74HC244 (photo of one module) | 74HC244 (new module) |
| 1.4 | Allowed motor voltage of the module (label or seller page) | Not lower than 1.1 | Seller page: 6-27 V | The same |
| 1.5 | Heat sink on the module | Fixed, touches no other metal | Yes | Yes |

**Facts from the seller pages** (screenshots from the owner, 2026-12-24; these are not measurements):

- The owner checked the order on 2026-12-24: the motors are **12 V, 200 rpm**. (The seller screenshot shows
  another variant, 600 rpm.)
- In the seller table 200 rpm means gear ratio 30. This fits our count of about 1320 per turn:
  11 pulses x 4 x 30 = 1320. The 11 pulses per motor turn are typical for this encoder, but the seller
  page does not show them.
- At 200 rpm an encoder gives about 4400 counts per second. The design limit is 100000. T046 must measure it.
- The seller writes that the motor must not be blocked (stall is not allowed).
- Motor cable: red and white = motor, blue = encoder plus, black = encoder minus, yellow and green = signals.
- Encoder supply: 3.3-5 V. The 3V pin of the Discovery board gives about 3 V, a little less. So 3.2, 3.3 and
  3.4 matter: the signals must be clean at this voltage.
- Driver module: VCC 5 V, input level 3.3-5 V, 43 A maximum. 43 A is not a value for long use.
- The seller shows R_EN and L_EN tied to 5 V. **Do not do this here.** The STM32 must be able to switch them off.

**Same colours, different meaning.** Our driver signal cables also use blue, yellow, green and white
(RPWM, R_EN, LPWM, L_EN). In the motor cable blue is encoder plus and white is a motor wire with motor
voltage. Label the plugs. A motor wire on an STM32 pin destroys the board.

Note for 1.3: the module logic gets 5 V, but the STM32 gives only about 3 V.
- Chip name with **HCT** or **AHCT**: made for this case. Good.
- Chip name with **HC** or **AHC** only: at 5 V it wants about 3.5 V for a sure High. It may work on the
  bench and still fail later. Finish parts 2-4, then stop before part 5. We must decide first.
- Another name or not readable: send a photo.

**Result for 1.3:** the photo of 2026-12-24 shows **SN74HC244** on one module, so this is the HC case.
- The TI datasheet asks for at least 3.15 V at 4.5 V supply and 4.2 V at 6 V supply. That is about 3.5 V at
  5 V supply. The STM32 gives only about 3 V. So High is not guaranteed.
- Decision and change by the owner, 2026-12-24: VCC of both modules is now on the **3V** pin of the Discovery
  board, not on 5V. The seller asks for 5 V, so part 5 must prove that the module works this way.
  The chip works from 2 V to 6 V. At 3 V it needs only about 2.1 V for High.
- The chip then gives almost 3 V to the BTS7960. The BTS7960 datasheet asks for at most 2.15 V.
- The encoder supply was on 5V before and is now on **3V** too, so their signals stay at about 3 V.
  The hand checks T010 and T040 were done before this change. So 3.9 repeats the encoder check.

## Part 2: resistance (all power off)

Unplug the signal connectors of both drivers and the motor wires M+ / M- for this part.

| No. | Measure between | Limit | Right | Left |
|---|---|---|---|---|
| 2.1 | R_EN and GND of the module | 1-50 kOhm | 30 kOhm | 30 kOhm |
| 2.2 | L_EN and GND of the module | 1-50 kOhm | 30 kOhm | 30 kOhm |
| 2.3 | R_EN and VCC of the module | Much higher than 2.1 | 1.3 MOhm | 1.3 MOhm |
| 2.4 | L_EN and VCC of the module | Much higher than 2.2 | 1.3 MOhm | 1.3 MOhm |
| 2.5 | B+ and B- of the module | Not a short circuit. The value may rise slowly, because a capacitor charges | 4.4 MOhm | 4.4 MOhm |
| 2.6 | The two wires of the motor. Turn the shaft a little, measure 3 times, write the lowest value | Not 0, not open | 7.1 Ohm | 7.1 Ohm |
| 2.7 | Each motor wire and the metal case of the motor | Open | No contact | No contact |

Why 2.1 and 2.2 are measured again: on 2026-12-13 all four EN inputs had about **26 kOhm** to GND.
Later the value 2.6 kOhm was mentioned. Both are safe, but the record must have the right number.

The value in 2.6 gives the highest possible motor current: voltage divided by resistance.
Example: 12 V / 6 Ohm = 2 A.

It also checks the motor type. With 1.4 A stall current from the seller page we expect roughly
4 Ohm for a 6 V motor, 9 Ohm for 12 V and 17 Ohm for 24 V. So we expect roughly 9 Ohm here.
If the value is near 4 Ohm, stop: it may be a 6 V motor.

**Result of part 2 (owner, 2026-12-24): all values are good.** The owner confirmed that the same numbers are
valid for both sides.
- 2.1, 2.2: the photo shows resistors marked 303, which means 30 kOhm.
- 2.6: plausible for a 12 V motor. Highest current: 12 V / 7.1 Ohm = about 1.7 A.

Now plug the signal connectors in again. The motors stay disconnected.

| No. | Measure between | Limit | Right | Left |
|---|---|---|---|---|
| 2.8 | GND of the Discovery board and GND of the module | Below 1 Ohm | 0 Ohm | 0 Ohm |
| 2.9 | GND of the Discovery board and B- of the module | Below 1 Ohm | 0 Ohm | 0 Ohm |
| 2.10 | GND of the Discovery board and GND of the encoder | Below 1 Ohm | 0 Ohm | 0 Ohm |

## Part 3: logic power only

Motor supply disconnected from B+. Motor wires disconnected from M+ / M-.

Before you connect USB, with all power off:

| No. | Measure between | Limit | Value |
|---|---|---|---|
| 3.0a | 3V pin and 5V pin of the Discovery board | Not a short circuit | No short circuit |
| 3.0b | 3V pin and GND | Not a short circuit | No short circuit |

Now connect USB to the Discovery board.

| No. | What | Limit | Right | Left |
|---|---|---|---|---|
| 3.1 | VCC of the driver module | 2.8-3.4 V | 2.9 V | 2.9 V |
| 3.2 | Supply pin of the encoder | 2.8-3.4 V | 2.9 V | 2.9 V |
| 3.3 | Encoder signal A, wheel turned slowly by hand: lowest / highest value | Below 0.5 V / 2.4-3.4 V | OK (no numbers given) | OK (no numbers given) |
| 3.4 | Encoder signal B, the same way | Below 0.5 V / 2.4-3.4 V | OK (no numbers given) | OK (no numbers given) |
| 3.5 | R_EN at the module, after the start | Below 0.3 V | 0.01 V | 0.01 V |
| 3.6 | L_EN at the module, after the start | Below 0.3 V | 0.01 V | 0.01 V |
| 3.7 | R_EN at the module, while you hold the black RESET button | Below 0.3 V | 0.01 V | 0.01 V |
| 3.8 | L_EN at the module, while you hold the black RESET button | Below 0.3 V | 0.01 V | 0.01 V |
| 3.9 | Encoder with `motor_bench.py status`: the count changes when you turn the wheel by hand, up in one direction, down in the other | About 1320 per turn | -1316 | +1320 |

3.9 in detail (owner, 2026-12-24, encoders on 3V): one turn forward by hand, one wheel per run of 20 s.
- While one wheel turned, the counter of the other wheel did not change.
- Each run had 200 complete telemetry sets, no broken line and no board restart.
- An earlier run got no data at all from the board. The next runs were good. The cause was not reported.

3.7 and 3.8 are important. During reset the STM32 does not drive these pins. Only the resistors on
the module keep the driver off.

## Part 4: BRAKE signals, still without motor supply

Send STOP. The board then keeps BRAKE, also after the program has ended. In PowerShell, from the folder
`Robot_v2`:

```powershell
python Tools/motor_bench.py --port COM3 stop
```

| No. | What | Limit | Right | Left |
|---|---|---|---|---|
| 4.1 | R_EN at the module | 2.7-3.4 V | OK | OK |
| 4.2 | L_EN at the module | 2.7-3.4 V | OK | **2.3 V, FAIL** |
| 4.3 | RPWM at the module | Below 0.3 V | OK | OK |
| 4.4 | LPWM at the module | Below 0.3 V | OK | **1.8 V, FAIL** |
| 4.5 | R_EN and L_EN after one press of RESET | Below 0.3 V | OK | OK |

**Problem found (owner, 2026-12-24):** in BRAKE the left L_EN is too low and the left LPWM is not Low.
"OK" in the table means that the owner reported the value as good, without a number.
- Likely cause, **not proven yet**: a connection between LPWM (PE11) and L_EN (PD3) on the left side.
  In BRAKE the STM32 drives L_EN High and LPWM Low. If the two wires touch, both end up in between.
  LPWM and L_EN are neighbours on the module header (pins 2 and 4) and in our cable plug.
- Why it matters: 1.8 V is close to the switching point of the logic chip. The driver could then drive the
  motor instead of braking it.
- Plan at that time: power off, measure the resistance between LPWM and L_EN, find the place, repair it, and repeat
  parts 3.5-3.8 and all of part 4 for the left side.
- **Repair (owner, 2026-12-24):** the owner cleaned the flux (soldering residue) from the board and reports that
  everything is good now. So the fault was on the board, not in the firmware. The table above shows the values
  from before the repair.

Values after the repair, before part 5 starts:

| No. | What | Limit | Left |
|---|---|---|---|
| 4.6 | L_EN in BRAKE | 2.7-3.4 V | 2.9 V |
| 4.7 | LPWM in BRAKE | Below 0.3 V | 0.1 V |
| 4.8 | LPWM to L_EN, all power off | About the same as on the right side | 54-58 kOhm |

4.8 is good: each input has about 30 kOhm to GND, so two inputs in a row give about 60 kOhm. The unwanted
connection is gone.

## Part 5: motor supply on, both motors disconnected

Start this part only if parts 1-4 are good.

Prepare the supply before you connect it to the robot:

| No. | What | Limit | Value |
|---|---|---|---|
| 5.1 | Output voltage, set and measured with the multimeter | Not higher than the lowest value in 1.1 | About 12 V (11.9 V seen at M+) |
| 5.2 | Current limit | 0.2 A for this part | |

Then:

1. Switch the supply off. Check that M+ and M- of both modules are free and cannot touch anything.
2. Connect the supply to B+ and B- of **one** module. Check plus and minus twice.
3. Connect USB, wait until the board runs, then press RESET once. The drivers are now off (DISABLED).
4. Switch the motor supply on. If the current stays at the limit for more than one second, switch it off.

| No. | What | Limit | Right | Left |
|---|---|---|---|---|
| 5.3 | Voltage between B+ and B- | Same as 5.1, and the right polarity | OK (no numbers given) | OK, new module (no numbers given) |
| 5.4 | Current shown by the supply | Below 0.05 A | OK (no numbers given) | OK, new module (no numbers given) |

Next, check that the module really understands the STM32 signals. Connect the 10 kOhm resistor between B+
and M+. Measure the voltage between M+ and B-. Then move the resistor to M- and measure M- to B-.
Switch the motor supply off each time before you move the resistor.

| No. | What | Limit | Right | Left |
|---|---|---|---|---|
| 5.5 | M+ after RESET (DISABLED) | More than 80 % of 5.3 | OK (no numbers given) | OK, new module (no numbers given) |
| 5.6 | M- after RESET (DISABLED) | More than 80 % of 5.3 | OK (no numbers given) | OK, new module (no numbers given) |
| 5.7 | M+ after the `stop` command (BRAKE) | Below 0.2 V | OK (no numbers given) | OK, new module (no numbers given) |
| 5.8 | M- after the `stop` command (BRAKE) | Below 0.2 V | OK (no numbers given) | OK, new module (no numbers given) |
| 5.9 | M+ after RESET again | More than 80 % of 5.3 | OK (no numbers given) | OK, new module (no numbers given) |

Why this works: in DISABLED the driver lets go of the motor pins, so the resistor pulls the pin up.
In BRAKE the driver connects both motor pins to B-, so the voltage goes to almost 0.

**Old left module (owner, 2026-12-25), removed after this test:**

| No. | Value | Assessment |
|---|---|---|
| 5.3, 5.4 | Reported against the limits: about 12 V, below 0.05 A | Exact values not given |
| 5.5 | 11.9 V | Good |
| 5.7 | About 0 V | Good |
| 5.9 | 11.9 V | Good |
| 5.6 | **0.176 V** | **FAIL**, more than 9.6 V was expected |
| 5.8 | 0 V | No proof while 5.6 is wrong |

M+ works. M- does not: the check was repeated with the voltage at three points (resistor at B+: 12 V,
resistor at M-: about 0 V, M- screw: about 0 V). So the resistor has 12 V, but M- is held near B-.
- Estimate: 0.176 V with 10 kOhm to 12 V means a path of about 150 Ohm from M- to B-. This is a calculation,
  not a measurement.
- Possible causes, **not proven yet**: solder or flux near the M- terminal, a wire still connected to M-,
  a wrong EN signal, or a damaged BTS7960 chip.
- **Repair (owner, 2026-12-25):** the left module was replaced. The owner reports that all values now match the
  table. The cause inside the old module was not found. Do not use the old module again.

The left values in parts 1-4 were measured with the old module. So these points are repeated for the new one:

| No. | What | Limit | New left module |
|---|---|---|---|
| 5.12 | Text on the logic chip, VCC pin used | HC244: VCC on 3V | 74HC244; VCC on 3V |
| 5.13 | R_EN and L_EN to GND, all power off | 1-50 kOhm | 30 kOhm |
| 5.14 | R_EN and L_EN while RESET is held | Below 0.3 V | 0.1 V |
| 5.15 | After `stop`: R_EN and L_EN / RPWM and LPWM | 2.7-3.4 V / below 0.3 V | 2.9 V / 0.1 V |

Last, check the power switch:

| No. | What | Limit | Right | Left |
|---|---|---|---|---|
| 5.10 | Motor supply off: B+ to B- after 10 s | Below 1 V. If it is higher, write the time until it is below 1 V | OK (no numbers given) | OK, new module (no numbers given) |
| 5.11 | The Discovery board still runs then | LD4 still blinks | OK (no numbers given) | OK, new module (no numbers given) |

Switch everything off and do part 5 with the other module.

## Part 6: ready for T045

| No. | What | Answer |
|---|---|---|
| 6.1 | The robot stands on blocks. Both tracks are in the air and turn freely by hand | Yes |
| 6.2 | Nothing loose is near the tracks: wires, clothes, tools | Yes |
| 6.3 | The switch of the motor supply is within reach of one hand | Yes |
| 6.4 | The other module can be left without motor supply (B+ disconnected) | Yes |
| 6.5 | Fuse in the motor supply wire: value, or "none" | None. The laboratory supply limits the current. Needed before battery use |

## Result

- Date: 2026-12-24 and 2026-12-25
- Multimeter and laboratory supply: types not recorded
- Voltage for the first run: 12.0 V, not higher
- Decision: ready for T045 with the G1 limits (1 A, 10-20 %, at most 2 s, one wheel)
- Open for later: a fuse in the motor supply wire before the robot runs from a battery

T044 is done only when every limit is met or the owner has accepted the difference in writing here.
It does not prove braking, heat limits or full load. Those are T045-T048.
