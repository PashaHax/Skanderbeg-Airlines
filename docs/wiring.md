# Wiring and pinout

All grounds are tied together: panel, cable GND line, and both supplies in the base.

## Nano pinout (in the control panel)

| Pin | Connects to | Notes |
| --- | --- | --- |
| D2 | Stick FORWARD microswitch | Other side of the switch to GND (internal pullup) |
| D4 | Stick AFT microswitch | Same |
| D7 | Stick LEFT microswitch | Same |
| A0 | Stick RIGHT microswitch | Same |
| A1 | KY-040 CLK | Throttle encoder (interrupt) |
| A2 | KY-040 DT | |
| A3 | KY-040 SW | Press = engine start / stop |
| A4 | MASTER switch output | 10 kΩ pulldown to GND |
| A5 | GUNS button | Button to GND (internal pullup) |
| A6 | MODE button | Analog-only pin: 10 kΩ pullup to 5V, button to GND |
| A7 | MISSION button | Analog-only pin: 10 kΩ pullup to 5V, button to GND |
| D5 | DRV8871 IN1 (via cable) | Prop PWM |
| D6 | Stick shaker driver | 330 Ω to 2N2222 base |
| D8 | Speaker driver | 330 Ω to 2N2222 base |
| D9 | Bank servo signal (via cable) | |
| D10 | Pitch servo signal (via cable) | |
| D11 | 74HC595 DS / data (via cable) | |
| D12 | 74HC595 ST_CP / latch (via cable) | |
| D13 | 74HC595 SH_CP / clock (via cable) | |

D3 is free. D0 and D1 are the USB serial line, leave them unconnected.

**Arcade stick note:** pushing the handle one way closes the microswitch on the *opposite* side. Wire it, test it, and if a direction is backwards flip `INVERT_STICK_PITCH` / `INVERT_STICK_ROLL` in the sketch instead of rewiring.

## Panel circuits

| Circuit | Parts | Hookup |
| --- | --- | --- |
| KY-040 | Kit encoder | `+` to 5V, `GND` to GND, pins as above |
| MASTER | SparkFun COM-11310 | `+` to 5V, ground terminal to GND, output terminal to A4 |
| Stick shaker | 130 motor with an off-center weight, 2N2222, 1N4007, 330 Ω | Motor between panel 5V and collector, emitter to GND, diode across the motor (stripe to 5V) |
| Speaker | Kit speaker, 2N2222, 10 Ω, 330 Ω | Speaker and 10 Ω in series between panel 5V and collector, emitter to GND |

**Panel power:** a dual-port USB charger. Port 1 powers the Nano over its USB cable (at the event, plug the Nano into the laptop instead). Port 2 goes to a cut USB cable (red = 5V, black = GND) for the shaker and speaker. Don't run the motor or speaker from the Nano's 5V pin.

## Cat6 cable (8 conductors, T568B colors)

| Wire | Signal |
| --- | --- |
| Orange-white | Bank servo signal (D9) |
| Orange | Pitch servo signal (D10) |
| Green-white | DRV8871 IN1 (D5) |
| Blue | 74HC595 data (D11) |
| Blue-white | 74HC595 latch (D12) |
| Green | 74HC595 clock (D13) |
| Brown-white | GND |
| Brown | Spare |

Cut the plugs off both ends and solder each end to the kit's male header strips (or a scrap of perfboard from the ETIC lab), then connect with the kit's Dupont wires so the cable can be unplugged for transport. Label both ends with this table.

## Model base

| Part | Power | Notes |
| --- | --- | --- |
| SG90 servos ×2 | Base 5V (USB charger, 2A or more, via cut USB cable) | Signals from the cable |
| 74HC595 | Base 5V | OE to GND, MR to 5V. Outputs below |
| DRV8871 | 9V 2A adapter on VM | IN1 from the cable with a 10 kΩ pulldown to GND, IN2 tied to GND, OUT1/OUT2 to the prop motor |
| 130 prop motor | From the DRV8871 | Speed capped in firmware (`PROP_PWM_MAX`) |

### 74HC595 outputs

| Output | Light | Resistor (5V) |
| --- | --- | --- |
| Q0 | Left wingtip, red | 330 Ω |
| Q1 | Right wingtip, green | 220 Ω |
| Q2 | Tail, white | 220 Ω |
| Q3 | Cockpit, white | 220 Ω |
| Q4 | Left wing guns, white | 220 Ω |
| Q5 | Right wing guns, white | 220 Ω |

These resistors keep each LED around 9 mA, so all six together stay inside the 74HC595's total current limit.

## Wall power at the museum

Three plugs: the panel USB charger, the base USB charger and the 9V adapter. Bring a power strip.
