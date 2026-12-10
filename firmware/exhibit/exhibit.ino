// Skanderbeg Airlines: P-47 Thunderbolt exhibit, all-in-one Nano sketch
//
// Engine:  START (or cover the light sensor) -> cough, catch, idle. START again -> spin down.
// Throttle: knob on A0, or the THR+ / THR- buttons.
// Guns:    GUNS button or the joystick click -> bursts, plus gun-flash LEDs.
// Flying:  joystick banks and pitches a simple flight model. It tilts the plane on
//          the servo mount (if fitted) and is sent out of TX1 for the screen.
// Lights:  red left wingtip blinks while the engine is off, steady when running;
//          green right wingtip and white tail on while running.
// Auto-off after 90 s with nobody touching anything.
//
// Every add-on can be switched off below. Anything switched off is ignored, so a
// part that isn't wired yet can't make the plane misbehave.
//
// Wiring (Nano, rows count from the USB end):
//   D1  TX1 -> 10k -> screen GPIO35 (P3), 20k from GPIO35 to GND, grounds joined
//   D2  red LED (330 ohm)        D4  green LED (330 ohm)     D7  white LED (330 ohm)
//   D12 gun-flash LEDs (330 ohm each, two at most)
//   D3  joystick click (SW) to GND
//   D5  DRV8871 IN1 (IN2 -> GND, VM pin unconnected, 9V into the POWER terminal)
//   D6  stall shaker (via transistor, optional)
//   D8  330 ohm -> 2N2222 base; speaker + 47 ohm from 5V to collector; emitter to GND
//   D9  bank servo signal        D10 pitch servo signal (servos on their own 5V)
//   A0  throttle knob wiper (ends to 5V and GND)
//   A1  THR+ button   A2  THR- button   A3  START button   A5  GUNS button (all to GND)
//   A4  light sensor (other leg to GND, no resistor)
//   A6  joystick VRx  A7  joystick VRy (joystick +5V and GND from the Nano)

#include <stdio.h>
#include <Servo.h>

// ---------------- Switch parts on (1) or off (0) ----------------
#define USE_KNOB          1
#define USE_LIGHT_SENSOR  1
#define USE_LIGHTS        1
#define USE_JOYSTICK      1
#define USE_SERVOS        0   // set to 1 once the tilt mount is built
#define USE_SHAKER        0   // set to 1 if a shaker motor is wired to D6
#define SEND_TO_SCREEN    1

// If pushing the stick right banks left, or pushing it forward pitches up, flip these.
#define INVERT_X 0
#define INVERT_Y 0
// If a servo tilts the wrong way, flip these.
#define SERVO_BANK_REVERSED  0
#define SERVO_PITCH_REVERSED 0

// ---------------- Pins ----------------
const uint8_t PIN_PROP     = 5;
const uint8_t PIN_SPEAKER  = 8;
const uint8_t PIN_START    = A3;
const uint8_t PIN_THR_UP   = A1;
const uint8_t PIN_THR_DOWN = A2;
const uint8_t PIN_GUNS     = A5;
const uint8_t PIN_KNOB     = A0;
const uint8_t PIN_LIGHT    = A4;
const uint8_t PIN_STICK_X  = A6;
const uint8_t PIN_STICK_Y  = A7;
const uint8_t PIN_STICK_SW = 3;
const uint8_t PIN_LED_RED   = 2;
const uint8_t PIN_LED_GREEN = 4;
const uint8_t PIN_LED_WHITE = 7;
const uint8_t PIN_LED_GUNS  = 12;
const uint8_t PIN_SHAKER    = 6;
const uint8_t PIN_SERVO_BANK  = 9;
const uint8_t PIN_SERVO_PITCH = 10;

// ---------------- Tuning ----------------
// Prop speed cap: the 130 motor is rated up to about 6V.
// PROP_PWM_MAX = 255 * motor volts / supply volts   (6V motor on 9V -> 170, 3V motor -> 85)
const uint8_t PROP_PWM_MAX  = 170;
const uint8_t PROP_IDLE_PWM = 70;    // set to the number where your prop starts turning, plus 10
const uint8_t PROP_KICK_PWM = 150;   // short push to break the motor loose at start-up
const uint8_t THROTTLE_STEP = 10;    // % per button tap

