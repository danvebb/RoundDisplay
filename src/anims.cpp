// Looping animations: puck bouncing round the rink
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

void animStart(const String &id) {
  t0 = lastMs = millis();
  px = CX; py = CY; trailN = 0; hitAt = 0;
  vx = 150; vy = 95;
}

void animFrame(const String &id) { animPuck(); }
