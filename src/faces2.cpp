// More clock faces: Golf Ball, Leaderboard, Faceoff, Goal Net, Minimal
#include "app.h"

void drawRinkBase();  // faces.cpp

static void dateStr(const ClockTime &c, char *out, size_t n) {
  snprintf(out, n, "%s %d %s", dayShort(c.wday), c.mday, monShort(c.mon));
}

static bool waitTime(const ClockTime &c, uint16_t bg, uint16_t fg) {
  if (c.valid) return false;
  spr.fillSprite(bg);
  spr.setTextDatum(MC_DATUM);
  spr.setTextColor(fg);
  spr.drawString(wifiOnline() ? "Syncing time..." : "Open the app to set the time", CX, CY, 2);
  return true;
}

// ---------------------------------------------------------------- Golf Ball
// A golf club as a clock hand: shaft from the centre, club head at the tip
static void clubHand(float ang, float len, bool driver, uint16_t ink) {
  float rad = ang * DEG_TO_RAD;
  float ux = sinf(rad), uy = -cosf(rad);   // along the hand
  float vx = cosf(rad), vy = sinf(rad);    // sideways (clockwise side)
  float tx = CX + ux * len, ty = CY + uy * len;
  spr.drawWideLine(CX + 2, CY + 2, tx + 2, ty + 2, driver ? 3.5f : 3, rgb(160, 162, 160));  // shadow
  spr.drawWideLine(CX, CY, tx, ty, driver ? 3.5f : 3, ink);
  spr.drawWideLine(CX + ux * 4, CY + uy * 4, CX + ux * 14, CY + uy * 14, driver ? 6 : 5, rgb(40, 40, 40));  // grip
  if (driver) {
    // big rounded wood head
    spr.fillSmoothCircle(tx + vx * 6 + ux * 2, ty + vy * 6 + uy * 2, 8, ink);
    spr.fillSmoothCircle(tx + vx * 12 + ux * 1, ty + vy * 12 + uy * 1, 6, ink);
    spr.drawWideLine(tx - ux * 3 + vx * 2, ty - uy * 3 + vy * 2, tx - ux * 3 + vx * 14, ty - uy * 3 + vy * 14, 1.5f, rgb(200, 204, 210));  // face
  } else {
    // flat steel iron blade with grooves
    float ax = tx + ux * 4, ay = ty + uy * 4, bx2 = tx + ux * 5 + vx * 15, by2 = ty + uy * 5 + vy * 15;
    float cx2 = tx - ux * 5 + vx * 16, cy2 = ty - uy * 5 + vy * 16, dx = tx - ux * 5, dy = ty - uy * 5;
    uint16_t steel = rgb(184, 188, 196);
    spr.fillTriangle(ax, ay, bx2, by2, cx2, cy2, steel);
    spr.fillTriangle(ax, ay, cx2, cy2, dx, dy, steel);
    for (int k = -2; k <= 2; k += 2)
      spr.drawLine(tx + ux * k + vx * 3, ty + uy * k + vy * 3, tx + ux * k + vx * 13, ty + uy * k + vy * 13, rgb(125, 130, 140));
    spr.drawLine(ax, ay, bx2, by2, ink);
  }
}