const float BANK_MAX_DEG  = 30;      // full stick = this much bank on the screen
const float PITCH_MAX_DEG = 15;
const float SERVO_LIMIT_DEG = 20;    // the real plane never tilts more than this
const int   STICK_DEADZONE = 40;     // of 0-1023, ignores a stick resting slightly off-center

const unsigned long COUGH_MS     = 2000;
const unsigned long SPINDOWN_MS  = 1500;
const unsigned long AUTO_OFF_MS  = 90000;
const unsigned long TICK_MS      = 20;    // 50 Hz
const unsigned long TELEMETRY_MS = 50;    // 20 lines a second to the screen
const unsigned long DEBOUNCE_MS  = 30;
const unsigned long REPEAT_DELAY = 400;
const unsigned long REPEAT_EVERY = 150;
const unsigned long COVER_MS     = 250;   // light sensor must stay covered this long

// ---------------- State ----------------
enum EngineState : uint8_t { OFF, STARTING, RUNNING, STOPPING };
EngineState engine = OFF;
unsigned long stateStartMs = 0, lastTickMs = 0, lastTelemetryMs = 0, lastInputMs = 0;
uint8_t throttle = 0;          // 0-100 %
float propPwm = 0;
bool firing = false, gunFlash = false;

// Flight model
float bank = 0, pitch = 0, heading = 270, airspeed = 0, altitude = 0;
bool stalled = false;
float stickX = 0, stickY = 0;  // -1..1
int stickCenterX = 512, stickCenterY = 512;

// Knob and light sensor
int lastKnob = -1;
float lightBase = 0;
unsigned long coveredSinceMs = 0;
bool coverArmed = true;

#if USE_SERVOS
Servo servoBank, servoPitch;
float servoBankDeg = 0, servoPitchDeg = 0;
int lastBankUs = 0, lastPitchUs = 0;
#endif

struct Button {
  uint8_t pin;
  bool stable, lastRaw;
  unsigned long changedMs, pressedMs, lastRepeatMs;
};
Button bStart = { PIN_START, false, false, 0, 0, 0 };
Button bUp    = { PIN_THR_UP, false, false, 0, 0, 0 };
Button bDown  = { PIN_THR_DOWN, false, false, 0, 0, 0 };

// Debounced: true once when the button goes down.
bool pressed(Button &b, unsigned long now) {
  bool raw = digitalRead(b.pin) == LOW;
  if (raw != b.lastRaw) { b.lastRaw = raw; b.changedMs = now; }
  if (now - b.changedMs >= DEBOUNCE_MS && raw != b.stable) {
    b.stable = raw;
    if (raw) { b.pressedMs = now; b.lastRepeatMs = now; return true; }
  }
  return false;
}

// Like pressed(), but repeats while held (for throttle).
bool pressedOrHeld(Button &b, unsigned long now) {
  if (pressed(b, now)) return true;
  if (b.stable && now - b.pressedMs > REPEAT_DELAY && now - b.lastRepeatMs > REPEAT_EVERY) {
    b.lastRepeatMs = now;
    return true;
  }
  return false;
}

float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

void report(const char *what) {
  char buf[48];
  snprintf(buf, sizeof(buf), "%s  throttle=%u%%\n", what, throttle);
  Serial.print(buf);
}

void setState(EngineState s, unsigned long now) {
  engine = s;
  stateStartMs = now;
}

void startEngine(unsigned long now, const char *why) {
  if (engine == OFF || engine == STOPPING) {
    throttle = 30;
    altitude = 5000;     // the exhibit "flies" at cruise altitude
    heading = 270;
    setState(STARTING, now);
    report(why);
  }
}

void stopEngine(unsigned long now, const char *why) {
  if (engine == STARTING || engine == RUNNING) {
    setState(STOPPING, now);
    report(why);
  }
}

// Stick axis: 0-1023 reading -> -1..1 with a dead zone around center.
float stickAxis(int raw, int center) {
  int d = raw - center;
  if (d > -STICK_DEADZONE && d < STICK_DEADZONE) return 0;
  float span = (d > 0) ? (1023 - center - STICK_DEADZONE) : (center - STICK_DEADZONE);
  if (span < 100) span = 100;
  return clampf((d > 0 ? d - STICK_DEADZONE : d + STICK_DEADZONE) / span, -1, 1);
}

