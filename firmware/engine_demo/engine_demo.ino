// Skanderbeg Airlines: P-47 engine demo (motor + sound)
//
// START button: engine coughs, catches and idles. Press again to shut down.
// THROTTLE + / -: prop speed and engine pitch rise and fall together.
// GUNS (hold): machine-gun bursts while the engine runs.
//
// Wiring (same pins as the final flight computer firmware):
//   D5  -> DRV8871 IN1        (DRV8871 IN2 -> GND)
//   D8  -> 330 ohm -> 2N2222 base; speaker + 10 ohm from 5V to collector; emitter to GND
//   A3  START button to GND
//   A1  THROTTLE + button to GND
//   A2  THROTTLE - button to GND
//   A5  GUNS button to GND
//   Nano GND, DRV8871 GND and the motor supply's minus side all connected.

#include <stdio.h>

const uint8_t PIN_PROP     = 5;
const uint8_t PIN_SPEAKER  = 8;
const uint8_t PIN_START    = A3;
const uint8_t PIN_THR_UP   = A1;
const uint8_t PIN_THR_DOWN = A2;
const uint8_t PIN_GUNS     = A5;

// Prop speed cap: the 130 motor is rated up to about 6V.
// PROP_PWM_MAX = 255 * 6 / supply volts   (9V supply or 9V battery -> 170)
const uint8_t PROP_PWM_MAX  = 170;
const uint8_t PROP_IDLE_PWM = 70;    // raise this if the prop won't turn at idle
const uint8_t PROP_KICK_PWM = 150;   // short push to get the motor turning
const uint8_t THROTTLE_STEP = 10;    // % per tap

const unsigned long COUGH_MS     = 2000;
const unsigned long SPINDOWN_MS  = 1500;
const unsigned long TICK_MS      = 20;
const unsigned long DEBOUNCE_MS  = 30;
const unsigned long REPEAT_DELAY = 400;  // hold a throttle button to keep changing
const unsigned long REPEAT_EVERY = 150;

enum EngineState : uint8_t { OFF, STARTING, RUNNING, STOPPING };
EngineState engine = OFF;
unsigned long stateStartMs = 0, lastTickMs = 0;
uint8_t throttle = 0;          // 0-100 %
float propPwm = 0;             // ramps smoothly toward its target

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

void report(const char *what) {
  char buf[48];
  snprintf(buf, sizeof(buf), "%s  throttle=%u%%\n", what, throttle);
  Serial.print(buf);
}

void setState(EngineState s, unsigned long now) {
  engine = s;
  stateStartMs = now;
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
  randomSeed(analogRead(A7));
  Serial.print("P-47 engine demo ready. Press START.\n");
}

void loop() {
  unsigned long now = millis();

  // ---------- Buttons ----------
  if (pressed(bStart, now)) {
    if (engine == OFF || engine == STOPPING) {
      throttle = 30;
      setState(STARTING, now);
      report("Engine start");
    } else {
      setState(STOPPING, now);
      report("Engine stop");
    }
  }
  if (pressedOrHeld(bUp, now) && engine == RUNNING) {
    throttle = (throttle + THROTTLE_STEP > 100) ? 100 : throttle + THROTTLE_STEP;
    report("Throttle up");
  }
  if (pressedOrHeld(bDown, now) && engine == RUNNING) {
    throttle = (throttle < THROTTLE_STEP) ? 0 : throttle - THROTTLE_STEP;
    report("Throttle down");
  }
  bool guns = digitalRead(PIN_GUNS) == LOW && engine == RUNNING;

  // ---------- 50 Hz update ----------
  if (now - lastTickMs < TICK_MS) return;
  lastTickMs = now;
  unsigned long t = now - stateStartMs;
  float target = 0;

  switch (engine) {
    case OFF:
      target = 0;
      noTone(PIN_SPEAKER);
      break;

    case STARTING:
      if (t < 150) {
        target = PROP_KICK_PWM;                       // break the motor loose
        propPwm = PROP_KICK_PWM;
      } else {
        target = random(3) ? PROP_IDLE_PWM : 0;       // sputter
        propPwm = target;
      }
      if (random(3) == 0) tone(PIN_SPEAKER, 40 + random(40)); else noTone(PIN_SPEAKER);
      if (t >= COUGH_MS) { setState(RUNNING, now); report("Engine running"); }
      break;

    case RUNNING: {
      target = PROP_IDLE_PWM + (float)(PROP_PWM_MAX - PROP_IDLE_PWM) * throttle / 100.0f;
      static uint8_t tick = 0;
      tick++;
      if (guns) {
        // ~25 rounds a second: short bright bursts with gaps
        if (tick & 1) tone(PIN_SPEAKER, 600 + random(900)); else noTone(PIN_SPEAKER);
      } else {
        // Low engine growl: pitch follows throttle, with a little wobble
        int freq = 55 + throttle * 85 / 100 + random(7) - 3;
        tone(PIN_SPEAKER, freq);
      }
      break;
    }

    case STOPPING: {
      float f = 1.0f - (float)t / SPINDOWN_MS;        // 1 -> 0 over the spin-down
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

  // Ramp the prop smoothly so it never jerks or throws a blade
  if (engine == RUNNING || engine == STOPPING || engine == OFF) {
    const float step = 4.0f;
    if (propPwm < target) propPwm = (propPwm + step > target) ? target : propPwm + step;
    else if (propPwm > target) propPwm = (propPwm - step < target) ? target : propPwm - step;
  }
  analogWrite(PIN_PROP, (uint8_t)propPwm);
}