// The whole face is a close-up golf ball, lit from the top left
static void faceGolfBall(const ClockTime &c) {
  const uint16_t light = rgb(250, 250, 246), dark = rgb(196, 198, 196);
  for (int r = 120; r > 0; r -= 8) {  // cheap sphere shading
    float t = r / 120.0f;
    spr.fillCircle(CX - 26 * (1 - t), CY - 30 * (1 - t), r, mix(light, dark, t * t));
  }
  // Dimples on a hexagonal grid, shaded with the surface
  for (int row = -9; row <= 9; row++) {
    float y = CY + row * 12.5f;
    float off = (row & 1) ? 7.0f : 0.0f;
    for (int col = -9; col <= 9; col++) {
      float x = CX + col * 14.0f + off;
      float dx = x - CX, dy = y - CY, d = sqrtf(dx * dx + dy * dy);
      if (d > 112) continue;
      float lit = 1 - d / 120.0f;
      uint16_t base = mix(dark, light, lit);
      spr.fillCircle(x, y, 4, mix(base, rgb(150, 152, 150), 0.35f));
      spr.drawPixel(x + 1, y + 1, base);  // tiny rim highlight
    }
  }
  if (waitTime(c, light, rgb(40, 40, 40))) return;

  // A clean "label" patch for the date, like a printed logo
  char d[16];
  dateStr(c, d, sizeof d);
  spr.fillRoundRect(CX - 44, 152, 88, 20, 10, light);
  spr.setTextDatum(MC_DATUM);
  spr.setTextColor(rgb(20, 60, 140));
  spr.drawString(d, CX, 162, 2);

  const uint16_t ink = rgb(31, 42, 68), wood = rgb(217, 167, 74);
  float ha = ((c.h % 12) + c.m / 60.0f) * 30, ma = (c.m + c.s / 60.0f) * 6, sa = (c.s + c.sf) * 6;
  clubHand(ha, 50, true, ink);    // hour: driver
  clubHand(ma, 80, false, ink);   // minute: iron
  // seconds: a tee with the ball sitting on it
  float x, y, bx, by;
  polar(86, sa, x, y);
  polar(14, sa + 180, bx, by);
  spr.drawWideLine(bx, by, x, y, 2, wood);
  polar(92, sa, x, y);
  spr.fillSmoothCircle(x + 1, y + 1, 5, rgb(170, 172, 170));
  spr.fillSmoothCircle(x, y, 5, TFT_WHITE);
  spr.drawCircle(x, y, 5, rgb(150, 150, 150));
  spr.fillSmoothCircle(CX, CY, 5, wood);
}

// ---------------------------------------------------------------- Leaderboard
// Hand-operated tournament leaderboard: hours, minutes, seconds as score rows
static void faceLeaderboard(const ClockTime &c, bool h24) {
  const uint16_t green = rgb(0, 88, 48), board = rgb(250, 250, 244), lineCol = rgb(205, 210, 200);
  const uint16_t red = rgb(200, 30, 40), ink = rgb(0, 70, 40);
  spr.fillSprite(green);
  if (waitTime(c, green, TFT_WHITE)) return;

  spr.fillRoundRect(42, 48, 156, 138, 8, board);
  spr.fillRoundRect(42, 48, 156, 26, 8, ink);
  spr.fillRect(42, 66, 156, 8, ink);
  spr.setTextDatum(MC_DATUM);
  spr.setTextColor(TFT_WHITE);
  spr.drawString("LEADERS", CX, 61, 2);

  int h = c.h;
  if (!h24) { h %= 12; if (h == 0) h = 12; }
  const char *labels[3] = {"HOUR", "MIN", "SEC"};
  int vals[3] = {h, c.m, c.s};
  for (int i = 0; i < 3; i++) {
    int y = 92 + i * 34;
    if (i) spr.drawFastHLine(50, y - 17, 140, lineCol);
    spr.setTextDatum(ML_DATUM);
    spr.setTextColor(ink);
    spr.drawString(labels[i], 54, y, 2);
    // number "tiles", like the hand-placed cards on a real board
    char b[4];
    snprintf(b, sizeof b, "%02d", vals[i]);
    for (int k = 0; k < 2; k++) {
      int tx = 138 + k * 26;
      spr.fillRect(tx, y - 13, 22, 26, TFT_WHITE);
      spr.drawRect(tx, y - 13, 22, 26, lineCol);
      char ch[2] = {b[k], 0};
      spr.setTextDatum(MC_DATUM);
      spr.setTextColor(i == 2 ? red : ink);
      spr.drawString(ch, tx + 11, y + 1, 4);
    }
  }
  char d[24];
  if (!h24) snprintf(d, sizeof d, "%s  %s %d", c.h < 12 ? "AM" : "PM", dayShort(c.wday), c.mday);
  else dateStr(c, d, sizeof d);
  spr.setTextDatum(MC_DATUM);
  spr.setTextColor(rgb(255, 220, 90));
  spr.drawString(d, CX, 204, 2);
}