void readInputs(unsigned long now) {
  // Buttons
  if (pressed(bStart, now)) {
    lastInputMs = now;
    if (engine == OFF || engine == STOPPING) startEngine(now, "Engine start");
    else stopEngine(now, "Engine stop");
  }
  if (pressedOrHeld(bUp, now)) {
    lastInputMs = now;
    if (engine == RUNNING) {
      throttle = (throttle + THROTTLE_STEP > 100) ? 100 : throttle + THROTTLE_STEP;
      report("Throttle up");
    }
  }
  if (pressedOrHeld(bDown, now)) {
    lastInputMs = now;
    if (engine == RUNNING) {
      throttle = (throttle < THROTTLE_STEP) ? 0 : throttle - THROTTLE_STEP;
      report("Throttle down");
    }
  }

  bool gunsHeld = digitalRead(PIN_GUNS) == LOW;
#if USE_JOYSTICK
  gunsHeld = gunsHeld || digitalRead(PIN_STICK_SW) == LOW;
#endif
  if (gunsHeld) lastInputMs = now;
  firing = gunsHeld && engine == RUNNING;
}

// Knob, light sensor and joystick are read at 50 Hz with the flight model.
void readAnalog(unsigned long now) {
#if USE_KNOB
  int knob = (int)((long)analogRead(PIN_KNOB) * 100 / 1023);
  if (lastKnob < 0) lastKnob = knob;
  // Only a real turn of the knob takes over, so the buttons keep working too.
  if (knob > lastKnob + 2 || knob < lastKnob - 2) {
    lastKnob = knob;
    lastInputMs = now;
    if (engine == RUNNING) throttle = knob;
  }
#endif

#if USE_LIGHT_SENSOR
  // With the internal pull-up, light reads low and a covered sensor reads high.
  // The baseline follows the room's light slowly, so museum lighting can't trigger it.
  // Unplugged or in a dark room, the threshold sits at the top and nothing happens.
  int raw = analogRead(PIN_LIGHT);
  float threshold = lightBase + (1023 - lightBase) * 0.5f;
  bool covered = raw > threshold && (1023 - lightBase) > 150;
  if (covered) {
    if (coveredSinceMs == 0) coveredSinceMs = now;
    if (coverArmed && now - coveredSinceMs >= COVER_MS) {
      coverArmed = false;
      lastInputMs = now;
      startEngine(now, "Sensor covered: engine start");
    }
  } else {
    coveredSinceMs = 0;
    coverArmed = true;
    lightBase = lightBase * 0.995f + raw * 0.005f;
  }
#endif

#if USE_JOYSTICK
  float x = stickAxis(analogRead(PIN_STICK_X), stickCenterX);
  float y = stickAxis(analogRead(PIN_STICK_Y), stickCenterY);
  if (INVERT_X) x = -x;
  if (INVERT_Y) y = -y;
  stickX = x;
  stickY = y;
  if (x != 0 || y != 0) lastInputMs = now;
#endif
}

// Simple teaching flight model (not a real simulator). Degrees, mph, feet, seconds.
void flightStep(float dt) {
  bool flying = engine == RUNNING || engine == STARTING;
  float bankTarget  = flying ? stickX * BANK_MAX_DEG : 0;
  float pitchTarget = flying ? -stickY * PITCH_MAX_DEG : 0;   // pull back = nose up

  // Stall: too slow with the nose high. The nose drops and stays down until
  // the speed comes back or the stick is let go.
  if (engine != RUNNING) stalled = false;
  else if (!stalled && airspeed < 200 && pitch > 8) stalled = true;
  else if (stalled && (airspeed > 230 || stickY >= 0)) stalled = false;
  if (stalled) pitchTarget = -8;

  bank  += (bankTarget - bank) * 2.5f * dt;
  pitch += (pitchTarget - pitch) * 2.0f * dt;

  float speedTarget = 0;
  if (engine == RUNNING) speedTarget = 150 + 2.8f * throttle - 4 * pitch;   // ~430 mph at full throttle
  else if (engine == STARTING) speedTarget = 150;
  airspeed += (speedTarget - airspeed) * 0.5f * dt;
  if (airspeed < 0) airspeed = 0;

  if (flying) {
    float climbFps = airspeed * 1.4667f * sinf(pitch * 0.01745f);
    altitude = clampf(altitude + climbFps * dt, 500, 40000);
    // Turn rate from bank (exaggerated 3x so visitors see the heading move)
    float v = airspeed * 1.4667f;
    if (v > 50) heading += 3.0f * (32.2f * tanf(bank * 0.01745f) / v) * 57.3f * dt;
    while (heading >= 360) heading -= 360;
    while (heading < 0) heading += 360;
  }
}

