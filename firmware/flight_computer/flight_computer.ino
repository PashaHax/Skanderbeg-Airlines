// Skanderbeg Airlines: P-47 Thunderbolt fly-by-wire
// Flight computer firmware for the Arduino Nano (ATmega328P)
//
// The Nano runs the whole exhibit on its own: it reads the arcade stick,
// throttle and buttons, runs a simplified P-47 flight model and fly-by-wire
// control law, and drives the gimbal servos, prop, lights, stick shaker and
// engine sound. A laptop is optional: plug it in over USB and the browser
// viewer shows live telemetry (HUD, digital twin, graphs).
//
// Wiring: docs/wiring.md     Telemetry format: docs/serial-protocol.md

#include <Servo.h>
#include <avr/wdt.h>
#include <math.h>
#include <stdio.h>

// ============================================================
// Build options
// ============================================================
// Hardware watchdog resets the Nano if the code ever hangs.
// Some clone Nanos with the old bootloader get stuck in a reset loop after a
// watchdog reset. If the board keeps rebooting, set this to 0.
#define USE_HW_WATCHDOG 1
#define USE_SOUND       1

// ============================================================
// Pins
// ============================================================
const uint8_t PIN_STICK_FWD   = 2;   // arcade stick microswitches, to GND when pressed
const uint8_t PIN_STICK_AFT   = 4;
const uint8_t PIN_STICK_LEFT  = 7;
const uint8_t PIN_STICK_RIGHT = A0;
const uint8_t PIN_ENC_CLK     = A1;  // KY-040 throttle (PC1, pin-change interrupt)
const uint8_t PIN_ENC_DT      = A2;  // (PC2)
const uint8_t PIN_ENC_SW      = A3;  // press throttle knob = ENGINE START / STOP
const uint8_t PIN_MASTER      = A4;  // missile-cover switch output, 10k pulldown
const uint8_t PIN_FIRE        = A5;  // GUNS button, to GND when pressed
const uint8_t PIN_MODE_BTN    = A6;  // analog-only: 10k pullup, button to GND
const uint8_t PIN_MISSION_BTN = A7;  // analog-only: 10k pullup, button to GND

const uint8_t PIN_PROP        = 5;   // DRV8871 IN1 (PWM). IN2 is tied to GND at the base
const uint8_t PIN_SHAKER      = 6;   // 330 ohm to 2N2222 base (PWM)
const uint8_t PIN_SPEAKER     = 8;   // 330 ohm to 2N2222 base, speaker on collector
const uint8_t PIN_SERVO_BANK  = 9;
const uint8_t PIN_SERVO_PITCH = 10;
const uint8_t PIN_595_DATA    = 11;
const uint8_t PIN_595_LATCH   = 12;
const uint8_t PIN_595_CLOCK   = 13;

// ============================================================
// Tuning
// ============================================================
// Flip any of these if a control or servo works backwards once assembled.
const bool  INVERT_STICK_PITCH = false;
const bool  INVERT_STICK_ROLL  = false;
const bool  INVERT_ENCODER     = false;
const int   BANK_DIR  = 1;
const int   PITCH_DIR = 1;
// Servo trims: adjust so the plane sits level at 0,0 after mounting.
const int   BANK_TRIM_US  = 0;
const int   PITCH_TRIM_US = 0;

const float BANK_LIMIT  = 45.0f;     // mechanical gimbal limits, degrees
const float PITCH_LIMIT = 20.0f;
const int   SERVO_CENTER_US = 1500;
const float US_PER_DEG = 2000.0f / 180.0f;  // SG90: 500-2500 us over 180 deg
const float SERVO_SLEW_DEG_PER_S = 75.0f;   // smoothing so the plane never jerks

// Prop speed cap. The 130 motor is rated 1.5-6V; the 9V supply would overdrive it.
// PROP_PWM_MAX = 255 * 6.0 / supply volts  ->  9V supply: 170
const uint8_t PROP_PWM_MAX  = 170;
const uint8_t PROP_IDLE_PWM = 45;