// ---------------------------------------------------------------- Faceoff
// Faceoff circle: an hour puck and a minute puck orbit the faceoff spot
static void orbitPuck(float ang, float r, float size, const char *label) {
  float x, y;
  polar(r, ang, x, y);
  spr.fillSmoothCircle(x + 2, y + 2, size, rgb(170, 185, 205));
  spr.fillSmoothCircle(x, y, size, rgb(18, 18, 20));
  spr.drawCircle(x, y, size - 3, rgb(70, 70, 75));
  spr.setTextDatum(MC_DATUM);
  spr.setTextColor(TFT_WHITE);
  spr.drawString(label, x, y + 1, 1);
}

static void faceFaceoff(const ClockTime &c) {
  const uint16_t ice = rgb(232, 243, 255), red = rgb(205, 35, 45), navy = rgb(22, 30, 58);
  spr.fillSprite(ice);
  spr.drawArc(CX, CY, 104, 100, 0, 360, red, ice, true);                // faceoff circle
  for (int s = -1; s <= 1; s += 2) {                                     // hash marks
    spr.fillRect(CX + s * 104 - (s > 0 ? 0 : 10), CY - 14, 10, 3, red);
    spr.fillRect(CX + s * 104 - (s > 0 ? 0 : 10), CY + 11, 10, 3, red);
  }
  for (int i = 0; i < 4; i++) {                                          // L-marks near the spot
    int sx = (i & 1) ? 1 : -1, sy = (i & 2) ? 1 : -1;
    spr.fillRect(CX + sx * 14 - (sx < 0 ? 12 : 0), CY + sy * 8, 12, 2, red);
    spr.fillRect(CX + sx * 14 - (sx < 0 ? 0 : 0), CY + sy * 8 - (sy < 0 ? 10 : 0), 2, 12, red);
  }
  spr.fillSmoothCircle(CX, CY, 9, red);
  spr.drawArc(CX, CY, 121, 112, 0, 360, rgb(22, 30, 58), rgb(22, 30, 58), false);
  if (waitTime(c, ice, navy)) return;

  for (int i = 0; i < 12; i++) {
    float x1, y1, x2, y2;
    polar(111, i * 30, x1, y1);
    polar(i % 3 == 0 ? 105 : 108, i * 30, x2, y2);
    spr.drawWideLine(x1, y1, x2, y2, i % 3 == 0 ? 3 : 2, navy);
  }
  char d[16];
  snprintf(d, sizeof d, "%s %d", dayShort(c.wday), c.mday);
  spr.setTextDatum(MC_DATUM);
  spr.setTextColor(navy);
  spr.drawString(d, CX, 45, 2);

  float sx, sy;
  polar(102, (c.s + c.sf) * 6, sx, sy);
  spr.fillSmoothCircle(sx, sy, 4, navy);                                 // seconds skate round the circle
  orbitPuck(((c.h % 12) + c.m / 60.0f) * 30, 50, 10, "H");
  orbitPuck((c.m + c.s / 60.0f) * 6, 80, 12, "M");
}

