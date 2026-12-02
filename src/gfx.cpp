#include "app.h"
#include <time.h>

TFT_eSPI tft;
TFT_eSprite spr(&tft);
static bool sprOk = false;

bool canvasBegin() {
  if (sprOk) return true;
  spr.setColorDepth(16);
  if (spr.createSprite(SCR, SCR)) { sprOk = true; return true; }
  // Not enough RAM for 16-bit (115 KB): fall back to 8-bit (58 KB, fewer colours)
  spr.setColorDepth(8);
  if (spr.createSprite(SCR, SCR)) { sprOk = true; return true; }
  return false;
}

void canvasEnd() {
  if (sprOk) { spr.deleteSprite(); sprOk = false; }
}

void canvasPush() {
  if (sprOk) spr.pushSprite(0, 0);
}

uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) { return tft.color565(r, g, b); }

uint16_t mix(uint16_t a, uint16_t b, float t) {
  if (t <= 0) return a;
  if (t >= 1) return b;
  return tft.alphaBlend((uint8_t)(t * 255), b, a);
}

// deg: 0 = 12 o'clock, clockwise
void polar(float r, float deg, float &x, float &y, float cx, float cy) {
  float rad = deg * DEG_TO_RAD;
  x = cx + r * sinf(rad);
  y = cy - r * cosf(rad);
}

// Arc using clock angles (0 = 12 o'clock, clockwise). TFT_eSPI uses 0 = 6 o'clock.
void arc12(int r, int ir, float fromDeg, float toDeg, uint16_t col, uint16_t bg) {
  float span = toDeg - fromDeg;
  if (span <= 0) return;
  if (span >= 360) { spr.drawArc(CX, CY, r, ir, 0, 360, col, bg, false); return; }
  int a = ((int)lroundf(fromDeg) % 360 + 360 + 180) % 360;
  int b = ((int)lroundf(toDeg) % 360 + 360 + 180) % 360;
  if (a == b) return;
  spr.drawArc(CX, CY, r, ir, a, b, col, bg, true);
}

// Simple centred text screen drawn straight to the display (no sprite needed)
void drawMessage(const char *l1, const char *l2, const char *l3) {
  tft.fillScreen(TFT_BLACK);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString(l1, CX, l2 ? 95 : CY, 4);
  tft.setTextColor(rgb(170, 190, 210), TFT_BLACK);
  if (l2) tft.drawString(l2, CX, 130, 2);
  if (l3) tft.drawString(l3, CX, 152, 2);
}

ClockTime getClock() {
  static int lastSec = -1;
  static uint32_t secStart = 0;
  ClockTime c{};
  time_t now = time(nullptr);
  c.valid = now > 1700000000;  // NTP has synced
  struct tm t;
  localtime_r(&now, &t);
  c.h = t.tm_hour; c.m = t.tm_min; c.s = t.tm_sec;
  c.wday = t.tm_wday; c.mday = t.tm_mday; c.mon = t.tm_mon;
  if (t.tm_sec != lastSec) { lastSec = t.tm_sec; secStart = millis(); }
  c.sf = min(0.999f, (millis() - secStart) / 1000.0f);
  return c;
}

String hhmm(const ClockTime &c, bool h24) {
  int h = c.h;
  if (!h24) { h %= 12; if (h == 0) h = 12; }
  char b[8];
  snprintf(b, sizeof b, h24 ? "%02d:%02d" : "%d:%02d", h, c.m);
  return String(b);
}

const char *dayShort(int w) {
  static const char *d[] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
  return d[(w % 7 + 7) % 7];
}
const char *monShort(int m) {
  static const char *n[] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN",
                            "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};
  return n[(m % 12 + 12) % 12];
}
