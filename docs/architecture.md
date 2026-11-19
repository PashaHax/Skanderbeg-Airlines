# Architecture

## The Nano is the flight computer

Everything that makes the exhibit work runs on the Arduino Nano in the control panel. That keeps the parts cost low and means the exhibit can stay at the museum with nothing but power.

Each 20 ms (50 Hz) control tick:

1. **Read inputs.** Arcade stick microswitches, MASTER switch, GUNS, MODE and MISSION buttons. The throttle encoder is counted by a pin-change interrupt so no detent is missed.
2. **Smooth the stick.** The arcade stick is on/off, so the firmware ramps each axis from 0 to full over a third of a second. The plane moves smoothly even though the input is digital.
3. **Flight model.** Stick deflection sets a roll and pitch *rate*. Throttle sets target airspeed; climbing bleeds it off. Angles integrate over time. Heading and altitude follow from bank and pitch.
4. **Control law.**
   - *Fly-by-wire:* blocks nose-up commands near stall speed, pushes the nose down below it, and returns the wings and nose to level when the stick is released. The plane cannot stall.
   - *Manual:* only the mechanical limits apply. Low airspeed with the nose up stalls the plane: the nose drops, the wings rock, and the stick shaker runs at full.
5. **Outputs.** Servo targets are clamped to the gimbal limits (±45° bank, ±20° pitch) and rate-limited to 75°/s so the model never jerks. Prop speed follows throttle, capped so the 130 motor never sees more than about 6V. Lights, shaker and engine sound update.

Every 50 ms (20 Hz) the Nano prints one telemetry line over USB ([serial-protocol.md](serial-protocol.md)). Nothing needs to be listening.

## Modes

| State | When | What happens |
| --- | --- | --- |
| Attract | 60 s with no input and MASTER off (also at power-up) | Plane banks gently, prop idles, nav lights blink, no sound |
| Parked | MASTER on, engine off | Wings level, cockpit light on |
| Flying | Engine started with the throttle knob | Flight model and control law run; throttle starts at 40% |
| Mission | MISSION button | 31 s scripted sortie (takeoff, left and right turns, dive, gun pass, pull-up). Stick input hands control back to the visitor |

## The laptop is optional

Plug the Nano into a laptop over USB and open the viewer in `web/`:

- **Cockpit HUD:** attitude indicator, airspeed, altitude, heading, RPM, throttle, mode, stall and low-airspeed warnings.
- **Telemetry graphs (judges' view):** stick input vs. flight computer command vs. servo output for roll and pitch over the last 10 seconds. This shows the control law working: the command lags and smooths the input, and in fly-by-wire it returns to level on its own.
- The viewer can also toggle the mode (`m`) and start the mission (`r`).

Unplugging the laptop changes nothing about how the exhibit runs.

## Fail-safes

| Failure | What happens |
| --- | --- |
| Firmware hangs | Hardware watchdog reboots the Nano within 2 s; it comes back up in attract mode |
| MASTER switched off | Engine and prop stop, plane parks wings-level |
| Cable to the model pulled | Pulldown on the DRV8871 input stops the prop; servos stop receiving pulses |
| Laptop unplugged or crashes | No effect; the exhibit doesn't depend on it |
| Visitor walks away | Attract mode after 60 s |
| Stick held hard over | Bank and pitch clamp at the gimbal's mechanical limits |

## Testing

- `firmware/test/run_tests.sh` runs the real firmware against fake pins and a fake clock through 32 scenarios (all passing).
- The firmware is compiled for the ATmega328P with the standard Arduino core: about 15 KB of flash (50%) and 480 bytes of RAM (23%), no compiler warnings.
- The viewer's telemetry parser was checked against 3,875 telemetry lines produced by the simulation, with zero parse failures.

## Still to build

- 3D digital twin in the viewer (Three.js)
- Better engine sound (the Nano's `tone()` gives a buzz, not a recording)
