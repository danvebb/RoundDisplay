// RoundDisplay — golf & ice hockey clocks, animations, GIFs and work status
// ESP32-C3 Super Mini + GC9A01 1.28" 240x240 round display
#include "app.h"
#include <WiFi.h>
#include <ESPmDNS.h>
#include <LittleFS.h>
#include <time.h>
#include "rdqr.h"

// Local copies of what's on screen, so drawing never holds the state lock
static Mode   curMode = MODE_CLOCK;
static String curFace, curAnim, curStatus, curMsg, curUntil;
static bool   curH24 = true;
static uint32_t nextDraw = 0, saveAt = 0;

static void enterMode() {
  stateLock();
  Mode m = g.mode;
  curFace = g.face; curAnim = g.anim; curStatus = g.status; curMsg = g.statusMsg; curH24 = g.h24;
  String gifName = g.gif;
  uint16_t shuf = g.shuffleSec;
  gModeDirty = false;
  cycleOverride(m, curFace, curAnim, gifName);  // the cycle playlist decides, when it's on
  stateUnlock();
  curUntil = (m == MODE_STATUS) ? schedUntilText(curH24) : String();

  if (curMode == MODE_GIF) gifStop();  // also when the cycle moves to a different GIF
  curMode = m;

  if (m == MODE_GIF) {
    canvasEnd();  // GIF decoding needs the RAM the frame buffer uses
    gifStart(gifName, shuf);
  } else {
    if (!canvasBegin()) {
      // RAM briefly busy (e.g. a download finishing): try again shortly
      drawMessage("One moment...");
      delay(300);
      gModeDirty = true;
      return;
    }
    if (m == MODE_ANIM) animStart(curAnim);
  }
  nextDraw = millis();
}

static void applyHousekeeping() {
  if (gRotDirty) {
    stateLock(); uint8_t r = g.rotation; gRotDirty = false; stateUnlock();
    tft.setRotation(r);
    tft.fillScreen(TFT_BLACK);
  }
  if (gTzDirty) {
    stateLock(); String tz = g.tz; gTzDirty = false; stateUnlock();
    configTzTime(tz.c_str(), "pool.ntp.org", "time.google.com");
  }

  stateLock();
  String del = gPendingDelete;
  gPendingDelete = "";
  stateUnlock();
  if (del.length()) {
    bool wasPlaying = gifIsPlaying(del);
    if (wasPlaying) gifStop();
    LittleFS.remove(String(GIF_DIR) + "/" + del);
    stateLock();
    if (g.gif == del) { g.gif = ""; gSaveDirty = true; }
    stateUnlock();
    if (wasPlaying) gModeDirty = true;
  }

  if (gSaveDirty) {  // debounce flash writes
    if (saveAt == 0) saveAt = millis() + 2000;
    else if ((int32_t)(millis() - saveAt) >= 0) { gSaveDirty = false; saveAt = 0; stateSave(); }
  }

  if (gTourReq) { gTourReq = false; runTour(); }
  if (gWifiResetReq) {
    drawMessage("Wi-Fi reset", "Restarting into setup...");
    stateSave();  // keep any settings changed just before (e.g. "prepare as a gift")
    delay(800);
    wifiReset();
    ESP.restart();
  }
}

// BOOT button: hold for 5 s while running to forget Wi-Fi.
// (It can't be used at power-on: holding BOOT then puts the chip into programming mode.)
// QR code + text screen, drawn straight to the display
void drawQrScreen(const char *qrText, const char *l1, const char *l2, const char *l3) {
  static uint8_t qr[rdqr_BUFFER_LEN_FOR_VERSION(8)], tmp[rdqr_BUFFER_LEN_FOR_VERSION(8)];
  tft.fillScreen(TFT_BLACK);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString(l1, CX, 36, 4);
  if (rdqr_encodeText(qrText, tmp, qr, rdqr_Ecc_LOW, 1, 8, rdqr_Mask_AUTO, true)) {
    int n = rdqr_getSize(qr);
    int scale = max(1, min(4, 104 / (n + 2)));
    int side = (n + 2) * scale, x0 = CX - side / 2, y0 = 112 - side / 2;
    tft.fillRect(x0, y0, side, side, TFT_WHITE);
    for (int y = 0; y < n; y++)
      for (int x = 0; x < n; x++)
        if (rdqr_getModule(qr, x, y)) tft.fillRect(x0 + (x + 1) * scale, y0 + (y + 1) * scale, scale, scale, TFT_BLACK);
  }
  tft.setTextColor(rgb(170, 190, 210), TFT_BLACK);
  if (l2) tft.drawString(l2, CX, 180, 2);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  if (l3) tft.drawString(l3, CX, 198, 2);
}

