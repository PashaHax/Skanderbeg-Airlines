// Simplified P-47 flight model and control law.
// Units: degrees, mph, feet, seconds. This is a teaching model, not a simulator:
// numbers are tuned to look right on a 1/48 model with a +-45 / +-20 degree gimbal.

export const LIMITS = { bank: 45, pitch: 20 };   // mechanical gimbal limits
export const STALL_MPH = 110;
export const STALL_WARN_MPH = STALL_MPH + 15;
const IDLE_MPH = 90;
const MAX_MPH = 430;
const ROLL_RATE = 60;   // deg/s at full stick
const PITCH_RATE = 25;  // deg/s at full stick

export const MODES = { MANUAL: 'manual', FBW: 'fbw' };

export function initialState() {
  return { bank: 0, pitch: 0, heading: 0, airspeed: 250, altitude: 3000, rpm: 0, stalled: false, shake: 0 };
}

const clamp = (v, lo, hi) => Math.min(hi, Math.max(lo, v));
const rad = (d) => (d * Math.PI) / 180;

// input: { roll, pitch, twist in -1..1; throttle 0..1; engineOn: bool }
export function step(s, input, dt, mode) {
  const n = { ...s };
  const throttle = input.engineOn ? input.throttle : 0;

  // Airspeed follows throttle, bleeds off when climbing.
  const target = IDLE_MPH + throttle * (MAX_MPH - IDLE_MPH) - s.pitch * 4;
  n.airspeed = s.airspeed + (target - s.airspeed) * 0.5 * dt;

  let rollRate = input.roll * ROLL_RATE;
  let pitchRate = input.pitch * PITCH_RATE;

  if (mode === MODES.FBW) {
    // Envelope protection: no nose-up command near stall, never stalls.
    if (n.airspeed < STALL_WARN_MPH && pitchRate > 0) pitchRate = 0;
    if (n.airspeed < STALL_MPH) pitchRate = Math.min(pitchRate, -8);
    n.stalled = false;
  } else {
    // Manual: the visitor can stall it.
    if (!s.stalled && n.airspeed < STALL_MPH && s.pitch > 2) n.stalled = true;
    if (s.stalled && s.pitch < 0 && n.airspeed > STALL_MPH + 5) n.stalled = false;
    if (n.stalled) {
      pitchRate = -15;                    // nose drops
      rollRate += Math.sin(Date.now() / 150) * 20; // wing rock
    }
  }

  n.bank = clamp(s.bank + rollRate * dt, -LIMITS.bank, LIMITS.bank);
  n.pitch = clamp(s.pitch + pitchRate * dt, -LIMITS.pitch, LIMITS.pitch);

  const turnRate = n.bank * 0.6 + input.twist * 15;
  n.heading = (s.heading + turnRate * dt + 360) % 360;
  n.altitude = Math.max(0, s.altitude + n.airspeed * 1.467 * Math.sin(rad(n.pitch)) * dt);
  n.rpm = input.engineOn ? Math.round(1000 + throttle * 1700) : 0;

  // Stick shaker: warning band, full shake in a stall.
  if (n.stalled) n.shake = 100;
  else if (n.airspeed < STALL_WARN_MPH && input.engineOn) n.shake = 40;
  else n.shake = 0;

  return n;
}
