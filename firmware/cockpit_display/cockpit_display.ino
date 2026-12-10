// Skanderbeg Airlines: P-47 cockpit display
// For the ESP32 "Cheap Yellow Display" (ESP32-2432S028R).
//
// Arduino IDE setup:
//   Board:   ESP32 Dev Module   (Boards Manager: "esp32" by Espressif)
//   Library: LovyanGFX          (Library Manager)
//
// It reads the Nano's flight data on GPIO35 (P3 connector) and draws an artificial
// horizon, airspeed, altitude, heading, throttle, engine state and a stall warning.
// The same lines typed into the Serial Monitor (115200 baud) work too, for testing.
// With no data for 2 seconds it flies a demo and says NO SIGNAL FROM NANO, so you can
// check the screen before it's wired to anything.
//
// Line format from the Nano: T,bank*10,pitch*10,heading,mph,feet,throttle,flags
// flags: 1 running, 2 starting, 4 firing, 8 stall, 16 stopping

#define LGFX_USE_V1
#include <LovyanGFX.hpp>

// Boards with two USB ports (USB-C + micro-USB) use an ST7789 panel: set this to 1.
// Boards with one micro-USB port use an ILI9341: leave it at 0.
#define PANEL_ST7789 0
// If the picture is upside down, change 1 to 3.
#define SCREEN_ROTATION 1
// If colors look inverted (black background shows white), flip this.
#define INVERT_COLORS 0

const int RX_PIN = 35;            // P3 connector, input only
const long BAUD = 115200;

class LGFX : public lgfx::LGFX_Device {
#if PANEL_ST7789
  lgfx::Panel_ST7789 _panel;
#else
  lgfx::Panel_ILI9341 _panel;
#endif
  lgfx::Bus_SPI _bus;
  lgfx::Light_PWM _light;

public:
  LGFX() {
    {
      auto cfg = _bus.config();
      cfg.spi_host = SPI2_HOST;   // HSPI on the CYD
      cfg.spi_mode = 0;
      cfg.freq_write = 40000000;
      cfg.freq_read = 16000000;
      cfg.spi_3wire = false;
      cfg.use_lock = true;
      cfg.pin_sclk = 14;
      cfg.pin_mosi = 13;
      cfg.pin_miso = 12;
      cfg.pin_dc = 2;
      _bus.config(cfg);
      _panel.setBus(&_bus);
    }
    {
      auto cfg = _panel.config();
      cfg.pin_cs = 15;
      cfg.pin_rst = -1;
      cfg.pin_busy = -1;
      cfg.panel_width = 240;
      cfg.panel_height = 320;
      cfg.offset_x = 0;
      cfg.offset_y = 0;
      cfg.offset_rotation = 0;
      cfg.readable = true;
#if PANEL_ST7789
      cfg.invert = !INVERT_COLORS;
#else
      cfg.invert = INVERT_COLORS;
#endif
      cfg.rgb_order = false;
      cfg.dlen_16bit = false;
      cfg.bus_shared = false;
      _panel.config(cfg);
    }
    {
      auto cfg = _light.config();
      cfg.pin_bl = 21;
      cfg.invert = false;
      cfg.freq = 44100;
      cfg.pwm_channel = 7;
      _light.config(cfg);
      _panel.setLight(&_light);
    }
    setPanel(&_panel);
  }
};

LGFX tft;
LGFX_Sprite frame(&tft);

// The on-board RGB LED is lit by LOW. Green flickers when data arrives.
const int LED_RED = 4, LED_GREEN = 16, LED_BLUE = 17;

struct Flight {
  float bank, pitch, heading, speed, altitude, throttle;
  int flags;
};
Flight live = {0, 0, 270, 0, 0, 0, 0};
Flight shown = live;
unsigned long lastDataMs = 0;
bool haveData = false;

char lineBuf[64];
uint8_t lineLen = 0;

uint16_t SKY, GROUND, PANEL_BG, AMBER;

void parseLine(const char *s) {
  int b, p, h, v, thr, fl;
  long a;
  if (sscanf(s, "T,%d,%d,%d,%d,%ld,%d,%d", &b, &p, &h, &v, &a, &thr, &fl) == 7) {
    live.bank = b / 10.0f;
    live.pitch = p / 10.0f;
    live.heading = h;
    live.speed = v;
    live.altitude = a;
    live.throttle = thr;
    live.flags = fl;
    lastDataMs = millis();
    haveData = true;
    digitalWrite(LED_GREEN, (millis() / 50) % 2 ? LOW : HIGH);
  }
}

// Collects characters into lines. Junk (e.g. while the Nano resets) is simply dropped.
void feed(int c) {
  if (c == '\n') {
    lineBuf[lineLen] = 0;
    parseLine(lineBuf);
    lineLen = 0;
  } else if (c != '\r') {
    if (lineLen < sizeof(lineBuf) - 1) lineBuf[lineLen++] = (char)c;
    else lineLen = 0;
  }
}

bool demoMode() { return !haveData || millis() - lastDataMs > 2000; }

