// Clock faces: two golf, two ice hockey
#include "app.h"

static const uint16_t WHITE = TFT_WHITE;

static void dateText(const ClockTime &c, char *out, size_t n) {
  snprintf(out, n, "%s %d %s", dayShort(c.wday), c.mday, monShort(c.mon));
}

static void syncing(uint16_t bg, uint16_t fg) {
  spr.fillSprite(bg);
  spr.setTextDatum(MC_DATUM);
  spr.setTextColor(fg);
  if (wifiOnline()) spr.drawString("Syncing time...", CX, CY, 2);
  else {
    spr.drawString("Offline: open the app", CX, CY - 9, 2);
    spr.drawString("on your phone to set the time", CX, CY + 9, 2);
  }
}

// A golf ball with a soft shadow and a few dimples
static void golfBall(float x, float y, float r, uint16_t shadowCol) {
  spr.fillSmoothCircle(x + 2, y + 2, r, shadowCol);
  spr.fillSmoothCircle(x, y, r, WHITE);
  if (r >= 5) {
    uint16_t d = rgb(205, 210, 215);
    spr.drawPixel(x - r / 3, y - r / 3, d);
    spr.drawPixel(x + r / 3, y - r / 4, d);
    spr.drawPixel(x, y + r / 3, d);
    spr.drawPixel(x - r / 2, y + r / 5, d);
  }
}

static void flag(int hx, int hy, int h) {
  spr.fillEllipse(hx, hy, 9, 4, rgb(15, 25, 15));
  spr.drawWideLine(hx, hy, hx, hy - h, 2, rgb(240, 240, 240));
  spr.fillTriangle(hx + 1, hy - h, hx + 1, hy - h + 14, hx + 20, hy - h + 7, rgb(225, 40, 45));
}

// ---------------------------------------------------------------- Golf: Green
static void faceGolfGreen(const ClockTime &c) {
  const uint16_t rough = rgb(28, 74, 36), g1 = rgb(74, 164, 74), g2 = rgb(62, 148, 64);
  const uint16_t collar = rgb(48, 118, 52), shade = rgb(30, 90, 36);
  for (int x = 0; x < SCR; x += 24) spr.fillRect(x, 0, 24, SCR, ((x / 24) & 1) ? g1 : g2);
  spr.drawArc(CX, CY, 121, 106, 0, 360, rough, rough, false);
  spr.drawArc(CX, CY, 106, 101, 0, 360, collar, collar, false);

  if (!c.valid) { syncing(g2, WHITE); return; }

  // Hour markers: golf balls
  for (int i = 0; i < 12; i++) {
    float x, y;
    polar(113, i * 30, x, y);
    golfBall(x, y, (i % 3 == 0) ? 5 : 3, rough);
  }

  char d[16];
  dateText(c, d, sizeof d);
  spr.setTextDatum(MC_DATUM);
  spr.setTextColor(WHITE);
  spr.drawString(d, CX, 58, 2);

  // Minutes: a golf ball that rolls round the green
  float x, y;
  float ma = (c.m + (c.s + c.sf) / 60.0f) * 6;
  polar(84, ma, x, y);
  golfBall(x, y, 7, shade);

  // The hole in the centre
  spr.fillSmoothCircle(CX, CY, 12, rgb(40, 104, 44));
  spr.fillSmoothCircle(CX, CY, 9, rgb(12, 20, 12));

  // Hours: the flagstick, standing out of the hole
  float ha = ((c.h % 12) + c.m / 60.0f) * 30;
  float tx, ty, bx, by, mx, my, fx, fy;
  polar(64, ha, tx, ty);                // top of the pin
  polar(44, ha, bx, by);                // bottom edge of the flag
  polar(54, ha, mx, my);
  polar(24, ha + 90, fx, fy, mx, my);   // flag tip, out to the side
  spr.drawWideLine(CX + 2, CY + 2, tx + 2, ty + 2, 3, shade);
  spr.fillTriangle(tx + 2, ty + 2, bx + 2, by + 2, fx + 2, fy + 2, shade);
  spr.drawWideLine(CX, CY, tx, ty, 3, rgb(245, 245, 240));
  spr.fillTriangle(tx, ty, bx, by, fx, fy, rgb(225, 40, 45));
  spr.fillSmoothCircle(tx, ty, 3, rgb(245, 245, 240));
}

