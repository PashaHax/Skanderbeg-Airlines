// Skanderbeg Airlines: P-47 Thunderbolt fly-by-wire digital twin
// Panel Nano firmware
//
// Receives command lines from the browser app over USB serial, drives the
// gimbal servos, prop motor, LEDs and stick shaker, and reports switch state.
// Protocol: docs/serial-protocol.md   Wiring: docs/wiring.md

#include <Servo.h>

// ---------- Pins ----------
const uint8_t PIN_SERVO_BANK  = 9;
const uint8_t PIN_SERVO_PITCH = 10;
const uint8_t PIN_MOTOR_IN1   = 5;   // PWM
const uint8_t PIN_MOTOR_IN2   = 6;   // held LOW
const uint8_t PIN_595_DATA    = 11;
const uint8_t PIN_595_CLOCK   = 13;
const uint8_t PIN_595_LATCH   = 8;
const uint8_t PIN_SHAKER      = 3;   // PWM into 2N2222 base via 330 ohm
const uint8_t PIN_SW_MASTER   = 2;
const uint8_t PIN_SW_START    = 4;
const uint8_t PIN_SW_GUNS     = 7;

// ---------- Limits and tuning ----------
const int   BANK_LIMIT_DEG  = 45;
const int   PITCH_LIMIT_DEG = 20;

// Servo trims: adjust so the plane sits level at 0,0 after you mount it.
const int   BANK_TRIM_US    = 0;
const int   PITCH_TRIM_US   = 0;
// Flip to -1 if a servo moves the wrong way once mounted.
const int   BANK_DIR        = 1;
const int   PITCH_DIR       = 1;

const int   SERVO_CENTER_US = 1500;
const float US_PER_DEG      = 2000.0 / 180.0;  // SG90: 500-2500 us over 180 deg

// Prop speed cap. The 130 motor is rated 1.5-6V, the DRV8871 needs >= 6.5V.
// PROP_PWM_MAX = 255 * 6.0 / motor_supply_volts
//   9.0V supply -> 170     7.5V supply -> 204
const uint8_t PROP_PWM_MAX  = 170;

const float SLEW_DEG_PER_TICK = 1.5;   // servo smoothing: max change per 10 ms tick
const unsigned long TICK_MS        = 10;
const unsigned long WATCHDOG_MS    = 250;
const unsigned long SWITCH_SEND_MS = 200;

// Light bits (74HC595 outputs)
const uint8_t LIGHT_NAV_LEFT  = 1 << 0;
const uint8_t LIGHT_NAV_RIGHT = 1 << 1;
const uint8_t LIGHT_TAIL      = 1 << 2;
const uint8_t LIGHTS_SAFE     = LIGHT_NAV_LEFT | LIGHT_NAV_RIGHT | LIGHT_TAIL;

// ---------- State ----------
Servo bankServo;
Servo pitchServo;

float targetBank = 0, targetPitch = 0;
float currentBank = 0, currentPitch = 0;
uint8_t propPct = 0, shakePct = 0, lights = LIGHTS_SAFE;
uint8_t lastLightsSent = 0xFF;

unsigned long lastCommandMs = 0;
unsigned long lastTickMs = 0;
unsigned long lastSwitchSendMs = 0;
bool inSafeState = true;
uint8_t lastSwitchBits = 0xFF;

char lineBuf[48];
uint8_t lineLen = 0;

// ---------- Helpers ----------
int clampInt(long v, int lo, int hi) {
  if (v < lo) return lo;
  if (v > hi) return hi;
  return (int)v;
}

float slewToward(float current, float target, float step) {
  if (target > current + step) return current + step;
  if (target < current - step) return current - step;
  return target;
}

int degToUs(float deg, int dir, int trimUs) {
  return SERVO_CENTER_US + trimUs + (int)(dir * deg * US_PER_DEG);
}

void writeLights(uint8_t bits) {
  if (bits == lastLightsSent) return;
  digitalWrite(PIN_595_LATCH, LOW);
  shiftOut(PIN_595_DATA, PIN_595_CLOCK, MSBFIRST, bits);
  digitalWrite(PIN_595_LATCH, HIGH);
  lastLightsSent = bits;
}

void writeProp(uint8_t pct) {
  uint8_t pwm = (uint8_t)((uint16_t)pct * PROP_PWM_MAX / 100);
  analogWrite(PIN_MOTOR_IN1, pwm);
  digitalWrite(PIN_MOTOR_IN2, LOW);
}