// ---------------------------------------------------------------- Goal Net
static void faceGoalNet(const ClockTime &c, bool h24) {
  const uint16_t bg = rgb(14, 20, 34), mesh = rgb(70, 82, 104), red = rgb(220, 35, 45);
  spr.fillSprite(bg);
  spr.fillRect(0, 168, SCR, 72, rgb(225, 236, 248));                     // ice in front of the net
  spr.fillRect(0, 168, SCR, 3, red);                                     // goal line
  // Net mesh behind the posts
  const int L = 44, R = 196, T = 62, B = 168;
  for (int x = L - 120; x < R; x += 12) spr.drawLine(x, B, x + (B - T), T, mesh);
  for (int x = L; x < R + 120; x += 12) spr.drawLine(x, B, x - (B - T), T, mesh);
  spr.fillRect(0, 0, L, B, bg);
  spr.fillRect(R + 1, 0, SCR - R, B, bg);
  spr.fillRect(0, 0, SCR, T, bg);
  spr.drawWideLine(L, B, L, T, 6, red);                                  // posts + crossbar
  spr.drawWideLine(R, B, R, T, 6, red);
  spr.drawWideLine(L, T, R, T, 6, red);
  if (waitTime(c, bg, TFT_WHITE)) return;

  String t = hhmm(c, h24);
  spr.setTextDatum(MC_DATUM);
  spr.setTextColor(TFT_BLACK);
  for (int ox = -2; ox <= 2; ox += 2)
    for (int oy = -2; oy <= 2; oy += 2) spr.drawString(t, CX + ox, 116 + oy, 6);
  spr.setTextColor(TFT_WHITE);
  spr.drawString(t, CX, 116, 6);

  char d[24];
  if (!h24) snprintf(d, sizeof d, "%s  %s %d", c.h < 12 ? "AM" : "PM", dayShort(c.wday), c.mday);
  else dateStr(c, d, sizeof d);
  spr.setTextColor(rgb(22, 30, 58));
  spr.drawString(d, CX, 196, 2);
  // seconds: a puck sliding along the goal line
  float px = 40 + (c.s + c.sf) / 60.0f * 160;
  spr.fillSmoothCircle(px, 180, 6, rgb(18, 18, 20));
}

// ---------------------------------------------------------------- Minimal
static void faceMinimal(const ClockTime &c) {
  const uint16_t bg = TFT_BLACK, accent = rgb(255, 120, 40);
  spr.fillSprite(bg);
  if (waitTime(c, bg, TFT_WHITE)) return;
  for (int i = 0; i < 60; i++) {
    float x1, y1, x2, y2;
    bool hr = i % 5 == 0;
    polar(116, i * 6, x1, y1);
    polar(hr ? 102 : 110, i * 6, x2, y2);
    spr.drawWideLine(x1, y1, x2, y2, hr ? 3 : 1.5f, hr ? TFT_WHITE : rgb(90, 90, 95));
  }
  char d[16];
  snprintf(d, sizeof d, "%s %d", dayShort(c.wday), c.mday);
  spr.setTextDatum(MC_DATUM);
  spr.setTextColor(rgb(150, 150, 155));
  spr.drawString(d, CX, CY + 42, 2);

  float ha = ((c.h % 12) + c.m / 60.0f) * 30, ma = (c.m + c.s / 60.0f) * 6, sa = (c.s + c.sf) * 6;
  // comet tail behind the seconds hand, fading over the last 40 degrees
  for (int k = 0; k < 8; k++) {
    float a1 = sa - 40 + k * 5, a2 = a1 + 5;
    arc12(100, 95, a1, a2, mix(bg, accent, (k + 1) / 9.0f), bg);
  }
  // hollow "skeleton" hands
  auto hollow = [&](float ang, float len, float w) {
    float x, y, ix, iy, ox, oy;
    polar(len, ang, x, y);
    spr.drawWideLine(CX, CY, x, y, w, TFT_WHITE);
    polar(12, ang, ix, iy);
    polar(len - 3, ang, ox, oy);
    spr.drawWideLine(ix, iy, ox, oy, w - 4, bg);
  };
  hollow(ha, 58, 10);
  hollow(ma, 92, 8);
  float x, y, bx, by;
  polar(100, sa, x, y);
  polar(20, sa + 180, bx, by);
  spr.drawWideLine(bx, by, x, y, 2, accent);
  spr.fillSmoothCircle(CX, CY, 6, accent);
  spr.fillSmoothCircle(CX, CY, 2, bg);
}

// ---------------------------------------------------------------- Morph
// Hour = an arc riding round the edge; minutes = big digits that melt into the
// next number during the last second; small seconds hand in a sub-dial
static const uint8_t SEG[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};  // gfedcba

