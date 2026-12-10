# Skanderbeg Airlines: P-47 Thunderbolt Fly-by-Wire

Our entry for the 2026 **Dean's ETIC Design Challenge: Bringing Long Island Aviation History to Life** (NYIT x Cradle of Aviation Museum).

We turned Tamiya's 1/48 P-47D Thunderbolt "Bubbletop" into a fly-by-wire exhibit. A visitor flies the physical model from a cockpit-style control panel: the plane banks and pitches on its mount, the prop spins with the throttle, the guns flash, and the stick shakes when you get close to a stall. The P-47 was built by Republic Aviation in Farmingdale, Long Island.

**Final event:** Friday, December 11, 2026, Cradle of Aviation Museum, Garden City, NY.

## How it works

The Arduino Nano is the flight computer. It runs a simplified P-47 flight model and a fly-by-wire control law on its own, so the exhibit needs no laptop or screen and can stay at the museum.

```
Arcade stick ─┐                                                  ┌─► SG90 gimbal servos (bank / pitch)
Throttle knob ├──► Nano flight computer ──Cat6 cable, 15 ft──────┼─► DRV8871 + 130 motor (prop)
Buttons ──────┘     flight model + FBW control law               └─► 74HC595 + LEDs (nav, cockpit, guns)
                    stick shaker, engine sound
                         │
                         └──USB (optional)──► Laptop: live HUD + telemetry graphs
```

- **Fly-by-wire mode:** the computer won't let you stall or overbank, and levels the wings when you let go of the stick.
- **Manual mode:** closer to how a 1944 pilot flew. You can stall it, and the stick shaker warns you first.
- **Mission button:** a 31-second scripted sortie with takeoff, turns, a dive and a gun pass. Moving the stick takes over.
- **Attract mode:** after 60 seconds untouched, the plane banks gently and the nav lights blink until someone flips MASTER.

Full details: [docs/architecture.md](docs/architecture.md), [docs/serial-protocol.md](docs/serial-protocol.md), [docs/wiring.md](docs/wiring.md), [hardware/BOM.md](hardware/BOM.md).

## Visitor controls

| Control | What it does |
| --- | --- |
| MASTER (red switch, flip the cover) | Powers up the cockpit. Off shuts the engine down |
| Press the throttle knob | Engine start / stop |
| Turn the throttle knob | Throttle |
| Stick | Bank and pitch |
| GUNS button | Fire the eight .50 cal wing guns |
| MODE button | Switch between Fly-by-wire and Manual |
| MISSION button | Run the scripted sortie |

## Repo layout

| Path | What's in it |
| --- | --- |
| `firmware/exhibit/` | **Show build.** Nano sketch: engine, sound, lights, knob, light sensor, joystick, tilt servos and screen data. Each add-on has an on/off switch at the top |
| `firmware/cockpit_display/` | Sketch for the ESP32 "Cheap Yellow Display": artificial horizon, airspeed, altitude, heading, throttle, stall warning |
| `firmware/engine_demo/` | First bench test: motor and sound with four buttons |
| `firmware/flight_computer/` | Original panel design (arcade stick, encoder, 74HC595 lights) |
| `firmware/test/` | Simulation tests that run the real firmware on a laptop |
| `web/` | Optional browser viewer: cockpit HUD and judges' telemetry graphs |
| `docs/` | Architecture, telemetry protocol, wiring and pinout, build log |
| `hardware/` | Bill of materials, CAD for the panel and gimbal (add as we go) |

## Quick start

### Show build (Nano + screen)

1. Nano: open `firmware/exhibit/exhibit.ino`. Board **Arduino Nano**, Processor **ATmega328P (Old Bootloader)**. Switch off any part that isn't wired yet (`USE_SERVOS` starts off). Keep hands off the joystick while it boots: it reads the stick's center then.
2. Screen: install the **esp32** board package (Boards Manager) and the **LovyanGFX** library (Library Manager). Open `firmware/cockpit_display/cockpit_display.ino`, board **ESP32 Dev Module**, upload. With nothing connected it plays a demo labeled NO SIGNAL FROM NANO.
3. Wire Nano TX1 → 10k → screen P3 GPIO35, 20k from GPIO35 to GND, and join the grounds.

### Original flight computer firmware

1. Open `firmware/flight_computer/flight_computer.ino` in the Arduino IDE.
2. Board: **Arduino Nano**. Processor: **ATmega328P (Old Bootloader)** for most clone Nano V3 boards; try the other option if upload fails.
3. Upload. It compiles to about 15 KB of flash (50%) and 480 bytes of RAM (23%).
4. If the board keeps rebooting after upload, set `USE_HW_WATCHDOG` to `0` at the top of the sketch (some clone bootloaders can't handle watchdog resets).
5. If a control works backwards once assembled, flip the `INVERT_*` or `*_DIR` settings in the Tuning section.

### Tests

```bash
firmware/test/run_tests.sh
```

Runs the scenario tests (32 for the flight computer, plus the engine demo and exhibit suites) against the real firmware code with fake pins and a fake clock: attract mode, engine start, throttle, fly-by-wire stall protection, manual stall and stick shaker, guns, the mission, MASTER shutdown and more. Run them before every push that touches the firmware.

### Telemetry viewer (optional)

Needs Chrome or Edge (Web Serial).

```bash
cd web
python3 -m http.server 8000
# open http://localhost:8000          (add ?demo to try it without hardware)
```

Click **Connect flight computer** and pick the Nano's serial port. Press `T` to switch between the cockpit HUD and the telemetry graphs.

## Team

| Role | Owns | Who |
| --- | --- | --- |
| Project lead and manager, presenter, software lead | Schedule, integration, the talk, flight computer firmware | Guri Morina ([@PashaHax](https://github.com/PashaHax)) |
| Software | Telemetry viewer, HUD, 3D digital twin, tests | TBD |
| Electronics | Wiring, power, panel and base circuits | TBD |
| Airframe | Assembly, paint, decals | TBD |
| Fabrication and story | Gimbal mount, panel and base, history, slides | TBD |

## Timeline

| Date | Milestone |
| --- | --- |
| Nov 19 | Parts ordered |
| Nov 30 | Airframe painted |
| Dec 2 | Electronics integrated |
| Dec 4 | Firmware and viewer feature-complete, full integration |
| Dec 7 | Feature freeze (bug fixes only after this) |
| Dec 8, Dec 10 | Full rehearsals with live demo |
| Dec 11 | Final event: arrive 8:00 am, presentations 10:30 am |

## Working in this repo

- `main` always works. Never push a broken build to `main` during the last week.
- Make a branch per task (`firmware/sound`, `web/digital-twin`), open a pull request, get one teammate to look at it.
- Firmware changes: run `firmware/test/run_tests.sh` before pushing.
- Log every problem and fix in [docs/build-log.md](docs/build-log.md) with a photo if you can. The "challenges we overcame" part of the presentation is built from it.
