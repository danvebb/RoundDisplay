// A ~30 second guided tour, shown the first time the display starts after setup
// (and whenever it's requested from the app). Built from the real faces,
// animation and status screens, so it costs almost no storage.
#include "app.h"
#include <WiFi.h>

static void caption(const char *title, const char *sub) {
  int h = sub ? 44 : 28, y = 196 - h / 2;
  spr.fillRoundRect(CX - 88, y, 176, h, 14, rgb(8, 12, 22));
  spr.drawRoundRect(CX - 88, y, 176, h, 14, rgb(63, 185, 80));
  spr.setTextDatum(MC_DATUM);
  spr.setTextColor(TFT_WHITE);
  spr.drawString(title, CX, sub ? y + 14 : y + h / 2, 2);
  if (sub) {
    spr.setTextColor(rgb(170, 190, 210));
    spr.drawString(sub, CX, y + 31, 2);
  }
}

// Run a slide for `ms`, redrawing ~20 times a second. Pressing BOOT skips the tour.
static bool slide(uint32_t ms, void (*draw)(void *), void *arg) {
  uint32_t t0 = millis();
  while (millis() - t0 < ms) {
    if (digitalRead(PIN_BOOT_BTN) == LOW) return false;
    draw(arg);
    canvasPush();
    delay(40);
  }
  return true;
}

struct FaceArg { const char *id, *name; bool h24; };
static void drawFaceSlide(void *a) {
  FaceArg *f = (FaceArg *)a;
  drawFace(f->id, getClock(), f->h24);
  caption("10 clock faces", f->name);
}

static void drawWelcome(void *a) {
  uint32_t t = *(uint32_t *)a;
  float p = min(1.0f, (millis() - t) / 2500.0f);
  spr.fillSprite(rgb(11, 16, 32));
  arc12(118, 110, 0, 360 * p, rgb(63, 185, 80), rgb(11, 16, 32));
  spr.setTextDatum(MC_DATUM);
  spr.setTextColor(TFT_WHITE);
  spr.drawString("Hello!", CX, 84, 4);
  spr.setTextColor(rgb(170, 190, 210));
  spr.drawString("I'm your RoundDisplay.", CX, 120, 2);
  spr.drawString("Here's what I can do...", CX, 142, 2);
}

static void drawAnimSlide(void *) {
  animFrame("drive");
  caption("Animations", "golf & hockey");
}

static void drawStatusSlide(void *a) {
  drawStatus("busy", "In a meeting", *(bool *)a ? "until 11:00" : "until 11:00am", getClock(), *(bool *)a);
  spr.setTextDatum(MC_DATUM);
  spr.setTextColor(rgb(255, 200, 80));
  spr.drawString("Work status sign", CX, 30, 2);
}

static void drawGifSlide(void *a) {
  uint32_t t = millis() - *(uint32_t *)a;
  spr.fillSprite(rgb(11, 16, 32));
  // three "GIF" tiles bobbing
  const uint16_t cols[3] = {rgb(255, 120, 40), rgb(63, 185, 80), rgb(88, 166, 255)};
  for (int i = 0; i < 3; i++) {
    int x = 62 + i * 58, y = 74 + (int)(8 * sinf(t * 0.006f + i * 1.3f));
    spr.fillRoundRect(x - 22, y - 22, 44, 44, 9, cols[i]);
    spr.setTextDatum(MC_DATUM);
    spr.setTextColor(TFT_WHITE);
    spr.drawString("GIF", x, y, 2);
  }
  spr.setTextColor(TFT_WHITE);
  spr.drawString("Your GIFs", CX, 126, 4);
  spr.setTextColor(rgb(170, 190, 210));
  spr.drawString("Upload from your phone", CX, 154, 2);
  spr.drawString("or search GIPHY memes", CX, 172, 2);
}

void runTour() {
  gifStop();
  if (!canvasBegin()) return;
  stateLock(); bool h24 = g.h24; stateUnlock();

  uint32_t t0 = millis();
  bool go = slide(3200, drawWelcome, &t0);
  const FaceArg faces[] = {{"golf_green", "The Green", h24}, {"golf_ball", "Golf Ball", h24},
                           {"hockey_rink", "Centre Ice", h24}, {"hockey_faceoff", "Faceoff", h24},
                           {"morph", "Morph", h24}};
  for (auto &f : faces) if (go) go = slide(1900, drawFaceSlide, (void *)&f);
  if (go) { animStart("drive"); go = slide(3600, drawAnimSlide, nullptr); }
  if (go) go = slide(2800, drawStatusSlide, &h24);
  if (go) { t0 = millis(); go = slide(3000, drawGifSlide, &t0); }

  // Finish with how to open the app
  if (wifiOnline()) {
    String url = "http://" + WiFi.localIP().toString();
    drawQrScreen(url.c_str(), "Control me here", "Scan to open the app", url.c_str());
  } else {
    drawQrScreen("WIFI:T:WPA;S:" OFFLINE_AP ";P:" OFFLINE_PASS ";;", "Control me here",
                 "Scan to join " OFFLINE_AP, "then open 192.168.4.1");
  }
  while (digitalRead(PIN_BOOT_BTN) == LOW) delay(10);  // don't treat the skip press as a new press
  uint32_t t = millis();
  while (millis() - t < 12000 && digitalRead(PIN_BOOT_BTN) == HIGH) delay(20);
  while (digitalRead(PIN_BOOT_BTN) == LOW) delay(10);

  stateLock(); g.toured = true; stateUnlock();
  gSaveDirty = true;
  gModeDirty = true;
}