#if USE_SERVOS
void driveServos(float dt) {
  // Follow the flight model, limited to +/- SERVO_LIMIT_DEG and 60 degrees a second.
  float bTarget = clampf(bank, -SERVO_LIMIT_DEG, SERVO_LIMIT_DEG);
  float pTarget = clampf(pitch, -SERVO_LIMIT_DEG, SERVO_LIMIT_DEG);
  float step = 60 * dt;
  servoBankDeg  += clampf(bTarget - servoBankDeg, -step, step);
  servoPitchDeg += clampf(pTarget - servoPitchDeg, -step, step);
  // 1500 us = center; about 11 us per degree on an SG90/MG90S
  int bUs = 1500 + (int)((SERVO_BANK_REVERSED ? -servoBankDeg : servoBankDeg) * 11);
  int pUs = 1500 + (int)((SERVO_PITCH_REVERSED ? -servoPitchDeg : servoPitchDeg) * 11);
  if (bUs != lastBankUs) { servoBank.writeMicroseconds(bUs); lastBankUs = bUs; }
  if (pUs != lastPitchUs) { servoPitch.writeMicroseconds(pUs); lastPitchUs = pUs; }
}
#endif

void updateLights(unsigned long now) {
#if USE_LIGHTS
  bool on = engine != OFF;
  digitalWrite(PIN_LED_RED, on ? HIGH : ((now / 500) % 2 ? HIGH : LOW));  // beacon while waiting
  digitalWrite(PIN_LED_GREEN, on ? HIGH : LOW);
  digitalWrite(PIN_LED_WHITE, on ? HIGH : LOW);
  digitalWrite(PIN_LED_GUNS, gunFlash ? HIGH : LOW);
#endif
#if USE_SHAKER
  digitalWrite(PIN_SHAKER, stalled ? HIGH : LOW);
#endif
}

// One line for the screen, 20 times a second:  T,bank*10,pitch*10,heading,mph,feet,throttle,flags
// flags: 1 running, 2 starting, 4 firing, 8 stall, 16 stopping
void sendTelemetry() {
#if SEND_TO_SCREEN
  uint8_t flags = (engine == RUNNING ? 1 : 0) | (engine == STARTING ? 2 : 0) |
                  (firing ? 4 : 0) | (stalled ? 8 : 0) | (engine == STOPPING ? 16 : 0);
  char buf[48];
  snprintf(buf, sizeof(buf), "T,%d,%d,%d,%d,%ld,%u,%u\n",
           (int)(bank * 10), (int)(pitch * 10), (int)heading, (int)airspeed,
           (long)(engine == OFF ? 0 : altitude), throttle, flags);
  Serial.print(buf);
#endif
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_PROP, OUTPUT);
  pinMode(PIN_SPEAKER, OUTPUT);
  pinMode(PIN_START, INPUT_PULLUP);
  pinMode(PIN_THR_UP, INPUT_PULLUP);
  pinMode(PIN_THR_DOWN, INPUT_PULLUP);
  pinMode(PIN_GUNS, INPUT_PULLUP);
  analogWrite(PIN_PROP, 0);
#if USE_LIGHTS
  pinMode(PIN_LED_RED, OUTPUT);
  pinMode(PIN_LED_GREEN, OUTPUT);
  pinMode(PIN_LED_WHITE, OUTPUT);
  pinMode(PIN_LED_GUNS, OUTPUT);