// ---------------------------------------------------------------- Golf: Tee time
static void faceGolfTee(const ClockTime &c, bool h24) {
  spr.fillRectVGradient(0, 0, SCR, 150, rgb(60, 130, 215), rgb(175, 215, 250));
  spr.fillSmoothCircle(178, 58, 13, rgb(255, 225, 110));
  spr.fillEllipse(55, 158, 115, 26, rgb(70, 140, 80));
  spr.fillEllipse(195, 162, 95, 22, rgb(56, 126, 68));
  spr.fillRect(0, 158, SCR, 82, rgb(80, 168, 80));
  for (int y = 166; y < SCR; y += 16) spr.fillRect(0, y, SCR, 8, rgb(90, 180, 90));

  if (!c.valid) { syncing(rgb(60, 130, 215), WHITE); return; }

  spr.setTextDatum(MC_DATUM);
  spr.setTextColor(rgb(20, 50, 90));
  spr.drawString("TEE TIME", CX, 40, 2);

  String t = hhmm(c, h24);
  spr.setTextColor(rgb(30, 60, 110));
  spr.drawString(t, CX + 2, 92, 6);
  spr.setTextColor(WHITE);
  spr.drawString(t, CX, 90, 6);

  char d[24];
  if (!h24) snprintf(d, sizeof d, "%s  %s %d", c.h < 12 ? "AM" : "PM", dayShort(c.wday), c.mday);
  else snprintf(d, sizeof d, "%s %d %s", dayShort(c.wday), c.mday, monShort(c.mon));
  spr.setTextColor(rgb(20, 50, 90));
  spr.drawString(d, CX, 132, 2);

  // Ball rolls across the fairway each minute and drops in at :59
  const int x0 = 48, xh = 190, yb = 196;
  flag(xh, yb + 2, 38);
  if (c.s < 59) {
    float p = (c.s + c.sf) / 59.0f;
    golfBall(x0 + (xh - 12 - x0) * p, yb - 1, 5, rgb(50, 120, 55));
  } else {
    float r = 5 * (1 - c.sf);
    if (r > 0.8f) golfBall(xh - 12 * (1 - c.sf), yb - 1, r, rgb(50, 120, 55));
  }
}

// ---------------------------------------------------------------- Hockey: Rink
void drawRinkBase() {
  const uint16_t ice = rgb(232, 243, 255), red = rgb(205, 35, 45), blue = rgb(30, 75, 175);
  spr.fillSprite(ice);
  spr.fillRect(CX - 2, 0, 4, SCR, red);
  spr.fillRect(66, 0, 6, SCR, blue);
  spr.fillRect(168, 0, 6, SCR, blue);
  spr.drawArc(CX, CY, 36, 33, 0, 360, blue, ice, true);
  spr.fillSmoothCircle(CX, CY, 4, blue);
  const int dots[4][2] = {{96, 58}, {144, 58}, {96, 182}, {144, 182}};
  for (auto &p : dots) spr.fillSmoothCircle(p[0], p[1], 3, red);
  spr.drawArc(CX, CY, 121, 111, 0, 360, rgb(22, 30, 58), rgb(22, 30, 58), false);  // boards
  spr.drawArc(CX, CY, 111, 108, 0, 360, rgb(245, 200, 40), ice, false);            // kick plate
}

// A hockey stick as a clock hand: taped knob at the centre, curved blade at the tip
static void stick(float ang, float len, float w, uint16_t shaft, uint16_t blade) {
  float rad = ang * DEG_TO_RAD;
  float ux = sinf(rad), uy = -cosf(rad), vx = cosf(rad), vy = sinf(rad);
  float tx = CX + ux * len, ty = CY + uy * len;
  const uint16_t shade = rgb(170, 185, 205);
  spr.drawWideLine(CX + 2, CY + 2, tx + 2, ty + 2, w, shade);              // shadow
  spr.drawWideLine(CX, CY, tx, ty, w, shaft);
  spr.drawWideLine(CX, CY, CX + ux * 9, CY + uy * 9, w + 1.5f, rgb(20, 20, 20));  // knob tape
  // curved blade: three short segments bending towards the toe
  float p0x = tx + ux * 2, p0y = ty + uy * 2;
  float p1x = tx + ux * 4 + vx * 7, p1y = ty + uy * 4 + vy * 7;
  float p2x = tx + ux * 3 + vx * 13, p2y = ty + uy * 3 + vy * 13;
  float p3x = tx + ux * 0 + vx * 17, p3y = ty + uy * 0 + vy * 17;
  spr.drawWideLine(p0x, p0y, p1x, p1y, w + 2, blade);
  spr.drawWideLine(p1x, p1y, p2x, p2y, w + 2, blade);
  spr.drawWideLine(p2x, p2y, p3x, p3y, w + 1, blade);
  spr.drawWideLine(tx - ux * 8, ty - uy * 8, tx - ux * 2, ty - uy * 2, w + 1, WHITE);  // white tape
}

static void puck(float x, float y) {
  spr.fillSmoothCircle(x + 2, y + 2, 8, rgb(170, 185, 205));
  spr.fillSmoothCircle(x, y, 8, rgb(18, 18, 20));
  spr.drawCircle(x, y, 5, rgb(70, 70, 75));
}