void demoFlight() {
  float t = millis() / 1000.0f;
  live.bank = 25 * sinf(t * 0.5f);
  live.pitch = 8 * sinf(t * 0.31f);
  live.heading = fmodf(270 + t * 6, 360);
  live.speed = 320 + 40 * sinf(t * 0.2f);
  live.altitude = 5000 + 800 * sinf(t * 0.15f);
  live.throttle = 65;
  live.flags = 1;
}

// Smooth the 20 Hz data into ~30 frames a second.
void smooth() {
  const float k = 0.35f;
  shown.bank += (live.bank - shown.bank) * k;
  shown.pitch += (live.pitch - shown.pitch) * k;
  float dh = live.heading - shown.heading;
  if (dh > 180) dh -= 360;
  if (dh < -180) dh += 360;
  shown.heading += dh * k;
  if (shown.heading < 0) shown.heading += 360;
  if (shown.heading >= 360) shown.heading -= 360;
  shown.speed += (live.speed - shown.speed) * k;
  shown.altitude += (live.altitude - shown.altitude) * k;
  shown.throttle += (live.throttle - shown.throttle) * k;
  shown.flags = live.flags;
}

void box(int x, int y, int w, int h) {
  frame.fillRect(x, y, w, h, PANEL_BG);
  frame.drawRect(x, y, w, h, TFT_WHITE);
}

void drawHorizon() {
  const int cx = 160, cy = 120;
  const float pxPerDeg = 4.0f;
  float a = shown.bank * DEG_TO_RAD;
  float dx = cosf(a), dy = -sinf(a);       // along the horizon
  float nx = sinf(a), ny = cosf(a);        // toward the ground
  float off = shown.pitch * pxPerDeg;      // nose up moves the horizon down
  float px = cx + nx * off, py = cy + ny * off;

  frame.fillScreen(SKY);
  int ax = px - dx * 400, ay = py - dy * 400;
  int bx = px + dx * 400, by = py + dy * 400;
  int a2x = ax + nx * 600, a2y = ay + ny * 600;
  int b2x = bx + nx * 600, b2y = by + ny * 600;
  frame.fillTriangle(ax, ay, bx, by, b2x, b2y, GROUND);
  frame.fillTriangle(ax, ay, b2x, b2y, a2x, a2y, GROUND);
  frame.drawLine(ax, ay, bx, by, TFT_WHITE);
  frame.drawLine(ax + nx, ay + ny, bx + nx, by + ny, TFT_WHITE);

  // Pitch ladder
  frame.setFont(&fonts::Font0);
  frame.setTextDatum(textdatum_t::middle_center);
  frame.setTextColor(TFT_WHITE);
  for (int deg = -20; deg <= 20; deg += 5) {
    if (deg == 0) continue;
    float o = (shown.pitch - deg) * pxPerDeg;
    float qx = cx + nx * o, qy = cy + ny * o;
    float half = (deg % 10 == 0) ? 32 : 14;
    frame.drawLine(qx - dx * half, qy - dy * half, qx + dx * half, qy + dy * half, TFT_WHITE);
    if (deg % 10 == 0) {
      char num[4];
      snprintf(num, sizeof(num), "%d", abs(deg));
      frame.drawString(num, qx + dx * (half + 10), qy + dy * (half + 10));
      frame.drawString(num, qx - dx * (half + 10), qy - dy * (half + 10));
    }
  }

  // Bank scale (fixed ticks) and the sky pointer that turns with the horizon
  const int r = 92;
  const int ticks[] = {-30, -20, -10, 0, 10, 20, 30};
  for (int i = 0; i < 7; i++) {
    float ta = ticks[i] * DEG_TO_RAD;
    float ux = sinf(ta), uy = -cosf(ta);
    int len = (ticks[i] % 30 == 0) ? 10 : 6;
    frame.drawLine(cx + ux * r, cy + uy * r, cx + ux * (r + len), cy + uy * (r + len), TFT_WHITE);
  }
  float sx = -nx, sy = -ny;   // straight up in the world
  float tipX = cx + sx * (r - 2), tipY = cy + sy * (r - 2);
  float baseX = cx + sx * (r - 12), baseY = cy + sy * (r - 12);
  frame.fillTriangle(tipX, tipY, baseX + dx * 6, baseY + dy * 6, baseX - dx * 6, baseY - dy * 6, TFT_YELLOW);

  // The airplane symbol stays fixed in the middle
  frame.fillRect(cx - 62, cy - 2, 42, 5, AMBER);
  frame.fillRect(cx + 20, cy - 2, 42, 5, AMBER);
  frame.fillRect(cx - 22, cy - 2, 5, 12, AMBER);
  frame.fillRect(cx + 17, cy - 2, 5, 12, AMBER);
  frame.fillCircle(cx, cy, 4, AMBER);
}

