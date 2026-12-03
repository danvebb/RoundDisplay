// Looping animations: puck (hockey), drive (golf), fresh ice (hockey)
#include "app.h"

void drawRinkBase();  // faces.cpp

static uint32_t t0 = 0, lastMs = 0;

// ---------------------------------------------------------------- Puck
static float px = CX, py = CY, vx = 150, vy = 95;
static float trail[10][2];
static int trailN = 0;
static float hitAng = 0;
static uint32_t hitAt = 0;

static void animPuck() {
  uint32_t now = millis();
  float dt = (now - lastMs) / 1000.0f;
  if (dt > 0.1f) dt = 0.1f;
  lastMs = now;

  px += vx * dt; py += vy * dt;
  float dx = px - CX, dy = py - CY, d = sqrtf(dx * dx + dy * dy);
  const float R = 98;
  if (d > R) {
    float nx = dx / d, ny = dy / d;
    float dot = vx * nx + vy * ny;
    vx -= 2 * dot * nx; vy -= 2 * dot * ny;
    // a little randomness so it never settles into a loop
    float a = (random(-12, 13)) * DEG_TO_RAD, c = cosf(a), s = sinf(a);
    float nvx = vx * c - vy * s, nvy = vx * s + vy * c;
    vx = nvx; vy = nvy;
    float sp = sqrtf(vx * vx + vy * vy), want = random(140, 230);
    vx *= want / sp; vy *= want / sp;
    px = CX + nx * R; py = CY + ny * R;
    hitAng = atan2f(nx, -ny) * RAD_TO_DEG;
    hitAt = now;
  }

  for (int i = 9; i > 0; i--) { trail[i][0] = trail[i - 1][0]; trail[i][1] = trail[i - 1][1]; }
  trail[0][0] = px; trail[0][1] = py;
  if (trailN < 10) trailN++;

  drawRinkBase();
  const uint16_t ice = rgb(232, 243, 255);
  float flash = 1 - (now - hitAt) / 350.0f;
  if (flash > 0) arc12(111, 106, hitAng - 18, hitAng + 18, mix(ice, rgb(255, 200, 30), flash), ice);

  for (int i = trailN - 1; i >= 1; i--) {
    float t = 1 - i / 10.0f;
    spr.fillSmoothCircle(trail[i][0], trail[i][1], 7 * t, mix(ice, rgb(120, 130, 150), t * 0.6f));
  }
  spr.fillSmoothCircle(px + 2, py + 2, 8, rgb(170, 185, 205));
  spr.fillSmoothCircle(px, py, 8, rgb(18, 18, 20));
  spr.drawCircle(px, py, 5, rgb(70, 70, 75));
}

// ---------------------------------------------------------------- Drive
// A tee shot: the ball flies down the fairway towards the flag and lands
static void animDrive() {
  const uint32_t period = 3600;
  uint32_t el = millis() - t0, t = el % period, cyc = el / period;
  spr.fillRectVGradient(0, 0, SCR, 140, rgb(70, 140, 220), rgb(180, 220, 250));
  for (int i = 0; i < 9; i++) spr.fillEllipse(i * 30 + 5, 140, 22, 12 + (i * 7) % 9, rgb(40, 95, 55));  // tree line
  spr.fillRect(0, 140, SCR, 100, rgb(78, 160, 78));
  for (int k = 0; k < 6; k++) {                                         // mowing stripes, in perspective
    int y = 140 + k * k * 3 + k * 4;
    spr.fillRect(0, y, SCR, 2 + k, rgb(88, 176, 88));
  }
  const float hx = 186, hy = 150;
  spr.fillEllipse(hx, hy + 1, 4, 1, rgb(20, 30, 20));
  spr.drawLine(hx, hy, hx, hy - 16, TFT_WHITE);
  spr.fillTriangle(hx + 1, hy - 16, hx + 1, hy - 11, hx + 8, hy - 13, rgb(225, 40, 45));
  spr.fillRect(40, 202, 2, 8, rgb(240, 220, 150));                       // tee peg

  auto pos = [](float u, float &x, float &y, float &r) {
    x = 41 + (180 - 41) * u;
    y = 200 + (151 - 200) * u - 120 * sinf(u * PI);
    r = 6 - 3.8f * u;
  };
  float x, y, r;
  if (t < 2400) {
    float u = t / 2400.0f;
    for (int k = 8; k >= 1; k--) {                                       // trail
      float uu = u - k * 0.025f;
      if (uu < 0) continue;
      float tx, ty, tr;
      pos(uu, tx, ty, tr);
      spr.fillCircle(tx, ty, max(1.0f, tr * 0.5f), mix(TFT_WHITE, rgb(150, 200, 240), k / 9.0f));
    }
    pos(u, x, y, r);
  } else {
    pos(1, x, y, r);
    float roll = min(1.0f, (t - 2400) / 500.0f);
    x += 5 * (1 - (1 - roll) * (1 - roll));
    char yd[12];
    snprintf(yd, sizeof yd, "%d yds", 248 + (int)((cyc * 37) % 60));
    spr.setTextDatum(MC_DATUM);
    spr.setTextColor(TFT_WHITE);
    spr.drawString(yd, CX, 52, 4);
  }
  spr.fillSmoothCircle(x, y, r, TFT_WHITE);
}