// Flight model (teaching model, not a simulator). Units: deg, mph, ft, s.
const float STALL_MPH      = 110.0f;
const float STALL_WARN_MPH = 125.0f;
const float IDLE_MPH       = 90.0f;
const float MAX_MPH        = 430.0f;
const float ROLL_RATE      = 60.0f;  // deg/s at full stick
const float PITCH_RATE     = 25.0f;
const float STICK_RAMP     = 3.0f;   // stick goes 0 -> full in 1/3 s (arcade stick is on/off)
const float FBW_LEVEL_ROLL  = 15.0f; // FBW returns wings level at this rate when stick released
const float FBW_LEVEL_PITCH = 6.0f;

const uint8_t THROTTLE_STEP     = 5;    // % per encoder detent
const uint8_t START_THROTTLE    = 40;   // % set when the engine starts
const unsigned long COUGH_MS    = 1800; // engine start sputter
const unsigned long ATTRACT_AFTER_MS = 60000;
const unsigned long TICK_MS     = 20;   // 50 Hz control loop
const unsigned long TELEMETRY_MS = 50;  // 20 Hz telemetry
const unsigned long DEBOUNCE_MS = 30;

// Light bits on the 74HC595
const uint8_t L_NAV_L = 1, L_NAV_R = 2, L_TAIL = 4, L_COCKPIT = 8, L_GUN_L = 16, L_GUN_R = 32;

// ============================================================
// State
// ============================================================
enum Mode : uint8_t { MODE_FBW = 0, MODE_MANUAL = 1 };

struct Flight {
  float bank, pitch, heading, airspeed, altitude;
  bool  stalled;
  uint8_t shake;
};

struct Button {
  uint8_t pin;
  bool analogOnly;
  bool stable;          // true = pressed
  bool lastRaw;
  unsigned long changedMs;
};

Servo bankServo, pitchServo;
Flight fl;
Mode mode = MODE_FBW;

bool master = false, engineOn = false, firing = false, attract = true;
bool missionActive = false;
unsigned long engineStartMs = 0, missionStartMs = 0, lastInputMs = 0;
unsigned long lastTickMs = 0, lastTelemetryMs = 0;
uint8_t throttlePct = 0;
float stickX = 0, stickY = 0;             // smoothed stick, -1..1 (Y positive = nose up)
float cmdBank = 0, cmdPitch = 0;          // attitude the servos are heading to
float servoBank = 0, servoPitch = 0;      // rate-limited servo output
uint8_t lights = L_NAV_L | L_NAV_R | L_TAIL, lastLights = 0xFF;
uint8_t propPwm = 0;

volatile int8_t encSteps = 0;
volatile uint8_t encLastClk = 1;

Button btnStart   = { PIN_ENC_SW,      false, false, false, 0 };
Button btnMode    = { PIN_MODE_BTN,    true,  false, false, 0 };
Button btnMission = { PIN_MISSION_BTN, true,  false, false, 0 };

// Scripted demo sortie: keyframes are interpolated.
struct Key { uint16_t t; int8_t bank; int8_t pitch; uint8_t thr; uint8_t guns; };
const Key MISSION[] = {
  {     0,   0,   0,  40, 0 },  // engine start
  {  2500,   0,   0,  40, 0 },
  {  5000,   0,  10, 100, 0 },  // takeoff climb
  {  9000, -35,   6,  85, 0 },  // climbing left turn
  { 13000,   0,   0,  80, 0 },
  { 16000,  35,  -4,  80, 0 },  // right turn
  { 19000,   0, -14,  90, 0 },  // dive for the gun pass
  { 20000,   0, -12,  90, 1 },  // guns
  { 22500,   0, -10,  90, 1 },
  { 23000,   0,  -8,  90, 0 },
  { 26000,   0,  12,  90, 0 },  // pull up
  { 29000,   0,   0,  50, 0 },  // level off
  { 31000,   0,   0,  40, 0 },
};
const uint8_t MISSION_KEYS = sizeof(MISSION) / sizeof(MISSION[0]);