void drawInstruments() {
  char buf[24];
  frame.setTextDatum(textdatum_t::middle_center);

  // Airspeed (left) and altitude (right)
  box(2, 98, 68, 44);
  box(250, 98, 68, 44);
  frame.setFont(&fonts::Font0);
  frame.setTextColor(TFT_LIGHTGREY);
  frame.drawString("MPH", 36, 108);
  frame.drawString("FEET", 284, 108);
  frame.setFont(&fonts::Font4);
  frame.setTextColor(TFT_WHITE);
  snprintf(buf, sizeof(buf), "%d", (int)(shown.speed + 0.5f));
  frame.drawString(buf, 36, 127);
  snprintf(buf, sizeof(buf), "%ld", (long)shown.altitude);
  if (shown.altitude >= 10000) frame.setFont(&fonts::Font2); else frame.setFont(&fonts::Font4);
  frame.drawString(buf, 284, 127);

  // Heading (bottom center)
  box(128, 210, 64, 28);
  frame.setFont(&fonts::Font4);
  snprintf(buf, sizeof(buf), "%03d", ((int)(shown.heading + 0.5f)) % 360);
  frame.drawString(buf, 160, 225);

  // Throttle (top right)
  box(250, 4, 68, 40);
  frame.setFont(&fonts::Font0);
  frame.setTextColor(TFT_LIGHTGREY);
  frame.drawString("THROTTLE", 284, 13);
  frame.setFont(&fonts::Font2);
  frame.setTextColor(TFT_WHITE);
  snprintf(buf, sizeof(buf), "%d%%", (int)(shown.throttle + 0.5f));
  frame.drawString(buf, 284, 32);

  // Engine state (top left)
  const char *state = "ENGINE OFF";
  uint16_t stateColor = TFT_LIGHTGREY;
  if (shown.flags & 4) { state = "GUNS!"; stateColor = TFT_RED; }
  else if (shown.flags & 1) { state = "RUNNING"; stateColor = TFT_GREEN; }
  else if (shown.flags & 2) { state = "STARTING"; stateColor = TFT_YELLOW; }
  else if (shown.flags & 16) { state = "SHUTDOWN"; stateColor = TFT_ORANGE; }
  box(2, 4, 96, 40);
  frame.setFont(&fonts::Font0);
  frame.setTextColor(TFT_LIGHTGREY);
  frame.drawString("P-47D ENGINE", 50, 13);
  frame.setFont(&fonts::Font2);
  frame.setTextColor(stateColor);
  frame.drawString(state, 50, 32);

  // Stall warning, flashing
  if ((shown.flags & 8) && (millis() / 250) % 2) {
    frame.fillRect(100, 150, 120, 30, TFT_RED);
    frame.setFont(&fonts::Font4);
    frame.setTextColor(TFT_WHITE);
    frame.drawString("STALL", 160, 166);
  }

  // Engine off: invite the visitor
  if (!demoMode() && (shown.flags & (1 | 2 | 16)) == 0) {
    frame.fillRect(40, 150, 240, 46, PANEL_BG);
    frame.drawRect(40, 150, 240, 46, TFT_YELLOW);
    frame.setFont(&fonts::Font2);
    frame.setTextColor(TFT_YELLOW);
    frame.drawString("PRESS START OR", 160, 164);
    frame.drawString("COVER THE SENSOR", 160, 182);
  }

  if (demoMode()) {
    frame.fillRect(60, 188, 200, 16, TFT_RED);
    frame.setFont(&fonts::Font0);
    frame.setTextColor(TFT_WHITE);
    frame.drawString("DEMO - NO SIGNAL FROM NANO", 160, 196);
  }
}

void setup() {
  Serial.begin(BAUD);                                  // USB, for testing
  Serial2.begin(BAUD, SERIAL_8N1, RX_PIN, -1);         // from the Nano, receive only
  pinMode(LED_RED, OUTPUT);
  pinMode(LED_GREEN, OUTPUT);
  pinMode(LED_BLUE, OUTPUT);
  digitalWrite(LED_RED, HIGH);
  digitalWrite(LED_GREEN, HIGH);
  digitalWrite(LED_BLUE, HIGH);

  tft.init();
  tft.setRotation(SCREEN_ROTATION);
  tft.setBrightness(255);
  SKY = tft.color565(40, 110, 200);
  GROUND = tft.color565(140, 90, 40);
  PANEL_BG = tft.color565(10, 10, 10);
  AMBER = tft.color565(255, 190, 0);

  frame.setColorDepth(8);
  if (!frame.createSprite(320, 240)) {
    tft.fillScreen(TFT_RED);
    tft.setTextColor(TFT_WHITE);
    tft.drawString("Not enough memory for the frame", 10, 10);
    while (true) delay(1000);
  }
  Serial.println("P-47 cockpit display ready");
}

void loop() {
  while (Serial2.available()) feed(Serial2.read());
  while (Serial.available()) feed(Serial.read());
  if (demoMode()) demoFlight();
  if (millis() - lastDataMs > 200) digitalWrite(LED_GREEN, HIGH);

  smooth();
  drawHorizon();
  drawInstruments();
  frame.pushSprite(0, 0);
}
