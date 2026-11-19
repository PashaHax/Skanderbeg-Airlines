# Wiring and pinout

## Nano (in the control panel)

| Nano pin | Goes to | Notes |
| --- | --- | --- |
| D9 | Bank servo signal (via cable) | Servo library, Timer1 |
| D10 | Pitch servo signal (via cable) | Servo library, Timer1 |
| D5 | DRV8871 IN1 (via cable) | PWM, prop speed |
| D6 | DRV8871 IN2 (via cable) | Held LOW (prop spins one way) |
| D11 | 74HC595 DS / data (via cable) | |
| D13 | 74HC595 SH_CP / clock (via cable) | |
| D8 | 74HC595 ST_CP / latch (via cable) | |
| D3 | Stick shaker: 330 Ω to 2N2222 base | PWM. Motor between a separate 5V supply (USB power bank or adapter, ground shared with the Nano) and the collector, emitter to GND, 1N4007 across the motor (stripe to 5V). Don't run the motor off the Nano's 5V pin: USB can't supply it reliably |
| D2 | MASTER switch output | 10 kΩ pulldown to GND |
| D4 | ENGINE START switch output | 10 kΩ pulldown to GND |
| D7 | GUNS ARM switch output | 10 kΩ pulldown to GND |
| GND | Cable GND line, switch grounds | Shared with the model base supplies |

## Cat6 cable (8 conductors)

| Pair / color (T568B) | Signal |
| --- | --- |
| Orange-white | Bank servo signal |
| Orange | Pitch servo signal |
| Green-white | DRV8871 IN1 |
| Blue | DRV8871 IN2 |
| Blue-white | 595 data |
| Green | 595 clock |
| Brown-white | 595 latch |
| Brown | GND |

Label both RJ45 breakouts with this table. Use a standard straight-through Cat6 cable.

## Model base

| Part | Power | Notes |
| --- | --- | --- |
| SG90 servos ×2 | 5V 3A supply | Ground tied to cable GND. Never power servos from the Nano |
| 74HC595 + LEDs | 5V 3A supply | Resistors: 220 Ω red/yellow, 100 Ω blue/white/green (5V) |
| DRV8871 | 7.5 to 9V supply | Needs at least 6.5V. Add 10 kΩ pulldowns on IN1 and IN2 so the prop stops if the cable is pulled |
| 130 prop motor | From DRV8871 OUT1/OUT2 | Speed capped in firmware (`PROP_PWM_MAX`) |

## Switches (SparkFun COM-11310)

Three terminals: `+` to 5V, ground to GND, the output terminal to the Nano pin. The output reads HIGH when the switch is on. The LED inside lights from 5V.