// ============================================================
// Helpers
// ============================================================
float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

float approach(float v, float target, float step) {
  if (v < target) return (v + step > target) ? target : v + step;
  if (v > target) return (v - step < target) ? target : v - step;
  return v;
}

bool pressedLow(uint8_t pin) { return digitalRead(pin) == LOW; }

bool readRaw(const Button &b) {
  if (b.analogOnly) return analogRead(b.pin) < 300;
  return digitalRead(b.pin) == LOW;
}

// Returns true once per press (debounced).
bool pressedEdge(Button &b, unsigned long now) {
  bool raw = readRaw(b);
  if (raw != b.lastRaw) { b.lastRaw = raw; b.changedMs = now; }
  if (now - b.changedMs >= DEBOUNCE_MS && raw != b.stable) {
    b.stable = raw;
    return raw;
  }
  return false;
}

int degToUs(float deg, int dir, int trim) {
  return SERVO_CENTER_US + trim + (int)(dir * deg * US_PER_DEG);
}

void writeLights(uint8_t bits) {
  if (bits == lastLights) return;
  digitalWrite(PIN_595_LATCH, LOW);
  shiftOut(PIN_595_DATA, PIN_595_CLOCK, MSBFIRST, bits);
  digitalWrite(PIN_595_LATCH, HIGH);
  lastLights = bits;
}

// Encoder: interrupt on every CLK change, count on the falling edge.
ISR(PCINT1_vect) {
  uint8_t clk = (PINC >> 1) & 1;   // A1
  if (clk != encLastClk) {
    encLastClk = clk;
    if (clk == 0) {
      uint8_t dt = (PINC >> 2) & 1;  // A2
      encSteps += dt ? 1 : -1;
    }
  }
}

// ============================================================
// Flight model and control law
// ============================================================
void resetFlight() {
  fl.bank = 0; fl.pitch = 0; fl.heading = 0;
  fl.airspeed = 250; fl.altitude = 3000;
  fl.stalled = false; fl.shake = 0;
}

void flightStep(float rollIn, float pitchIn, float dt, unsigned long now) {
  float thr = engineOn ? throttlePct / 100.0f : 0.0f;
  float target = IDLE_MPH + thr * (MAX_MPH - IDLE_MPH) - fl.pitch * 4.0f;
  fl.airspeed += (target - fl.airspeed) * 0.5f * dt;

  float rollRate  = rollIn * ROLL_RATE;
  float pitchRate = pitchIn * PITCH_RATE;

  if (mode == MODE_FBW) {
    // Envelope protection: never stalls, levels itself when the stick is released.
    if (fl.airspeed < STALL_WARN_MPH && pitchRate > 0) pitchRate = 0;
    if (fl.airspeed < STALL_MPH) pitchRate = (pitchRate < -8.0f) ? pitchRate : -8.0f;
    if (rollIn == 0)  rollRate  = clampf(-fl.bank * 2.0f, -FBW_LEVEL_ROLL, FBW_LEVEL_ROLL);
    if (pitchIn == 0 && fl.airspeed >= STALL_MPH)
      pitchRate = clampf(-fl.pitch * 1.5f, -FBW_LEVEL_PITCH, FBW_LEVEL_PITCH);
    fl.stalled = false;
  } else {
    // Manual: the pilot can stall it.
    if (!fl.stalled && fl.airspeed < STALL_MPH && fl.pitch > 2.0f) fl.stalled = true;
    if (fl.stalled && fl.pitch < 0 && fl.airspeed > STALL_MPH + 5.0f) fl.stalled = false;
    if (fl.stalled) {
      pitchRate = -15.0f;                              // nose drops
      rollRate += sinf(now / 150.0f) * 20.0f;          // wing rock
    }
  }

  fl.bank  = clampf(fl.bank + rollRate * dt, -BANK_LIMIT, BANK_LIMIT);
  fl.pitch = clampf(fl.pitch + pitchRate * dt, -PITCH_LIMIT, PITCH_LIMIT);

  float turnRate = fl.bank * 0.6f;
  fl.heading = fmodf(fl.heading + turnRate * dt + 360.0f, 360.0f);
  fl.altitude += fl.airspeed * 1.467f * sinf(fl.pitch * 0.0174533f) * dt;
  if (fl.altitude < 0) fl.altitude = 0;

  if (fl.stalled) fl.shake = 100;
  else if (engineOn && fl.airspeed < STALL_WARN_MPH) fl.shake = 40;
  else fl.shake = 0;
}

