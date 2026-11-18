# Architecture

## Data flow

1. **Stick → laptop.** The Thrustmaster T.16000M plugs into the laptop over USB. The browser reads it with the Gamepad API.
2. **Flight model (browser).** Stick deflection sets a roll and pitch *rate*. Throttle sets target airspeed. Angles integrate over time. Low airspeed with the nose up causes a stall.
3. **Control law (browser).**
   - *Fly-by-wire mode:* bank limited to ±45°, pitch to ±20°, and pitch-up is blocked near stall speed (envelope protection).
   - *Manual mode:* only the mechanical limits apply, so the visitor can stall it and feel the stick shaker.
4. **Laptop → Nano.** About 50 command lines a second over USB serial (see [serial-protocol.md](serial-protocol.md)).
5. **Nano → model.** The Nano sits in the panel and sends raw servo, motor and light signals down the Cat6 cable. The model end has no processor, so there is nothing there to crash.
6. **HUD and digital twin.** The same flight state drives the on-screen gauges and the 3D plane, so screen and model always agree.

## Why the Nano is in the panel, not the model

- The switches and stick shaker are in the panel, so they wire straight to the Nano.
- Servo PWM, motor PWM and the 74HC595 lines travel fine over 15 ft of Cat6.
- Firmware can be updated without touching the model.

## Fail-safes

| Failure | What happens |
| --- | --- |
| Browser or laptop crash | Nano watchdog (250 ms) centers servos, stops the prop, nav lights only |
| Cable pulled | Pulldowns on the DRV8871 inputs stop the prop; servos stop receiving pulses and hold |
| Bad command values | Nano clamps every field to its legal range |
| Visitor walks away | Browser returns to attract mode after 60 s with no input |

## Still to build

- 3D digital twin (Three.js) in `web/`
- Engine, gun and narration audio
- Mission sequence and scored mission game
- Telemetry graphs (judges' mode)