// ---------------------------------------------------------------- Fresh ice
// An ice resurfacer drives up and down the rink, leaving clean glossy ice behind
static void animIce() {
  const uint32_t period = 9000;
  uint32_t t = (millis() - t0) % period;
  const int lanes = 5, top = 22, laneH = 40;
  float p = min(1.0f, t / 8000.0f);
  int lane = min(lanes - 1, (int)(p * lanes));
  float f = p * lanes - lane;
  if (p >= 1) { lane = lanes; f = 0; }

  const uint16_t scuffed = rgb(198, 210, 224), clean = rgb(236, 246, 255);
  spr.fillSprite(scuffed);
  uint32_t seed = 12345;                                                 // the same scratches every frame
  auto rnd = [&](int n) { seed = seed * 1103515245u + 12345u; return (int)((seed >> 8) % n); };
  for (int i = 0; i < 70; i++) {
    int x = rnd(240), y = rnd(240), l = 10 + rnd(30), dy = rnd(9) - 4;
    spr.drawLine(x, y, x + l, y + dy, rgb(170, 184, 200));
  }
  for (int k = 0; k < lane; k++) spr.fillRect(0, top + k * laneH, SCR, laneH, clean);
  bool ltr = (lane % 2 == 0);
  float mx = ltr ? -30 + f * 300 : 270 - f * 300;
  if (lane < lanes) {
    int cy = top + lane * laneH;
    if (ltr) spr.fillRect(0, cy, max(0, (int)mx), laneH, clean);
    else spr.fillRect((int)mx, cy, SCR, laneH, clean);
  }
  // rink markings show through the ice
  spr.fillRect(CX - 2, 0, 4, SCR, rgb(205, 35, 45));
  spr.fillRect(66, 0, 5, SCR, rgb(30, 75, 175));
  spr.fillRect(169, 0, 5, SCR, rgb(30, 75, 175));
  spr.drawArc(CX, CY, 121, 112, 0, 360, rgb(22, 30, 58), rgb(22, 30, 58), false);

  if (lane < lanes) {                                                    // the machine
    int cy = top + lane * laneH + laneH / 2, dir = ltr ? 1 : -1;
    int x = (int)mx;
    spr.fillRoundRect(x - 24, cy - 12, 48, 24, 5, rgb(245, 245, 245));
    spr.fillRect(x - 24, cy + 2, 48, 5, rgb(30, 75, 175));
    spr.fillRoundRect(x - dir * 6 - 8, cy - 20, 16, 12, 3, rgb(30, 40, 70));   // cab
    spr.fillRect(x - dir * 28 - 2, cy - 14, 4, 28, rgb(120, 125, 135));        // conditioner at the back
    spr.fillCircle(x - 14, cy + 13, 4, TFT_BLACK);
    spr.fillCircle(x + 14, cy + 13, 4, TFT_BLACK);
  } else {                                                               // finished: a little shine
    float s = (t - 8000) / 1000.0f;
    int sx = 40 + (int)(s * 160);
    spr.drawLine(sx, 60, sx + 20, 40, TFT_WHITE);
    spr.drawLine(sx + 10, 200, sx + 30, 180, TFT_WHITE);
  }
}

void animStart(const String &id) {
  t0 = lastMs = millis();
  px = CX; py = CY; trailN = 0; hitAt = 0;
  vx = 150; vy = 95;
}

void animFrame(const String &id) {
  if (id == "drive") animDrive();
  else if (id == "icefresh") animIce();
  else animPuck();
}