int rpmNow() { return engineOn ? 1000 + throttlePct * 17 : 0; }

// ============================================================
// Mission sequence
// ============================================================
void startMission(unsigned long now) {
  missionActive = true;
  missionStartMs = now;
  attract = false;
  if (!engineOn) { engineOn = true; engineStartMs = now; }
  resetFlight();
}

// Fills bank/pitch/throttle/guns for the current mission time. Returns false when done.
bool missionFrame(unsigned long now, float &bank, float &pitch, uint8_t &thr, bool &guns) {
  unsigned long t = now - missionStartMs;
  if (t >= MISSION[MISSION_KEYS - 1].t) return false;
  uint8_t i = 0;
  while (i + 1 < MISSION_KEYS && MISSION[i + 1].t <= t) i++;
  const Key &a = MISSION[i];
  const Key &b = MISSION[i + 1];
  float f = (float)(t - a.t) / (float)(b.t - a.t);
  bank  = a.bank  + (b.bank  - a.bank)  * f;
  pitch = a.pitch + (b.pitch - a.pitch) * f;
  thr   = (uint8_t)(a.thr + (b.thr - a.thr) * f);
  guns  = a.guns;
  return true;
}

// ============================================================
// Sound (engine buzz and gun bursts through the kit speaker)
// ============================================================
void updateSound(unsigned long now) {
#if USE_SOUND
  static uint8_t tick = 0;
  tick++;
  if (firing) {
    if (tick & 1) tone(PIN_SPEAKER, 700 + random(800)); else noTone(PIN_SPEAKER);
  } else if (engineOn && now - engineStartMs < COUGH_MS) {
    if (random(3) == 0) tone(PIN_SPEAKER, 40 + random(30)); else noTone(PIN_SPEAKER);
  } else if (engineOn) {
    tone(PIN_SPEAKER, 35 + rpmNow() / 30);
  } else {
    noTone(PIN_SPEAKER);
  }
#else
  (void)now;
#endif
}

// ============================================================
// Telemetry: one line every 50 ms, see docs/serial-protocol.md
// ============================================================
void sendTelemetry() {
  uint8_t flags = (master ? 1 : 0) | (engineOn ? 2 : 0) | (firing ? 4 : 0) |
                  (fl.stalled ? 8 : 0) | (mode == MODE_FBW ? 16 : 0) |
                  (attract ? 32 : 0) | (missionActive ? 64 : 0);
  char buf[112];
  snprintf(buf, sizeof(buf), "T,%d,%d,%d,%d,%ld,%d,%u,%u,%d,%d,%d,%d,%u\n",
           (int)(cmdBank * 10), (int)(cmdPitch * 10), (int)fl.heading,
           (int)fl.airspeed, (long)fl.altitude, rpmNow(), throttlePct, flags,
           (int)(stickX * 100), (int)(stickY * 100),
           (int)(servoBank * 10), (int)(servoPitch * 10), fl.shake);
  Serial.print(buf);
}

void readSerialCommands(unsigned long now) {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == 'm') mode = (mode == MODE_FBW) ? MODE_MANUAL : MODE_FBW;
    else if (c == 'r') startMission(now);
    else if (c == 'a') missionActive = false;
  }
}