static void morphDigit(int cx, int cy, int from, int to, float t, uint16_t on, uint16_t ghost) {
  const float hw = 19, hh = 36, inset = 6, w = 9;
  const float seg[7][4] = {{-hw, -hh, hw, -hh}, {hw, -hh, hw, 0}, {hw, 0, hw, hh}, {-hw, hh, hw, hh},
                           {-hw, 0, -hw, hh}, {-hw, -hh, -hw, 0}, {-hw, 0, hw, 0}};
  for (int i = 0; i < 7; i++) {
    float x1 = seg[i][0], y1 = seg[i][1], x2 = seg[i][2], y2 = seg[i][3];
    float dx = x2 - x1, dy = y2 - y1, len = sqrtf(dx * dx + dy * dy);
    float ux = dx / len, uy = dy / len;
    x1 += ux * inset; y1 += uy * inset; x2 -= ux * inset; y2 -= uy * inset;
    spr.drawWideLine(cx + x1, cy + y1, cx + x2, cy + y2, w, ghost);
    bool a = SEG[from] >> i & 1, b = SEG[to] >> i & 1;
    float amount = a && b ? 1 : a ? 1 - t : b ? t : 0;   // grow in / shrink away from the middle
    if (amount <= 0.02f) continue;
    float mx = (x1 + x2) / 2, my = (y1 + y2) / 2, hl = (len - 2 * inset) / 2 * amount;
    spr.drawWideLine(cx + mx - ux * hl, cy + my - uy * hl, cx + mx + ux * hl, cy + my + uy * hl, w,
                     a && b ? on : mix(ghost, on, 0.35f + 0.65f * amount));
  }
}

static void faceMorph(const ClockTime &c, bool h24) {
  const uint16_t bg = rgb(11, 16, 32), track = rgb(31, 42, 68), accent = rgb(255, 120, 40);
  const uint16_t ghost = rgb(24, 31, 52), dim = rgb(120, 132, 150);
  spr.fillSprite(bg);
  spr.drawArc(CX, CY, 117, 108, 0, 360, track, bg, false);
  if (waitTime(c, bg, TFT_WHITE)) return;
  for (int i = 0; i < 12; i++) {
    float x, y;
    polar(112, i * 30, x, y);
    spr.fillSmoothCircle(x, y, i % 3 ? 1.5f : 2.5f, dim);
  }
  // Hour: a glowing arc on the rim
  float ha = ((c.h % 12) + c.m / 60.0f + c.s / 3600.0f) * 30;
  arc12(118, 107, ha - 14, ha + 14, accent, bg);
  int hr = c.h;
  if (!h24) { hr %= 12; if (hr == 0) hr = 12; }
  float hx, hy;
  polar(94, ha, hx, hy);
  char hb[4];
  snprintf(hb, sizeof hb, "%d", hr);
  spr.setTextDatum(MC_DATUM);
  spr.setTextColor(accent);
  spr.drawString(hb, hx, hy, 2);

  // Minutes: morph into the next value during the last second of the minute
  int m = c.m, next = (c.m + 1) % 60;
  float t = 0;
  if (c.s == 59) { float u = c.sf; t = u * u * (3 - 2 * u); }
  morphDigit(CX - 25, CY - 14, m / 10, next / 10, (m / 10 == next / 10) ? 0 : t, TFT_WHITE, ghost);
  morphDigit(CX + 25, CY - 14, m % 10, next % 10, t, TFT_WHITE, ghost);

  // Small seconds hand below the digits (no dial around it)
  const int sx = CX, sy = CY + 62;
  float x, y, tx, ty, sa = (c.s + c.sf) * 6;
  polar(17, sa, x, y, sx, sy);
  polar(5, sa + 180, tx, ty, sx, sy);
  spr.drawWideLine(tx, ty, x, y, 2, accent);
  spr.fillSmoothCircle(sx, sy, 2.5f, accent);

  char d[16];
  snprintf(d, sizeof d, "%s %d", dayShort(c.wday), c.mday);
  spr.setTextColor(dim);
  spr.drawString(d, CX, 44, 2);
}

bool drawFace2(const String &id, const ClockTime &ct, bool h24) {
  if (id == "morph") { faceMorph(ct, h24); return true; }
  if (id == "golf_ball") faceGolfBall(ct);
  else if (id == "golf_leaders") faceLeaderboard(ct, h24);
  else if (id == "hockey_faceoff") faceFaceoff(ct);
  else if (id == "hockey_net") faceGoalNet(ct, h24);
  else if (id == "minimal") faceMinimal(ct);
  else return false;
  return true;
}
