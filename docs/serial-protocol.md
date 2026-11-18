# Serial protocol: laptop ⇄ Nano

USB serial at **115200 baud**, plain ASCII lines ending in `\n`. ASCII is slower than binary but you can test it by typing into the Arduino Serial Monitor.

## Laptop → Nano: command, about 50 times a second

```
C,<bank>,<pitch>,<prop>,<lights>,<shake>
```

| Field | Type | Range | Meaning |
| --- | --- | --- | --- |
| `bank` | int | -45 to 45 | Bank angle in degrees, positive = right wing down |
| `pitch` | int | -20 to 20 | Pitch angle in degrees, positive = nose up |
| `prop` | int | 0 to 100 | Prop speed in percent of the capped maximum |
| `lights` | int | 0 to 255 | Bitmask, one bit per 74HC595 output (below) |
| `shake` | int | 0 to 100 | Stick shaker intensity in percent |

The Nano clamps every field to its range, so a bad value from the laptop can't drive a servo into a hard stop.

### Light bits

| Bit | Value | Light |
| --- | --- | --- |
| 0 | 1 | Left wingtip, red |
| 1 | 2 | Right wingtip, green |
| 2 | 4 | Tail, white |
| 3 | 8 | Cockpit |
| 4 | 16 | Left wing guns |
| 5 | 32 | Right wing guns |
| 6 | 64 | Spare |
| 7 | 128 | Spare |

Example: nav lights on, everything else off → `C,0,0,0,7,0`

## Nano → laptop: switch state

```
S,<master>,<start>,<guns>
```

Each field is `0` or `1`. Sent whenever a switch changes and every 200 ms otherwise.

## Watchdog

If the Nano receives no valid `C` line for **250 ms**, it enters the safe state: servos to 0°, prop off, shaker off, nav lights only. It leaves the safe state on the next valid command.