// ============================================================
// Setup and main loop
// ============================================================
void setup() {
  MCUSR = 0;
  wdt_disable();

  Serial.begin(115200);

  pinMode(PIN_STICK_FWD, INPUT_PULLUP);
  pinMode(PIN_STICK_AFT, INPUT_PULLUP);
  pinMode(PIN_STICK_LEFT, INPUT_PULLUP);
  pinMode(PIN_STICK_RIGHT, INPUT_PULLUP);
  pinMode(PIN_ENC_CLK, INPUT_PULLUP);
  pinMode(PIN_ENC_DT, INPUT_PULLUP);
  pinMode(PIN_ENC_SW, INPUT_PULLUP);
  pinMode(PIN_MASTER, INPUT);           // external 10k pulldown
  pinMode(PIN_FIRE, INPUT_PULLUP);

  pinMode(PIN_PROP, OUTPUT);
  pinMode(PIN_SHAKER, OUTPUT);
  pinMode(PIN_SPEAKER, OUTPUT);
  pinMode(PIN_595_DATA, OUTPUT);
  pinMode(PIN_595_LATCH, OUTPUT);
  pinMode(PIN_595_CLOCK, OUTPUT);

  analogWrite(PIN_PROP, 0);
  analogWrite(PIN_SHAKER, 0);
  writeLights(lights);

  bankServo.attach(PIN_SERVO_BANK, 500, 2500);
  pitchServo.attach(PIN_SERVO_PITCH, 500, 2500);
  bankServo.writeMicroseconds(degToUs(0, BANK_DIR, BANK_TRIM_US));
  pitchServo.writeMicroseconds(degToUs(0, PITCH_DIR, PITCH_TRIM_US));

  encLastClk = digitalRead(PIN_ENC_CLK);
  PCICR  |= _BV(PCIE1);
  PCMSK1 |= _BV(PCINT9);   // A1

  randomSeed(analogRead(A7) ^ micros());
  resetFlight();

#if USE_HW_WATCHDOG
  wdt_enable(WDTO_2S);
#endif
}

