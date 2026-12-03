// Work presence screen: Available / Busy / Do not disturb / Away
#include "app.h"

static void wrap2(const String &msg, String &l1, String &l2, size_t maxChars) {
  l1 = msg; l2 = "";
  if (msg.length() <= maxChars) return;
  int cut = msg.lastIndexOf(' ', maxChars);
  if (cut <= 0) cut = maxChars;
  l1 = msg.substring(0, cut);
  l2 = msg.substring(cut);
  l2.trim();
  if (l2.length() > maxChars) l2 = l2.substring(0, maxChars - 3) + "...";
}

void drawStatus(const String &st, const String &msg, const String &until, const ClockTime &ct, bool h24) {
  uint16_t col;
  const char *label;
  if (st == "busy") { col = rgb(220, 45, 45); label = "Busy"; }
  else if (st == "dnd") { col = rgb(220, 45, 45); label = "Do not disturb"; }
  else if (st == "away") { col = rgb(245, 170, 30); label = "Away"; }
  else { col = rgb(40, 190, 90); label = "Available"; }

  const uint16_t bg = TFT_BLACK;
  spr.fillSprite(bg);

  // Ring gently "breathes" so it's noticeable from across the room
  float pulse = 0.5f + 0.5f * sinf(millis() * 0.003f);
  uint16_t ring = (st == "available") ? col : mix(col, mix(col, bg, 0.55f), pulse);
  spr.drawArc(CX, CY, 119, 107, 0, 360, ring, bg, true);

  const int iy = 84;
  spr.fillSmoothCircle(CX, iy, 36, col, bg);
  if (st == "dnd") {
    spr.fillSmoothRoundRect(CX - 21, iy - 5, 42, 11, 5, TFT_WHITE, col);
  } else if (st == "away") {
    spr.drawWideLine(CX, iy, CX, iy - 21, 6, TFT_WHITE, col);
    spr.drawWideLine(CX, iy, CX + 15, iy + 9, 6, TFT_WHITE, col);
  } else if (st == "available") {
    spr.drawWideLine(CX - 16, iy + 1, CX - 5, iy + 12, 7, TFT_WHITE, col);
    spr.drawWideLine(CX - 5, iy + 12, CX + 17, iy - 12, 7, TFT_WHITE, col);
  }

  spr.setTextDatum(MC_DATUM);
  spr.setTextColor(TFT_WHITE);
  spr.drawString(label, CX, 144, 4);

  if (msg.length()) {
    String l1, l2;
    wrap2(msg, l1, l2, 20);
    spr.setTextColor(rgb(190, 200, 215));
    spr.drawString(l1, CX, l2.length() ? 170 : 176, 2);
    if (l2.length()) spr.drawString(l2, CX, 188, 2);
  }

  if (ct.valid) {
    spr.setTextColor(rgb(120, 130, 145));
    String t = hhmm(ct, h24);
    if (until.length()) t += "  -  " + until;
    spr.drawString(t, CX, 208, 2);
  }
}