#endif
#if USE_SHAKER
  pinMode(PIN_SHAKER, OUTPUT);
#endif
#if USE_LIGHT_SENSOR
  pinMode(PIN_LIGHT, INPUT_PULLUP);
  long sum = 0;
  for (int i = 0; i < 16; i++) sum += analogRead(PIN_LIGHT);
  lightBase = sum / 16.0f;
#endif
#if USE_JOYSTICK
  pinMode(PIN_STICK_SW, INPUT_PULLUP);
  // Keep hands off the stick while the Nano starts: this reads its resting center.
  long sx = 0, sy = 0;
  for (int i = 0; i < 16; i++) { sx += analogRead(PIN_STICK_X); sy += analogRead(PIN_STICK_Y); }
  stickCenterX = sx / 16;
  stickCenterY = sy / 16;
#endif
#if USE_SERVOS
  servoBank.attach(PIN_SERVO_BANK, 1000, 2000);
  servoPitch.attach(PIN_SERVO_PITCH, 1000, 2000);
  servoBank.writeMicroseconds(1500);
  servoPitch.writeMicroseconds(1500);
#endif
  randomSeed(analogRead(A7) ^ analogRead(A6));
  Serial.print("P-47 exhibit ready. Press START or cover the sensor.\n");
}

void loop() {
  unsigned long now = millis();
  readInputs(now);

  if (now - lastTickMs < TICK_MS) return;
  float dt = (lastTickMs == 0) ? 0.02f : (now - lastTickMs) / 1000.0f;
  if (dt > 0.1f) dt = 0.1f;
  lastTickMs = now;

  readAnalog(now);

  if (engine == RUNNING && now - lastInputMs > AUTO_OFF_MS) stopEngine(now, "Nobody flying: auto-off");

  unsigned long t = now - stateStartMs;
  float target = 0;
  gunFlash = false;

  switch (engine) {
    case OFF:
      target = 0;
      noTone(PIN_SPEAKER);
      break;

    case STARTING:
      if (t < 150) {
        target = PROP_KICK_PWM;
        propPwm = PROP_KICK_PWM;
      } else {
        target = random(3) ? PROP_IDLE_PWM : 0;       // sputter
        propPwm = target;
      }
      if (random(3) == 0) tone(PIN_SPEAKER, 40 + random(40)); else noTone(PIN_SPEAKER);
      if (t >= COUGH_MS) { setState(RUNNING, now); lastInputMs = now; report("Engine running"); }
      break;

    case RUNNING: {
      target = PROP_IDLE_PWM + (float)(PROP_PWM_MAX - PROP_IDLE_PWM) * throttle / 100.0f;
      static uint8_t tick = 0;
      tick++;
      if (firing) {
        gunFlash = tick & 1;
        if (gunFlash) tone(PIN_SPEAKER, 600 + random(900)); else noTone(PIN_SPEAKER);
      } else {
        int freq = 55 + throttle * 85 / 100 + random(7) - 3;
        tone(PIN_SPEAKER, freq);
      }
      break;
    }

    case STOPPING: {
      float f = 1.0f - (float)t / SPINDOWN_MS;
      if (f <= 0) {
        setState(OFF, now);
        throttle = 0;
        propPwm = 0;
        noTone(PIN_SPEAKER);
        report("Engine off");
        break;
      }
      target = PROP_IDLE_PWM * f;
      if (random(4) == 0) noTone(PIN_SPEAKER); else tone(PIN_SPEAKER, 35 + (int)(40 * f));
      break;
    }
  }

  // Ramp the prop smoothly so it never jerks
  if (engine != STARTING) {
    const float step = 4.0f;
    if (propPwm < target) propPwm = (propPwm + step > target) ? target : propPwm + step;
    else if (propPwm > target) propPwm = (propPwm - step < target) ? target : propPwm - step;
  }
  analogWrite(PIN_PROP, (uint8_t)propPwm);

  flightStep(dt);
#if USE_SERVOS
  driveServos(dt);
#endif
  updateLights(now);

  if (now - lastTelemetryMs >= TELEMETRY_MS) {
    lastTelemetryMs = now;
    sendTelemetry();
  }
}