void loop() {
#if USE_HW_WATCHDOG
  wdt_reset();
#endif
  unsigned long now = millis();
  readSerialCommands(now);

  // ---------- Inputs ----------
  bool anyInput = false;
  bool newMaster = digitalRead(PIN_MASTER) == HIGH;
  if (newMaster != master) { master = newMaster; anyInput = true; }

  noInterrupts();
  int8_t steps = encSteps;
  encSteps = 0;
  interrupts();
  if (INVERT_ENCODER) steps = -steps;
  if (steps != 0) {
    int t = (int)throttlePct + steps * THROTTLE_STEP;
    throttlePct = (uint8_t)(t < 0 ? 0 : (t > 100 ? 100 : t));
    anyInput = true;
  }

  if (pressedEdge(btnStart, now)) {
    anyInput = true;
    if (master && !engineOn) {
      engineOn = true;
      engineStartMs = now;
      throttlePct = START_THROTTLE;
      resetFlight();
    } else if (engineOn) {
      engineOn = false;
      missionActive = false;
    }
  }
  if (pressedEdge(btnMode, now))    { mode = (mode == MODE_FBW) ? MODE_MANUAL : MODE_FBW; anyInput = true; }
  if (pressedEdge(btnMission, now)) { startMission(now); }

  float rollTarget = 0, pitchTarget = 0;
  if (pressedLow(PIN_STICK_LEFT))  rollTarget -= 1;
  if (pressedLow(PIN_STICK_RIGHT)) rollTarget += 1;
  if (pressedLow(PIN_STICK_AFT))   pitchTarget += 1;   // pull back = nose up
  if (pressedLow(PIN_STICK_FWD))   pitchTarget -= 1;
  if (INVERT_STICK_ROLL)  rollTarget = -rollTarget;
  if (INVERT_STICK_PITCH) pitchTarget = -pitchTarget;
  bool fireHeld = pressedLow(PIN_FIRE);
  if (rollTarget != 0 || pitchTarget != 0 || fireHeld) anyInput = true;

  if (anyInput) {
    lastInputMs = now;
    attract = false;
    if (missionActive && (rollTarget != 0 || pitchTarget != 0)) missionActive = false;  // pilot takes over
  }
  if (!master && !missionActive && now - lastInputMs > ATTRACT_AFTER_MS) attract = true;
  if (!master && !missionActive) engineOn = false;  // MASTER off kills the engine

  // ---------- 50 Hz control tick ----------
  if (now - lastTickMs >= TICK_MS) {
    float dt = (now - lastTickMs) / 1000.0f;
    if (dt > 0.1f) dt = 0.1f;
    lastTickMs = now;

    stickX = approach(stickX, rollTarget, STICK_RAMP * dt);
    stickY = approach(stickY, pitchTarget, STICK_RAMP * dt);

    bool gunsKey = false;
    if (missionActive) {
      float mb, mp; uint8_t mt;
      if (missionFrame(now, mb, mp, mt, gunsKey)) {
        throttlePct = mt;
        fl.bank = mb; fl.pitch = mp;
        float target = IDLE_MPH + (mt / 100.0f) * (MAX_MPH - IDLE_MPH) - mp * 4.0f;
        fl.airspeed += (target - fl.airspeed) * 0.5f * dt;
        fl.heading = fmodf(fl.heading + mb * 0.6f * dt + 360.0f, 360.0f);
        fl.altitude += fl.airspeed * 1.467f * sinf(mp * 0.0174533f) * dt;
        fl.shake = 0;
        fl.stalled = false;
      } else {
        missionActive = false;
      }
    }

    if (missionActive) {
      cmdBank = fl.bank; cmdPitch = fl.pitch;
      firing = gunsKey;
    } else if (attract) {
      float t = now / 1000.0f;
      cmdBank = sinf(t / 3.0f) * 20.0f;
      cmdPitch = sinf(t / 5.0f) * 5.0f;
      firing = false;
    } else if (engineOn) {
      flightStep(stickX, stickY, dt, now);
      cmdBank = fl.bank; cmdPitch = fl.pitch;
      firing = fireHeld && master;
    } else {
      cmdBank = 0; cmdPitch = 0;   // parked: wings level
      fl.shake = 0;
      firing = false;
    }

    float step = SERVO_SLEW_DEG_PER_S * dt;
    servoBank  = approach(servoBank,  clampf(cmdBank,  -BANK_LIMIT,  BANK_LIMIT),  step);
    servoPitch = approach(servoPitch, clampf(cmdPitch, -PITCH_LIMIT, PITCH_LIMIT), step);
    bankServo.writeMicroseconds(degToUs(servoBank, BANK_DIR, BANK_TRIM_US));
    pitchServo.writeMicroseconds(degToUs(servoPitch, PITCH_DIR, PITCH_TRIM_US));

    // Prop
    if (attract) propPwm = PROP_IDLE_PWM;
    else if (engineOn && now - engineStartMs < COUGH_MS) propPwm = random(2) ? PROP_IDLE_PWM : 0;
    else if (engineOn) propPwm = PROP_IDLE_PWM + (uint16_t)(PROP_PWM_MAX - PROP_IDLE_PWM) * throttlePct / 100;
    else propPwm = 0;
    analogWrite(PIN_PROP, propPwm);

    // Stick shaker
    analogWrite(PIN_SHAKER, (uint8_t)((uint16_t)fl.shake * 255 / 100));

    // Lights
    uint8_t nav = L_NAV_L | L_NAV_R | L_TAIL;
    if (attract) lights = ((now / 1000) & 1) ? nav : L_TAIL;
    else lights = nav;
    if (master || missionActive) lights |= L_COCKPIT;
    if (firing && random(10) < 6) lights |= L_GUN_L | L_GUN_R;
    writeLights(lights);

    updateSound(now);
  }

  if (now - lastTelemetryMs >= TELEMETRY_MS) {
    lastTelemetryMs = now;
    sendTelemetry();
  }
}
