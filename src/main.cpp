// RoundDisplay — golf & ice hockey clocks, animations, GIFs and work status
// ESP32-C3 Super Mini + GC9A01 1.28" 240x240 round display
#include "app.h"
#include <WiFi.h>
#include <ESPmDNS.h>
#include <LittleFS.h>
#include <time.h>

// Local copies of what's on screen, so drawing never holds the state lock
static Mode   curMode = MODE_CLOCK;
static String curFace, curAnim, curStatus, curMsg;
static bool   curH24 = true;
static uint32_t nextDraw = 0, saveAt = 0;

static void enterMode() {
  stateLock();
  Mode m = g.mode;
  curFace = g.face; curAnim = g.anim; curStatus = g.status; curMsg = g.statusMsg; curH24 = g.h24;
  String gifName = g.gif;
  uint16_t shuf = g.shuffleSec;
  gModeDirty = false;
  stateUnlock();

  if (curMode == MODE_GIF && m != MODE_GIF) gifStop();
  curMode = m;

  if (m == MODE_GIF) {
    canvasEnd();  // GIF decoding needs the RAM the frame buffer uses
    gifStart(gifName, shuf);
  } else {
    if (!canvasBegin()) { drawMessage("Out of memory"); return; }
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

  if (gWifiResetReq) {
    drawMessage("Wi-Fi reset", "Restarting into setup...");
    delay(800);
    wifiReset();
    ESP.restart();
  }
}

// BOOT button: hold for 5 s while running to forget Wi-Fi.
// (It can't be used at power-on: holding BOOT then puts the chip into programming mode.)
static bool bootMsgShown = false;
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
      delay(800);
      wifiReset();
      ESP.restart();
    }
  } else {
    if (bootMsgShown) { bootMsgShown = false; gModeDirty = true; }  // let go early: carry on
    downAt = 0;
  }
}

static void showOfflineHelp() {
  tft.fillScreen(TFT_BLACK);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString("Offline mode", CX, 62, 4);
  tft.setTextColor(rgb(170, 190, 210), TFT_BLACK);
  tft.drawString("On your phone, join Wi-Fi:", CX, 98, 2);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString(OFFLINE_AP, CX, 118, 2);
  tft.setTextColor(rgb(170, 190, 210), TFT_BLACK);
  tft.drawString("password: " OFFLINE_PASS, CX, 138, 2);
  tft.drawString("then open", CX, 164, 2);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString("192.168.4.1", CX, 184, 2);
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

  if (online) {
    String ip = WiFi.localIP().toString();
    drawMessage("Connected!", HOSTNAME ".local", ip.c_str());
    Serial.printf("Ready: http://%s.local  (http://%s)  v%s\n", HOSTNAME, ip.c_str(), FW_VERSION);
    delay(4000);
  } else {
    showOfflineHelp();
    delay(8000);
  }

  enterMode();
}

void loop() {
  pollBootButton();
  if (bootMsgShown) { delay(5); return; }
  applyHousekeeping();
  wifiLoop();
  otaLoop();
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
        drawStatus(curStatus, curMsg, getClock(), curH24);
        canvasPush();
      }
      break;
  }
  delay(1);
}
