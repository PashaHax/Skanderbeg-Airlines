# Serial protocol: flight computer ⇄ laptop

USB serial at **115200 baud**, plain ASCII. The exhibit runs without a laptop; this link only feeds the optional viewer.

## Nano → laptop: telemetry, every 50 ms

```
T,<bank>,<pitch>,<heading>,<airspeed>,<altitude>,<rpm>,<throttle>,<flags>,<stickX>,<stickY>,<servoBank>,<servoPitch>,<shake>
```

| # | Field | Units | Notes |
| --- | --- | --- | --- |
| 1 | `bank` | 0.1° | Flight computer command. Positive = right wing down |
| 2 | `pitch` | 0.1° | Flight computer command. Positive = nose up |
| 3 | `heading` | ° | 0 to 359 |
| 4 | `airspeed` | mph | |
| 5 | `altitude` | ft | |
| 6 | `rpm` | rpm | 0 when the engine is off |
| 7 | `throttle` | % | 0 to 100 |
| 8 | `flags` | bitmask | See below |
| 9 | `stickX` | 0.01 | Smoothed stick, -100 (left) to 100 (right) |
| 10 | `stickY` | 0.01 | Smoothed stick, -100 (forward) to 100 (pulled back) |
| 11 | `servoBank` | 0.1° | Rate-limited servo output |
| 12 | `servoPitch` | 0.1° | Rate-limited servo output |
| 13 | `shake` | % | Stick shaker intensity |

Example: `T,-186,78,347,350,3245,2564,92,83,0,0,-186,78,0`

### Flags

| Bit | Value | Meaning |
| --- | --- | --- |
| 0 | 1 | MASTER on |
| 1 | 2 | Engine running |
| 2 | 4 | Guns firing |
| 3 | 8 | Stalled |
| 4 | 16 | Fly-by-wire mode (clear = Manual) |
| 5 | 32 | Attract mode |
| 6 | 64 | Mission running |

## Laptop → Nano: commands

Single characters, no newline needed.

| Char | Action |
| --- | --- |
| `m` | Toggle Fly-by-wire / Manual |
| `r` | Start the mission |
| `a` | Abort the mission |