static void faceHockeyRink(const ClockTime &c) {
  drawRinkBase();
  const uint16_t navy = rgb(22, 30, 58);
  if (!c.valid) { syncing(rgb(232, 243, 255), navy); return; }

  for (int i = 0; i < 12; i++) {
    float x1, y1, x2, y2;
    polar(104, i * 30, x1, y1);
    polar(i % 3 == 0 ? 90 : 95, i * 30, x2, y2);
    spr.drawWideLine(x1, y1, x2, y2, i % 3 == 0 ? 4 : 2.5f, navy);
  }

  int period = c.h < 12 ? 1 : (c.h < 18 ? 2 : 3);
  char p[12];
  snprintf(p, sizeof p, "PERIOD %d", period);
  spr.setTextDatum(MC_DATUM);
  spr.setTextColor(navy);
  spr.drawString(p, CX, 42, 2);
  char d[16];
  dateText(c, d, sizeof d);
  spr.drawString(d, CX, 200, 2);

  float ha = ((c.h % 12) + c.m / 60.0f) * 30, ma = (c.m + c.s / 60.0f) * 6;
  stick(ha, 50, 5, rgb(120, 78, 40), rgb(25, 25, 25));
  stick(ma, 76, 4, rgb(30, 30, 34), rgb(30, 30, 34));

  float x, y, sa = (c.s + c.sf) * 6;
  for (int k = -1; k <= 1; k++) {                       // speed lines behind the puck
    float x1, y1, x2, y2;
    polar(88 + k * 4, sa - 7, x1, y1);
    polar(88 + k * 4, sa - 14 + (k == 0 ? -2 : 0), x2, y2);
    spr.drawWideLine(x1, y1, x2, y2, 1.5f, rgb(141, 150, 168));
  }
  polar(88, sa, x, y);
  puck(x, y);
  spr.fillSmoothCircle(CX, CY, 6, rgb(205, 35, 45));
}

// ---------------------------------------------------------------- Hockey: Scoreboard
static void faceHockeyBoard(const ClockTime &c, bool h24) {
  const uint16_t bg = TFT_BLACK, led = rgb(255, 70, 40), ghost = rgb(45, 10, 8);
  const uint16_t amber = rgb(255, 175, 40);
  spr.fillSprite(bg);
  spr.drawArc(CX, CY, 119, 112, 0, 360, rgb(40, 12, 10), bg, false);
  if (!c.valid) { syncing(bg, amber); return; }

  arc12(119, 112, 0, (c.s + c.sf) * 6, led, bg);  // seconds sweep round the rim

  spr.setTextDatum(MC_DATUM);
  spr.setTextColor(amber);
  spr.drawString("PERIOD", CX, 50, 2);
  char p[4];
  snprintf(p, sizeof p, "%d", c.h < 12 ? 1 : (c.h < 18 ? 2 : 3));
  spr.drawString(p, CX, 74, 4);

  int h = c.h;
  if (!h24) { h %= 12; if (h == 0) h = 12; }
  char hs[4], ms[4];
  snprintf(hs, sizeof hs, "%02d", h);
  snprintf(ms, sizeof ms, "%02d", c.m);

  spr.setTextDatum(MR_DATUM);
  spr.setTextColor(ghost);
  spr.drawString("88", CX - 9, 128, 7);
  spr.setTextColor(led);
  spr.drawString(hs, CX - 9, 128, 7);
  spr.setTextDatum(ML_DATUM);
  spr.setTextColor(ghost);
  spr.drawString("88", CX + 9, 128, 7);
  spr.setTextColor(led);
  spr.drawString(ms, CX + 9, 128, 7);
  uint16_t colon = (c.s % 2 == 0) ? led : ghost;
  spr.fillRect(CX - 3, 114, 6, 6, colon);
  spr.fillRect(CX - 3, 134, 6, 6, colon);

  spr.setTextDatum(MC_DATUM);
  spr.setTextColor(rgb(200, 200, 200));
  char d[24];
  if (!h24) snprintf(d, sizeof d, "%s  %s %d", c.h < 12 ? "AM" : "PM", dayShort(c.wday), c.mday);
  else snprintf(d, sizeof d, "%s %d %s", dayShort(c.wday), c.mday, monShort(c.mon));
  spr.drawString(d, CX, 178, 2);
}

bool drawFace2(const String &id, const ClockTime &ct, bool h24);  // faces2.cpp

void drawFace(const String &id, const ClockTime &ct, bool h24) {
  if (drawFace2(id, ct, h24)) return;
  if (id == "golf_tee") faceGolfTee(ct, h24);
  else if (id == "hockey_rink") faceHockeyRink(ct);
  else if (id == "hockey_board") faceHockeyBoard(ct, h24);
  else faceGolfGreen(ct);
}