static void showOfflineHelp() {
  drawQrScreen("WIFI:T:WPA;S:" OFFLINE_AP ";P:" OFFLINE_PASS ";;", "Offline mode",
               "Scan to join " OFFLINE_AP, "then open 192.168.4.1");
}

static void showConnectInfo() {
  if (wifiOnline()) {
    String ip = WiFi.localIP().toString();
    String url = "http://" + ip;
    drawQrScreen(url.c_str(), "Open the app", "Scan, or go to", url.c_str());
  } else {
    showOfflineHelp();
  }
}

// BOOT button: short press = show how to open the app (15 s);
// hold 5 s = forget Wi-Fi. (Holding it while plugging in = programming mode.)
static bool bootMsgShown = false;
static uint32_t infoUntil = 0;
static void pollBootButton() {
  static uint32_t downAt = 0;
  if (digitalRead(PIN_BOOT_BTN) == LOW) {
    if (!downAt) downAt = millis();
    uint32_t held = millis() - downAt;
    if (held > 1500 && !bootMsgShown) {
      bootMsgShown = true;
      if (curMode == MODE_GIF) gifStop();
      drawMessage("Keep holding", "to reset Wi-Fi...");
    }
    if (held > 5000) {
      drawMessage("Wi-Fi reset", "Restarting into setup...");
      stateLock(); g.toured = false; stateUnlock();
      stateSave();
      delay(800);
      wifiReset();
      ESP.restart();
    }
  } else {
    if (bootMsgShown) { bootMsgShown = false; gModeDirty = true; }  // let go early: carry on
    else if (downAt && millis() - downAt > 40) {                      // short press
      if (curMode == MODE_GIF) gifStop();
      showConnectInfo();
      infoUntil = millis() + 15000;
    }
    downAt = 0;
  }
  if (infoUntil && (int32_t)(millis() - infoUntil) >= 0) { infoUntil = 0; gModeDirty = true; }
}


void setup() {
  Serial.begin(115200);
  stateInit();

  tft.init();
  tft.setRotation(0);
  tft.fillScreen(TFT_BLACK);
  drawMessage(DEVICE_NAME, "Starting...");

  if (!LittleFS.begin(true)) Serial.println("LittleFS mount failed");
  if (!LittleFS.exists(GIF_DIR)) LittleFS.mkdir(GIF_DIR);
  LittleFS.remove(GIF_DIR "/upload.tmp");

  stateLoad();
  tft.setRotation(g.rotation);
  gRotDirty = false;
  gifInit();
  pinMode(PIN_BOOT_BTN, INPUT_PULLUP);

  drawMessage("Connecting", "to Wi-Fi...");
  bool online = wifiBegin();

  if (MDNS.begin(HOSTNAME)) MDNS.addService("http", "tcp", 80);
  configTzTime(g.tz.c_str(), "pool.ntp.org", "time.google.com");
  gTzDirty = false;
  webBegin();
  libInit();

  if (online) {
    String ip = WiFi.localIP().toString();
    String url = "http://" + ip;
    drawQrScreen(url.c_str(), "Connected!", "Scan to open the app", url.c_str());
    Serial.printf("Ready: http://%s.local  (http://%s)  v%s\n", HOSTNAME, ip.c_str(), FW_VERSION);
    delay(8000);
  } else {
    showOfflineHelp();
    delay(8000);
  }
  if (!g.toured) runTour();  // first start: show what it can do

  enterMode();
}

void loop() {
  pollBootButton();
  if (bootMsgShown || infoUntil) { delay(5); return; }
  applyHousekeeping();
  wifiLoop();
  otaLoop();
  schedTick();
  cycleTick();
  if (gModeDirty) enterMode();

  uint32_t now = millis();
  switch (curMode) {
    case MODE_GIF:
      gifTick();
      break;
    case MODE_CLOCK:
      if ((int32_t)(now - nextDraw) >= 0) {
        nextDraw = now + 66;  // ~15 fps: smooth second sweep
        drawFace(curFace, getClock(), curH24);
        canvasPush();
      }
      break;
    case MODE_ANIM:
      if ((int32_t)(now - nextDraw) >= 0) {
        nextDraw = now + 33;  // ~30 fps target (SPI limits it to ~25-30)
        animFrame(curAnim);
        canvasPush();
      }
      break;
    case MODE_STATUS:
      if ((int32_t)(now - nextDraw) >= 0) {
        nextDraw = now + 80;
        drawStatus(curStatus, curMsg, curUntil, getClock(), curH24);
        canvasPush();
      }
      break;
  }
  delay(1);
}
