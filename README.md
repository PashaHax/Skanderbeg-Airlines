# Skanderbeg Airlines: P-47 Thunderbolt Fly-by-Wire Digital Twin

Our entry for the 2026 **Dean's ETIC Design Challenge: Bringing Long Island Aviation History to Life** (NYIT x Cradle of Aviation Museum).

We are turning Tamiya's 1/48 P-47D Thunderbolt "Bubbletop" into a fly-by-wire digital twin. A museum visitor flies the physical model from a cockpit-style control panel, and a live 3D version of the same plane mirrors every move on screen. The P-47 was built by Republic Aviation in Farmingdale, Long Island.

**Final event:** Friday, December 11, 2026, Cradle of Aviation Museum, Garden City, NY.

## How it works

```
Thrustmaster T.16000M ──USB──► Laptop (browser app) ──USB serial──► Nano (in panel) ──Cat6, 15 ft──► Model base
   stick, rudder,              flight model + control law            reads switches,                   SG90 gimbal (bank/pitch)
   throttle, trigger           HUD, 3D twin, audio, telemetry        drives stick shaker               DRV8871 + 130 prop motor
                                                                                                         74HC595 + LEDs
```

- The stick never moves the servos directly. Inputs go through a flight model and control law in the browser, then out to the Nano.
- Two flight modes: **Manual** (1944 style, you can stall it) and **Fly-by-wire** (envelope protection).
- Fail-safes: if the Nano hears nothing from the laptop for 250 ms, servos return to neutral and the prop stops.

Full details: [docs/architecture.md](docs/architecture.md), [docs/serial-protocol.md](docs/serial-protocol.md), [docs/wiring.md](docs/wiring.md), [hardware/BOM.md](hardware/BOM.md).

## Repo layout

| Path | What's in it |
| --- | --- |
| `firmware/panel_nano/` | Arduino sketch for the Nano in the control panel |
| `web/` | Browser app: gamepad input, flight model, HUD, Web Serial link |
| `docs/` | Architecture, serial protocol, wiring and pinout |
| `hardware/` | Bill of materials, CAD files for the panel and gimbal (add as we go) |

## Quick start

### Web app

Needs Chrome or Edge (Web Serial and Gamepad API).

```bash
cd web
python3 -m http.server 8000
# open http://localhost:8000
```

1. Plug in the flight stick and move it once so the browser sees it.
2. Open the **Axis monitor** panel and confirm which axis is roll, pitch, twist and throttle. Fix `web/js/config.js` if they differ.
3. Click **Connect Nano** and pick the Nano's serial port.
4. No stick yet? Arrow keys fly, `W`/`S` set throttle, space fires the guns.

### Firmware

1. Open `firmware/panel_nano/panel_nano.ino` in the Arduino IDE.
2. Board: **Arduino Nano**. Processor: **ATmega328P (Old Bootloader)** for most clone Nano V3 boards; try the other option if upload fails.
3. Set `PROP_PWM_MAX` for your motor supply voltage (see the comment in the sketch).
4. Upload. Open Serial Monitor at 115200 baud and send `C,0,0,0,7,0` to test: servos centered, nav lights on.

## Team

| Role | Owns | Who |
| --- | --- | --- |
| Project lead and manager, presenter, software lead | Schedule, integration, the talk, flight model and HUD | Guri Morina ([@PashaHax](https://github.com/PashaHax)) |
| Software | HUD, digital twin, telemetry, mission game | TBD |
| Electronics | Firmware, wiring, power, fail-safes | TBD |
| Airframe | Assembly, paint, decals | TBD |
| Fabrication and story | Gimbal mount, panel and base, history, slides | TBD |

## Timeline

| Date | Milestone |
| --- | --- |
| Nov 19 | Parts ordered |
| Nov 30 | Airframe painted |
| Dec 2 | Electronics integrated |
| Dec 4 | Software feature-complete, full integration |
| Dec 7 | Feature freeze (bug fixes only after this) |
| Dec 8, Dec 10 | Full rehearsals with live demo |
| Dec 11 | Final event: arrive 8:00 am, presentations 10:30 am |

## Working in this repo

- `main` always works. Never push a broken build to `main` during the last week.
- Make a branch per task (`firmware/watchdog`, `web/hud-gauges`), open a pull request, get one teammate to look at it.
- Log every problem and fix in [docs/build-log.md](docs/build-log.md) with a photo if you can. The "challenges we overcame" part of the presentation is built from it.