void writeShaker(uint8_t pct) {
  analogWrite(PIN_SHAKER, (uint8_t)((uint16_t)pct * 255 / 100));
}

void enterSafeState() {
  targetBank = 0;
  targetPitch = 0;
  propPct = 0;
  shakePct = 0;
  lights = LIGHTS_SAFE;
  inSafeState = true;
}

// Parses "C,bank,pitch,prop,lights,shake". Returns true if valid.
bool parseCommand(char *line) {
  if (line[0] != 'C' || line[1] != ',') return false;
  long v[5];
  char *p = line + 2;
  for (uint8_t i = 0; i < 5; i++) {
    char *end;
    v[i] = strtol(p, &end, 10);
    if (end == p) return false;            // no number
    if (i < 4 && *end != ',') return false;
    p = end + 1;
  }
  targetBank  = clampInt(v[0], -BANK_LIMIT_DEG, BANK_LIMIT_DEG);
  targetPitch = clampInt(v[1], -PITCH_LIMIT_DEG, PITCH_LIMIT_DEG);
  propPct     = clampInt(v[2], 0, 100);
  lights      = clampInt(v[3], 0, 255);
  shakePct    = clampInt(v[4], 0, 100);
  return true;
}

void readSerial() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\r') continue;
    if (c == '\n') {
      lineBuf[lineLen] = '\0';
      if (parseCommand(lineBuf)) {
        lastCommandMs = millis();
        inSafeState = false;
      }
      lineLen = 0;
    } else if (lineLen < sizeof(lineBuf) - 1) {
      lineBuf[lineLen++] = c;
    } else {
      lineLen = 0;  // overflow: drop the line
    }
  }
}

void sendSwitches(bool force) {
  uint8_t bits = (digitalRead(PIN_SW_MASTER) ? 1 : 0)
               | (digitalRead(PIN_SW_START)  ? 2 : 0)
               | (digitalRead(PIN_SW_GUNS)   ? 4 : 0);
  unsigned long now = millis();
  if (force || bits != lastSwitchBits || now - lastSwitchSendMs >= SWITCH_SEND_MS) {
    Serial.print(F("S,"));
    Serial.print(bits & 1 ? 1 : 0); Serial.print(',');
    Serial.print(bits & 2 ? 1 : 0); Serial.print(',');
    Serial.println(bits & 4 ? 1 : 0);
    lastSwitchBits = bits;
    lastSwitchSendMs = now;
  }
}

// ---------- Main ----------
void setup() {
  Serial.begin(115200);

  pinMode(PIN_MOTOR_IN1, OUTPUT);
  pinMode(PIN_MOTOR_IN2, OUTPUT);
  pinMode(PIN_595_DATA, OUTPUT);
  pinMode(PIN_595_CLOCK, OUTPUT);
  pinMode(PIN_595_LATCH, OUTPUT);
  pinMode(PIN_SHAKER, OUTPUT);
  pinMode(PIN_SW_MASTER, INPUT);  // external 10k pulldowns
  pinMode(PIN_SW_START, INPUT);
  pinMode(PIN_SW_GUNS, INPUT);

  writeProp(0);
  writeShaker(0);
  writeLights(LIGHTS_SAFE);

  bankServo.attach(PIN_SERVO_BANK, 500, 2500);
  pitchServo.attach(PIN_SERVO_PITCH, 500, 2500);
  bankServo.writeMicroseconds(degToUs(0, BANK_DIR, BANK_TRIM_US));
  pitchServo.writeMicroseconds(degToUs(0, PITCH_DIR, PITCH_TRIM_US));

  enterSafeState();
  sendSwitches(true);
}

void loop() {
  readSerial();

  unsigned long now = millis();
  if (!inSafeState && now - lastCommandMs > WATCHDOG_MS) {
    enterSafeState();
  }

  if (now - lastTickMs >= TICK_MS) {
    lastTickMs = now;
    currentBank  = slewToward(currentBank,  targetBank,  SLEW_DEG_PER_TICK);
    currentPitch = slewToward(currentPitch, targetPitch, SLEW_DEG_PER_TICK);
    bankServo.writeMicroseconds(degToUs(currentBank, BANK_DIR, BANK_TRIM_US));
    pitchServo.writeMicroseconds(degToUs(currentPitch, PITCH_DIR, PITCH_TRIM_US));
    writeProp(propPct);
    writeShaker(shakePct);
    writeLights(lights);
  }

  sendSwitches(false);
}
